package dev.kaps.companion

import android.Manifest
import android.app.AlarmManager
import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.pm.PackageManager
import android.content.pm.ServiceInfo
import android.database.ContentObserver
import android.net.ConnectivityManager
import android.net.Network
import android.os.Build
import android.os.SystemClock
import android.provider.CalendarContract
import android.util.Log
import androidx.core.app.NotificationCompat
import androidx.lifecycle.LifecycleService
import androidx.lifecycle.lifecycleScope
import kotlinx.coroutines.channels.Channel
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.collectLatest
import kotlinx.coroutines.flow.distinctUntilChanged
import kotlinx.coroutines.flow.map
import kotlinx.coroutines.launch
import kotlinx.coroutines.withTimeoutOrNull

/** Holds the broker connection while the app is closed, turns a summon into a notification, and keeps the iPod's meeting list current. */
class KapsService : LifecycleService() {
    private val app get() = application as KapsApp
    private val network = object : ConnectivityManager.NetworkCallback() {
        override fun onAvailable(network: Network) { app.scope.launch { app.broker.check() } }
    }
    /** The calendar says when anything on it changes, often several times in a row. */
    private val changes = Channel<Unit>(Channel.CONFLATED)
    private val calendar = object : ContentObserver(null) {
        override fun onChange(selfChange: Boolean) { changes.trySend(Unit) }
    }

    override fun onCreate() {
        super.onCreate()
        val notices = Notices(this)
        val quiet = notices.connection()
        if (Build.VERSION.SDK_INT >= 34) startForeground(Notices.CONNECTION, quiet, ServiceInfo.FOREGROUND_SERVICE_TYPE_SPECIAL_USE)
        else startForeground(Notices.CONNECTION, quiet)
        getSystemService(ConnectivityManager::class.java).registerDefaultNetworkCallback(network)
        CheckReceiver.schedule(this)
        lifecycleScope.launch { app.broker.stayConnected() }
        lifecycleScope.launch {
            var showing: String? = null
            app.broker.ipod.map { it.active }.distinctUntilChanged().collect { active ->
                when (val alert = nextAlert(active, app.store.rang, showing)) {
                    is Alert.Ring -> if (notices.summon(alert.summon, ring = true)) { showing = alert.summon.id; app.store.rang = showing }
                    is Alert.Quiet -> if (notices.summon(alert.summon, ring = false)) showing = alert.summon.id
                    Alert.Remove -> { notices.removeSummon(); showing = null }
                    Alert.Nothing -> Unit
                }
            }
        }
        // Each new connection gets the list, and so does every change to the calendar while meetings are on.
        lifecycleScope.launch { app.broker.link.collect { if (it == Link.CONNECTED) app.sendMeetings(force = true) } }
        lifecycleScope.launch {
            app.meetingsOn.collectLatest { on ->
                if (!on) return@collectLatest
                contentResolver.registerContentObserver(CalendarContract.CONTENT_URI, true, calendar) // events and their instances
                try {
                    for (change in changes) {
                        delay(SETTLE_MS)
                        app.sendMeetings()
                    }
                } finally {
                    contentResolver.unregisterContentObserver(calendar)
                }
            }
        }
    }

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        super.onStartCommand(intent, flags, startId)
        return START_STICKY
    }

    override fun onDestroy() {
        getSystemService(ConnectivityManager::class.java).unregisterNetworkCallback(network)
        super.onDestroy()
    }

    companion object {
        private const val SETTLE_MS = 2_000L

        fun start(context: Context) {
            runCatching { context.startForegroundService(Intent(context, KapsService::class.java)) }
                .onFailure { Log.w("kaps.service", "not started: ${it.message}") }
        }
    }
}

/** The app's notifications: the quiet one Android asks for, and the summon. */
class Notices(private val context: Context) {
    private val manager = context.getSystemService(NotificationManager::class.java)

    init {
        manager.createNotificationChannel(NotificationChannel("connection", "Connection", NotificationManager.IMPORTANCE_MIN).apply {
            description = "Shown while Kaps listens for summons."
            setShowBadge(false)
        })
        manager.createNotificationChannel(NotificationChannel("summon", "Summons", NotificationManager.IMPORTANCE_HIGH).apply {
            description = "When someone calls you from the iPod."
            enableVibration(true)
        })
    }

