package dev.kaps.companion

import android.app.Application
import android.util.Log
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.flow.MutableSharedFlow

/** Holds the few things that live as long as the process. */
class KapsApp : Application() {
    val scope = CoroutineScope(SupervisorJob() + Dispatchers.Default)
    lateinit var store: Store private set
    lateinit var broker: Broker private set
    /** One-line news for whoever has the app open. */
    val messages = MutableSharedFlow<String>(extraBufferCapacity = 8)

    override fun onCreate() {
        super.onCreate()
        store = Store(this)
        broker = Broker(store::setup)
    }

    /** Answers a summon. The iPod's banner goes once the broker has this; until then the summon stays. */
    suspend fun clear(id: String): Boolean = send(Topics.CLEAR, Payloads.clear(id), failure = "Couldn't clear the summon")

    suspend fun send(topic: String, payload: ByteArray, failure: String): Boolean = try {
        broker.publish(topic, payload)
        true
    } catch (e: Exception) {
        Log.w("kaps.app", "$topic not sent: ${e.message}")
        messages.tryEmit("$failure. Check the connection and try again.")
        false
    }
}
