package dev.kaps.companion

import android.util.Log
import com.hivemq.client.mqtt.MqttClientState
import com.hivemq.client.mqtt.datatypes.MqttQos
import com.hivemq.client.mqtt.mqtt3.Mqtt3AsyncClient
import com.hivemq.client.mqtt.mqtt3.Mqtt3Client
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.channels.Channel
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.update
import kotlinx.coroutines.future.await
import kotlinx.coroutines.withTimeout
import kotlinx.coroutines.withTimeoutOrNull

enum class Link { NOT_SET_UP, CONNECTING, CONNECTED, OFFLINE }

/**
 * The phone's connection to the broker, held for as long as [stayConnected]
 * runs. A sleeping phone can't ping every few seconds, so the keep-alive is
 * long and [check] proves the connection each time the phone wakes for it.
 */
class Broker(private val setup: () -> Setup?) {
    private val _link = MutableStateFlow(Link.OFFLINE)
    val link: StateFlow<Link> = _link
    private val _ipod = MutableStateFlow(Ipod())
    val ipod: StateFlow<Ipod> = _ipod

    @Volatile private var client: Mqtt3AsyncClient? = null
    /** Ends the wait between attempts, or the connection when it has dropped. */
    private val nudge = Channel<Unit>(Channel.CONFLATED)

    suspend fun stayConnected(): Nothing {
        var wait = RETRY_FIRST_MS
        while (true) {
            val s = setup()
            if (s == null) {
                _link.value = Link.NOT_SET_UP
                nudge.receive()
                continue
            }
            _link.value = Link.CONNECTING
            while (nudge.tryReceive().isSuccess) Unit
            var mine: Mqtt3AsyncClient? = null
            try {
                mine = build(s)
                withTimeout(CONNECT_MS) {
                    mine.connectWith().cleanSession(true).keepAlive(KEEP_ALIVE_S).send().await()
                    mine.subscribeWith().topicFilter(Topics.ALL).qos(MqttQos.AT_LEAST_ONCE)
                        .callback { m -> _ipod.update { it.heard(m.topic.toString(), m.payloadAsBytes) } }.send().await()
                }
                client = mine
                _link.value = Link.CONNECTED
                Log.i(TAG, "connected")
                wait = RETRY_FIRST_MS
                while (mine.state == MqttClientState.CONNECTED) nudge.receive()
                Log.w(TAG, "connection lost")
            } catch (e: Exception) {
                if (e is CancellationException && e !is kotlinx.coroutines.TimeoutCancellationException) throw e
                Log.w(TAG, "no connection: ${e.message}")
            } finally {
                client = null
                mine?.disconnect()
            }
            _link.value = Link.OFFLINE
            withTimeoutOrNull(wait) { nudge.receive() }
            wait = (wait * 2).coerceAtMost(RETRY_LONGEST_MS)
        }
    }

    /** Try again now: the network came back, or the setup changed. */
    fun retry() { nudge.trySend(Unit) }

    /** Drops the connection so the next one uses the new setup. */
    fun restart() { client?.disconnect(); retry() }

    /** Asks the broker something. A connection that doesn't answer is dropped and made again. */
    suspend fun check() {
        val c = client ?: return retry()
        val answered = withTimeoutOrNull(CHECK_MS) {
            runCatching { c.subscribeWith().topicFilter(Topics.STATUS).qos(MqttQos.AT_LEAST_ONCE).send().await() }.isSuccess
        } ?: false
        if (!answered) restart()
    }

    /** Publishes, retained, and returns once the broker has it. Throws when it couldn't. */
    suspend fun publish(topic: String, payload: ByteArray) {
        val c = client ?: throw IllegalStateException("not connected")
        withTimeout(PUBLISH_MS) { c.publishWith().topic(topic).qos(MqttQos.AT_LEAST_ONCE).retain(true).payload(payload).send().await() }
        _ipod.update { it.heard(topic, payload) }
    }

    private fun build(s: Setup): Mqtt3AsyncClient = Mqtt3Client.builder()
        .identifier(s.user)
        .serverHost(s.host)
        .serverPort(s.port)
        .webSocketConfig().serverPath(s.path).subprotocol("mqtt").applyWebSocketConfig()
        .simpleAuth().username(s.user).password(s.password.toByteArray()).applySimpleAuth()
        .sslConfig().keyManagerFactory(s.certificate.keyManagerFactory()).applySslConfig()
        .addDisconnectedListener { nudge.trySend(Unit) }
        .buildAsync()

    private companion object {
        const val TAG = "kaps.broker"
        const val KEEP_ALIVE_S = 1200
        const val CONNECT_MS = 20_000L
        const val PUBLISH_MS = 10_000L
        const val CHECK_MS = 8_000L
        const val RETRY_FIRST_MS = 2_000L
        const val RETRY_LONGEST_MS = 60_000L
    }
}