    private fun open() = PendingIntent.getActivity(
        context, 0, Intent(context, MainActivity::class.java).putExtra(MainActivity.IPOD, true).addFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP),
        PendingIntent.FLAG_IMMUTABLE or PendingIntent.FLAG_UPDATE_CURRENT,
    )

    fun connection(): Notification = NotificationCompat.Builder(context, "connection")
        .setSmallIcon(R.drawable.ic_bell).setContentTitle("Listening for summons").setContentIntent(open())
        .setOngoing(true).setSilent(true).setPriority(NotificationCompat.PRIORITY_MIN).build()

    /** Returns false when Android doesn't allow it. */
    fun summon(summon: Summon, ring: Boolean, text: String = "Someone is calling you from the iPod"): Boolean {
        if (Build.VERSION.SDK_INT >= 33 && context.checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS) != PackageManager.PERMISSION_GRANTED) return false
        val clear = PendingIntent.getBroadcast(
            context, 0, Intent(context, ClearReceiver::class.java).putExtra(ClearReceiver.ID, summon.id).putExtra(ClearReceiver.AT, summon.at),
            PendingIntent.FLAG_IMMUTABLE or PendingIntent.FLAG_UPDATE_CURRENT,
        )
        manager.notify(SUMMON, NotificationCompat.Builder(context, "summon")
            .setSmallIcon(R.drawable.ic_bell).setContentTitle("You've been summoned").setContentText(text)
            .setContentIntent(open()).addAction(0, "Clear", clear)
            .setPriority(NotificationCompat.PRIORITY_HIGH).setCategory(NotificationCompat.CATEGORY_CALL)
            .setColor(0xFFFF9500.toInt()).setOngoing(true).setSilent(!ring).build())
        return true
    }

    fun removeSummon() = manager.cancel(SUMMON)

    companion object {
        const val CONNECTION = 1
        const val SUMMON = 2
    }
}

/** The notification's Clear button. */
class ClearReceiver : BroadcastReceiver() {
    override fun onReceive(context: Context, intent: Intent) {
        val app = context.applicationContext as KapsApp
        val summon = Summon(intent.getStringExtra(ID) ?: return, intent.getLongExtra(AT, 0))
        val pending = goAsync()
        app.scope.launch {
            if (!app.clear(summon.id)) Notices(app).summon(summon, ring = false, text = "Couldn't clear it. Try again.")
            pending.finish()
        }
    }

    companion object {
        const val ID = "id"
        const val AT = "at"
    }
}

/** Wakes the phone every nine minutes, the most a sleeping phone allows, to prove the connection and send the meetings again when they are due. */
class CheckReceiver : BroadcastReceiver() {
    override fun onReceive(context: Context, intent: Intent) {
        schedule(context)
        val app = context.applicationContext as KapsApp
        val pending = goAsync()
        app.scope.launch {
            withTimeoutOrNull(AWAKE_MS) {
                app.broker.check()
                app.sendMeetings()
            }
            pending.finish()
        }
    }

    companion object {
        private const val EVERY_MS = 9 * 60_000L
        /** Android gives a receiver about ten seconds. */
        private const val AWAKE_MS = 9_000L
        fun schedule(context: Context) = context.getSystemService(AlarmManager::class.java).setAndAllowWhileIdle(
            AlarmManager.ELAPSED_REALTIME_WAKEUP, SystemClock.elapsedRealtime() + EVERY_MS,
            PendingIntent.getBroadcast(context, 1, Intent(context, CheckReceiver::class.java), PendingIntent.FLAG_IMMUTABLE),
        )
    }
}

class BootReceiver : BroadcastReceiver() {
    override fun onReceive(context: Context, intent: Intent) {
        if (intent.action == Intent.ACTION_BOOT_COMPLETED || intent.action == Intent.ACTION_MY_PACKAGE_REPLACED) KapsService.start(context)
    }
}
