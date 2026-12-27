package dev.kaps.companion

import android.app.Application
import android.os.SystemClock
import android.util.Log
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.flow.MutableSharedFlow
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.launch
import kotlinx.coroutines.sync.Mutex
import kotlinx.coroutines.sync.withLock
import kotlinx.coroutines.withContext

/** Holds the few things that live as long as the process. */
class KapsApp : Application() {
    val scope = CoroutineScope(SupervisorJob() + Dispatchers.Default)
    lateinit var store: Store private set
    lateinit var broker: Broker private set
    lateinit var calendars: Calendars private set
    /** One-line news for whoever has the app open. */
    val messages = MutableSharedFlow<String>(extraBufferCapacity = 8)

    private val _meetingsOn = MutableStateFlow(false)
    /** "Meetings on the iPod": the switch is on and Android lets the app read the calendar. */
    val meetingsOn: StateFlow<Boolean> = _meetingsOn
    private val _upcoming = MutableStateFlow<List<Meeting>?>(null)
    /** The list as it was last worked out, or null before the first time. */
    val upcoming: StateFlow<List<Meeting>?> = _upcoming
    private val _sentAt = MutableStateFlow<Long?>(null)
    /** When the iPod's list last reached the broker, in milliseconds, or null if not since the app started. */
    val meetingsSentAt: StateFlow<Long?> = _sentAt
    private val sending = Mutex()
    private var sent: List<Meeting>? = null
    private var sentAt = 0L

    override fun onCreate() {
        super.onCreate()
        store = Store(this)
        broker = Broker(store::setup)
        calendars = Calendars(this)
        _meetingsOn.value = store.meetings && calendars.allowed
    }

    /** The switch. Turning it off sends an empty list, so the iPod forgets the meetings. */
    fun setMeetings(on: Boolean) {
        store.meetings = on
        _meetingsOn.value = on && calendars.allowed
        _upcoming.value = null
        scope.launch { sendMeetings(force = true) }
    }

    /** The calendars whose meetings count: null for all of them. Saved and sent at once. */
    fun setCalendars(chosen: Set<Long>?) {
        store.chosen = chosen
        scope.launch { sendMeetings(force = true) }
    }

    /**
     * Tells the iPod when the owner's meetings are. Sends when [force]d, when the
     * list has changed, or when the last one is 15 minutes old: the 24 hours
     * move on, and the iPod calls a list stale after an hour. A list that
     * couldn't be sent goes with the next connection.
     */
    suspend fun sendMeetings(force: Boolean = false) = sending.withLock {
        val on = meetingsOn.value
        if (!on && !store.meetingsSent) return@withLock // nothing of ours on the broker
        val now = System.currentTimeMillis() / 1000
        val events = Meetings.toSend(on, if (on) withContext(Dispatchers.IO) { calendars.rows(now) } else emptyList(), now, store.chosen)
        _upcoming.value = events
        if (!force && events == sent && SystemClock.elapsedRealtime() - sentAt < RESEND_MS) return@withLock
        try {
            broker.publish(Topics.MEETINGS, Payloads.meetings(now, events))
            sent = events
            sentAt = SystemClock.elapsedRealtime()
            _sentAt.value = System.currentTimeMillis()
            store.meetingsSent = on
        } catch (e: Exception) {
            Log.w("kaps.app", "meetings not sent: ${e.message}")
        }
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

    private companion object {
        const val RESEND_MS = 15 * 60_000L
    }
}
