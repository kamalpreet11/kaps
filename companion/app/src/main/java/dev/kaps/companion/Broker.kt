package dev.kaps.companion

import android.util.Log
import com.hivemq.client.mqtt.datatypes.MqttQos
import com.hivemq.client.mqtt.mqtt3.Mqtt3AsyncClient
import com.hivemq.client.mqtt.mqtt3.Mqtt3Client
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.CompletableDeferred
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.TimeoutCancellationException
import kotlinx.coroutines.channels.Channel
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.update
import kotlinx.coroutines.future.await
import kotlinx.coroutines.withContext
import kotlinx.coroutines.withTimeout
import kotlinx.coroutines.withTimeoutOrNull
import java.util.concurrent.atomic.AtomicBoolean

/** [OFFLINE] is this phone without internet. [FAILED] is a broker that couldn't be reached or went away: it stays until [Broker.reconnect]. */
enum class Link { NOT_SET_UP, CONNECTING, CONNECTED, OFFLINE, FAILED }

/** What follows a connection that failed or ended. */
enum class Next { CONNECT, WAIT, STOP }

/**
 * A connection made on network [was] is gone, and the phone is on [now], or on
 * none. Only a change of network explains that without blaming the broker, so
 * only that gets another attempt.
 */
fun afterDrop(was: Long?, now: Long?): Next = when (now) {
    null -> Next.WAIT
    was -> Next.STOP
    else -> Next.CONNECT
}

/**
 * The phone's connection to the broker, held for as long as [stayConnected]
 * runs. A connection that fails is not tried again until the owner asks. A
 * sleeping phone can't ping every few seconds, so the keep-alive is long and
 * [check] proves the connection each time the phone wakes for it.
 */
class Broker(private val setup: () -> Setup?) {
    private val _link = MutableStateFlow(Link.OFFLINE)
    val link: StateFlow<Link> = _link
    private val _ipod = MutableStateFlow(Ipod())
    val ipod: StateFlow<Ipod> = _ipod

    @Volatile private var client: Mqtt3AsyncClient? = null
    /** The network the phone reaches the internet through, or null. */
    @Volatile private var network: Long? = null
    /** The owner asked for a connection, whatever happened before. */
    private val asked = AtomicBoolean()
    /** Something changed for a loop that is waiting. */
    private val wake = Channel<Unit>(Channel.CONFLATED)

    /** Off the main thread, where Android refuses to look up the broker's address. */
    suspend fun stayConnected(): Unit = withContext(Dispatchers.IO) {
        while (true) {
            val s = setup()
            if (s == null) {
                _link.value = Link.NOT_SET_UP
                wake.receive()
                continue
            }
            val wanted = asked.getAndSet(false)
            val on = network
            if (on == null && !wanted) {
                _link.value = Link.OFFLINE
                wake.receive()
                continue
            }
            _link.value = Link.CONNECTING
            connect(s)
            if (asked.get()) continue
            if (afterDrop(on, network) == Next.STOP) {
                _link.value = Link.FAILED
                while (!asked.get()) wake.receive()
            }
        }
    }

    /** One attempt. Returns when it failed, or when the connection it made has ended. */
    private suspend fun connect(s: Setup) {
        val ended = CompletableDeferred<Unit>()
        val over = AtomicBoolean()
        var mine: Mqtt3AsyncClient? = null
        try {
            mine = build(s, over) { ended.complete(Unit) }
            withTimeout(CONNECT_MS) {
                mine.connectWith().cleanSession(true).keepAlive(KEEP_ALIVE_S).send().await()
                mine.subscribeWith().topicFilter(Topics.ALL).qos(MqttQos.AT_LEAST_ONCE)
                    .callback { m -> _ipod.update { it.heard(m.topic.toString(), m.payloadAsBytes) } }.send().await()
            }
            client = mine
            _link.value = Link.CONNECTED
            Log.i(TAG, "connected")
            ended.await()
            Log.w(TAG, "connection lost")
            client = null
            // Android may report the change of network that caused this a moment later.
            if (!asked.get()) delay(SETTLE_MS)
        } catch (e: Exception) {
            if (e is CancellationException && e !is TimeoutCancellationException) throw e
            Log.w(TAG, "no connection: ${e.message}")
        } finally {
            client = null
            over.set(true)
            mine?.disconnect()
        }
    }

    /** The phone's internet now goes through this network, or through none. */
    fun network(id: Long?) { network = id; wake.trySend(Unit) }

    /** One attempt, now: the owner tapped Reconnect, or the setup changed. */
    fun reconnect() { asked.set(true); client?.disconnect(); wake.trySend(Unit) }

    /** Asks the broker something. A connection that doesn't answer is dropped. */
    suspend fun check() {
        val c = client ?: return
        val answered = withTimeoutOrNull(CHECK_MS) {
            runCatching { c.subscribeWith().topicFilter(Topics.STATUS).qos(MqttQos.AT_LEAST_ONCE).send().await() }.isSuccess
        } ?: false
        if (!answered) c.disconnect()
    }

    /** Publishes, retained, and returns once the broker has it. Throws when it couldn't. */
    suspend fun publish(topic: String, payload: ByteArray) {
        val c = client ?: throw IllegalStateException("not connected")
        withTimeout(PUBLISH_MS) { c.publishWith().topic(topic).qos(MqttQos.AT_LEAST_ONCE).retain(true).payload(payload).send().await() }
        _ipod.update { it.heard(topic, payload) }
    }

    private fun build(s: Setup, over: AtomicBoolean, ended: () -> Unit): Mqtt3AsyncClient {
        // An attempt given up on can still get through. It would hold the login against the next one.
        lateinit var made: Mqtt3AsyncClient
        made = Mqtt3Client.builder()
            .identifier(s.user)
            .serverHost(s.host)
            .serverPort(s.port)
            .webSocketConfig().serverPath(s.path).subprotocol("mqtt").applyWebSocketConfig()
            .simpleAuth().username(s.user).password(s.password.toByteArray()).applySimpleAuth()
            .sslConfig().keyManagerFactory(s.certificate.keyManagerFactory()).applySslConfig()
            .addDisconnectedListener { ended() }
            .addConnectedListener { if (over.get()) made.disconnect() }
            .buildAsync()
        return made
    }

    private companion object {
        const val TAG = "kaps.broker"
        const val KEEP_ALIVE_S = 1200
        const val CONNECT_MS = 20_000L
        const val PUBLISH_MS = 10_000L
        const val CHECK_MS = 8_000L
        const val SETTLE_MS = 3_000L
    }
}
