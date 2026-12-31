package dev.kaps.companion.ui

import android.Manifest
import android.annotation.SuppressLint
import android.content.Intent
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.net.Uri
import android.os.Build
import android.os.PowerManager
import android.provider.Settings
import android.text.format.DateFormat
import androidx.activity.compose.BackHandler
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.PickVisualMediaRequest
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.gestures.detectTransformGestures
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ColumnScope
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.imePadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Checkbox
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Scaffold
import androidx.compose.material3.SnackbarHost
import androidx.compose.material3.SnackbarHostState
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.MutableState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.graphics.nativeCanvas
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.compose.ui.window.Dialog
import androidx.lifecycle.compose.LifecycleResumeEffect
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import dev.kaps.companion.Ipod
import dev.kaps.companion.KapsApp
import dev.kaps.companion.Link
import dev.kaps.companion.Meetings
import dev.kaps.companion.Payloads
import dev.kaps.companion.PhoneCalendar
import dev.kaps.companion.Pictures
import dev.kaps.companion.Setup
import dev.kaps.companion.Summon
import dev.kaps.companion.Topics
import dev.kaps.companion.cleanName
import dev.kaps.companion.keepCovered
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import java.time.ZoneId
import java.util.Date
import java.util.Locale

enum class Screen { DEVICES, IPOD, SETTINGS }

@Composable
fun Kaps(app: KapsApp, screen: MutableState<Screen>) {
    val ipod by app.broker.ipod.collectAsStateWithLifecycle()
    val link by app.broker.link.collectAsStateWithLifecycle()
    val snackbar = remember { SnackbarHostState() }
    LaunchedEffect(Unit) { app.messages.collect { snackbar.showSnackbar(it) } }
    BackHandler(screen.value != Screen.DEVICES) { screen.value = Screen.DEVICES }

    Scaffold(containerColor = Ink.Ground, snackbarHost = { SnackbarHost(snackbar) }) { inner ->
        Column(
            Modifier.padding(inner).imePadding().fillMaxSize().verticalScroll(rememberScrollState()).padding(24.dp),
            verticalArrangement = Arrangement.spacedBy(20.dp),
        ) {
            when (screen.value) {
                Screen.DEVICES -> Devices(ipod, link, app, open = { screen.value = it })
                Screen.IPOD -> IpodScreen(ipod, link, app, back = { screen.value = Screen.DEVICES })
                Screen.SETTINGS -> SettingsScreen(link, app, back = { screen.value = Screen.DEVICES })
            }
        }
    }
}

@Composable
private fun Header(title: String, action: String, onAction: () -> Unit) = Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
    Text(title, style = Type.title, color = Ink.Text, modifier = Modifier.weight(1f))
    TextButton(onAction) { Text(action, style = Type.body, color = Ink.Cyan) }
}

@Composable
private fun Card(modifier: Modifier = Modifier, content: @Composable ColumnScope.() -> Unit) = Column(
    modifier.fillMaxWidth().clip(CardShape).background(Ink.Glass).border(1.dp, Ink.Hairline, CardShape).padding(20.dp),
    verticalArrangement = Arrangement.spacedBy(12.dp), content = content,
)

private fun status(ipod: Ipod, link: Link) = when {
    link == Link.NOT_SET_UP -> "Not set up"
    link == Link.CONNECTING -> "Connecting"
    link == Link.OFFLINE -> "This phone is offline"
    link == Link.FAILED -> "Not connected"
    ipod.online == true -> "Online"
    ipod.online == false -> "Offline or locked"
    else -> "Not heard from yet"
}

@Composable
private fun Devices(ipod: Ipod, link: Link, app: KapsApp, open: (Screen) -> Unit) {
    Header("Devices", "Settings") { open(Screen.SETTINGS) }
    if (link == Link.NOT_SET_UP) Card {
        Text("Import your setup file", style = Type.name, color = Ink.Text)
        Text("It holds the broker login and this phone's certificate.", style = Type.small, color = Ink.Muted)
        ImportButton(app)
    }
    ReconnectCard(link, app)
    ipod.active?.let { SummonCard(it, app) }
    Card(Modifier.clip(CardShape).clickable { open(Screen.IPOD) }) {
        Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(16.dp)) {
            Face(ipod, 64.dp)
            Column {
                Text("iPod", style = Type.name, color = Ink.Text)
                Text(status(ipod, link), style = Type.meta, color = if (link == Link.CONNECTED && ipod.online == true) Ink.Cyan else Ink.Muted)
            }
        }
    }
    Permissions()
}

/** After a failure Kaps waits for the owner. The card stays through the attempt it starts, so it doesn't blink. */
@Composable
private fun ReconnectCard(link: Link, app: KapsApp) {
    var tapped by rememberSaveable { mutableStateOf(false) }
    LaunchedEffect(link) { if (link != Link.CONNECTING && link != Link.FAILED) tapped = false }
    val trying = link == Link.CONNECTING && tapped
    if (link == Link.FAILED || link == Link.OFFLINE || trying) Card {
        Text(if (link == Link.OFFLINE) "This phone is offline" else "Kaps can't reach the broker", style = Type.name, color = Ink.Text)
        Text(
            if (link == Link.OFFLINE) "Kaps connects when the internet is back." else "Summons and meetings won't get through until you reconnect.",
            style = Type.small, color = Ink.Muted,
        )
        Pill(if (trying) "Connecting" else "Reconnect", enabled = !trying, fill = Ink.Cyan, onClick = { tapped = true; app.broker.reconnect() })
    }
}

@Composable
private fun SummonCard(summon: Summon, app: KapsApp) {
    val context = LocalContext.current
    var busy by remember(summon.id) { mutableStateOf(false) }
    Column(Modifier.fillMaxWidth().clip(CardShape).background(Ink.Amber).padding(20.dp), verticalArrangement = Arrangement.spacedBy(12.dp)) {
        Text("You've been summoned", style = Type.name, color = Ink.Ground)
        Text("From the iPod at ${DateFormat.getTimeFormat(context).format(Date(summon.at * 1000))}", style = Type.small, color = Ink.Ground)
        Pill(if (busy) "Clearing" else "Clear", enabled = !busy, fill = Ink.Text, onClick = {
            busy = true
            app.scope.launch { app.clear(summon.id); busy = false }
        })
    }
}

/** What the iPod's circle shows: the picture, or the name's first letter. */
@Composable
private fun Face(ipod: Ipod, side: Dp) {
    val picture = remember(ipod.picture) { ipod.picture?.let { BitmapFactory.decodeByteArray(it, 0, it.size)?.asImageBitmap() } }
    Box(Modifier.size(side).clip(CircleShape).background(androidx.compose.ui.graphics.Color(0xFF26415F)), contentAlignment = Alignment.Center) {
        if (picture != null) Image(picture, "The picture on the iPod", Modifier.fillMaxSize(), contentScale = ContentScale.Crop)
        else Text(ipod.owner?.let { String(Character.toChars(it.codePointAt(0))).uppercase() } ?: "K", style = Type.title.copy(fontSize = (side.value * 0.42f).sp, lineHeight = (side.value * 0.5f).sp), color = Ink.Text)
    }
}

@Composable
private fun IpodScreen(ipod: Ipod, link: Link, app: KapsApp, back: () -> Unit) {
    val context = LocalContext.current
    val scope = rememberCoroutineScope()
    var source by remember { mutableStateOf<Bitmap?>(null) }
    var busy by remember { mutableStateOf(false) }
    val pick = rememberLauncherForActivityResult(ActivityResultContracts.PickVisualMedia()) { uri ->
        if (uri != null) scope.launch {
            runCatching { withContext(Dispatchers.IO) { Pictures.open(context, uri) } }
                .onSuccess { source = it }.onFailure { app.messages.tryEmit("That picture couldn't be opened.") }
        }
    }
    Header("iPod", "Back", back)
    Text(status(ipod, link), style = Type.meta, color = Ink.Muted)
    ipod.active?.let { SummonCard(it, app) }

    Card {
        Text("Picture", style = Type.name, color = Ink.Text)
        val chosen = source
        Column(Modifier.fillMaxWidth(), horizontalAlignment = Alignment.CenterHorizontally, verticalArrangement = Arrangement.spacedBy(16.dp)) {
            if (chosen == null) {
                Face(ipod, 220.dp)
                Row(horizontalArrangement = Arrangement.spacedBy(12.dp)) {
                    if (ipod.picture != null) Pill("Remove", enabled = !busy, onClick = {
                        busy = true
                        scope.launch { app.send(Topics.AVATAR, ByteArray(0), "Couldn't remove the picture"); busy = false }
                    })
                    Pill("Choose picture", fill = Ink.Cyan, enabled = !busy, onClick = {
                        pick.launch(PickVisualMediaRequest(ActivityResultContracts.PickVisualMedia.ImageOnly))
                    })
                }
            } else {
                Framing(chosen, busy, cancel = { source = null }) { box, scale, x, y ->
                    busy = true
                    scope.launch {
                        val jpeg = withContext(Dispatchers.Default) { Pictures.frame(chosen, box, scale, x, y) }
                        if (jpeg == null) app.messages.tryEmit("That picture couldn't be made small enough.")
                        else if (app.send(Topics.AVATAR, jpeg, "Couldn't send the picture")) source = null
                        busy = false
                    }
                }
            }
        }
    }

    Card {
        Text("Your name", style = Type.name, color = Ink.Text)
        var name by rememberSaveable(ipod.owner) { mutableStateOf(ipod.owner.orEmpty()) }
        val clean = cleanName(name)
        OutlinedTextField(
            name, { name = it }, Modifier.fillMaxWidth(), singleLine = true, textStyle = Type.body, isError = name.isNotBlank() && clean == null,
            supportingText = { Text(if (name.isNotBlank() && clean == null) "Use up to 24 characters." else "${clean ?: "Your name"} has been summoned", style = Type.small) },
        )
        Pill("Save name", fill = Ink.Cyan, enabled = clean != null && clean != ipod.owner, onClick = {
            scope.launch { if (app.send(Topics.CONFIG, Payloads.config(clean!!), "Couldn't save the name")) app.messages.tryEmit("Name saved") }
        })
    }

    MeetingsCard(app)
}

/** The switch for meetings, and under it which calendars count, the next meeting and when the iPod was last told. */
@Composable
private fun MeetingsCard(app: KapsApp) {
    val context = LocalContext.current
    val scope = rememberCoroutineScope()
    val on by app.meetingsOn.collectAsStateWithLifecycle()
    val upcoming by app.upcoming.collectAsStateWithLifecycle()
    val sentAt by app.meetingsSentAt.collectAsStateWithLifecycle()
    var refused by remember { mutableStateOf(false) }
    var calendars by remember { mutableStateOf<List<PhoneCalendar>?>(null) }
    var chosen by remember { mutableStateOf(app.store.chosen) }
    var picking by remember { mutableStateOf(false) }
    val clock = { at: Long -> DateFormat.getTimeFormat(context).format(Date(at)) }
    val ask = rememberLauncherForActivityResult(ActivityResultContracts.RequestPermission()) { granted ->
        refused = !granted
        if (granted) app.setMeetings(true)
    }
    LifecycleResumeEffect(on) {
        if (on) scope.launch {
            calendars = withContext(Dispatchers.IO) { app.calendars.list() }
            app.sendMeetings()
        }
        onPauseOrDispose { }
    }
    Card {
        Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(16.dp)) {
            Column(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(4.dp)) {
                Text("Meetings on the iPod", style = Type.name, color = Ink.Text)
                Text("Sends only when your meetings start and end.", style = Type.small, color = Ink.Muted)
            }
            Switch(on, { want ->
                when {
                    !want -> app.setMeetings(false)
                    app.calendars.allowed -> app.setMeetings(true)
                    else -> ask.launch(Manifest.permission.READ_CALENDAR)
                }
            })
        }
        if (!on && refused) Text("Kaps needs calendar access for this. Allow it in the phone's settings.", style = Type.small, color = Ink.Amber)
        if (on) {
            Row(verticalAlignment = Alignment.CenterVertically) {
                Column(Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(2.dp)) {
                    Text("Calendars", style = Type.small, color = Ink.Muted)
                    Text(calendars?.let { Meetings.chosenLine(chosen, it) } ?: "", style = Type.body, color = Ink.Text)
                }
                TextButton({ picking = true }, enabled = calendars != null) { Text("Choose", style = Type.body, color = Ink.Cyan) }
            }
            upcoming?.let { events ->
                val line = Meetings.nextLine(events, System.currentTimeMillis() / 1000, ZoneId.systemDefault(), Locale.getDefault()) { clock(it * 1000) }
                Text(line, style = Type.meta, color = if (events.isEmpty()) Ink.Muted else Ink.Cyan)
            }
            Text(sentAt?.let { "Sent to the iPod at ${clock(it)}" } ?: "Not sent to the iPod yet", style = Type.meta, color = Ink.Muted)
        }
    }
    if (picking) CalendarPicker(calendars.orEmpty(), chosen, cancel = { picking = false }) { picked ->
        chosen = picked
        app.setCalendars(picked)
        picking = false
    }
}

/**
 * Which calendars count, by account. Any number can be ticked; All and None
 * set the lot, which helps with a long list. Nothing changes until Done.
 */
@Composable
private fun CalendarPicker(calendars: List<PhoneCalendar>, chosen: Set<Long>?, cancel: () -> Unit, done: (Set<Long>?) -> Unit) {
    val all = remember(calendars) { calendars.map { it.id }.toSet() }
    var ticked by remember { mutableStateOf(chosen?.intersect(all) ?: all) }
    Dialog(onDismissRequest = cancel) {
        Column(
            Modifier.fillMaxWidth().clip(CardShape).background(Ink.Raised).border(1.dp, Ink.Hairline, CardShape).padding(20.dp),
            verticalArrangement = Arrangement.spacedBy(12.dp),
        ) {
            Text("Calendars for the iPod", style = Type.name, color = Ink.Text)
            Text("Tick each calendar whose meetings should count. ${ticked.size} of ${all.size} ticked.", style = Type.small, color = Ink.Muted)
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                TextButton({ ticked = all }) { Text("All", style = Type.body, color = Ink.Cyan) }
                TextButton({ ticked = emptySet() }) { Text("None", style = Type.body, color = Ink.Cyan) }
            }
            Column(Modifier.heightIn(max = 360.dp).verticalScroll(rememberScrollState())) {
                if (calendars.isEmpty()) Text("There are no calendars on this phone.", style = Type.small, color = Ink.Muted)
                calendars.groupBy { it.account }.forEach { (account, theirs) ->
                    if (account.isNotEmpty()) Text(account, Modifier.padding(top = 10.dp, bottom = 2.dp), style = Type.meta, color = Ink.Muted)
                    theirs.forEach { calendar ->
                        val tick = { want: Boolean -> ticked = if (want) ticked + calendar.id else ticked - calendar.id }
                        Row(Modifier.fillMaxWidth().clickable { tick(calendar.id !in ticked) }, verticalAlignment = Alignment.CenterVertically) {
                            Checkbox(calendar.id in ticked, tick)
                            Text(calendar.name.ifEmpty { "Calendar" }, style = Type.body, color = Ink.Text)
                        }
                    }
                }
            }
            Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.End) {
                TextButton(cancel) { Text("Cancel", style = Type.body, color = Ink.Muted) }
                TextButton({ done(Meetings.choice(ticked, all)) }) { Text("Done", style = Type.body, color = Ink.Cyan) }
            }
        }
    }
}

@Composable
private fun Framing(picture: Bitmap, busy: Boolean, cancel: () -> Unit, send: (box: Float, scale: Float, x: Float, y: Float) -> Unit) {
    val side = 260.dp
    val box = with(LocalDensity.current) { side.toPx() }
    var scale by remember(picture) { mutableFloatStateOf(1f) }
    var at by remember(picture) { mutableStateOf(Offset.Zero) }
    Box(Modifier.size(side).clip(CircleShape).background(Ink.Raised).pointerInput(picture) {
        detectTransformGestures { centre, pan, zoom, _ ->
            val next = (scale * zoom).coerceIn(1f, 6f)
            val middle = centre - Offset(box / 2, box / 2)
            val moved = middle - (middle - at) * (next / scale) + pan // zooms around the fingers
            scale = next
            at = keepCovered(picture.width, picture.height, box, next, moved.x, moved.y).let { Offset(it.first, it.second) }
        }
    }) {
        // Drawn by the same rule that makes the JPEG: covering the box, then zoomed about its centre.
        androidx.compose.foundation.Canvas(Modifier.fillMaxSize()) {
            val cover = maxOf(size.width / picture.width, size.height / picture.height) * scale
            val matrix = android.graphics.Matrix().apply {
                postTranslate(-picture.width / 2f, -picture.height / 2f)
                postScale(cover, cover)
                postTranslate(size.width / 2 + at.x, size.height / 2 + at.y)
            }
            drawContext.canvas.nativeCanvas.drawBitmap(picture, matrix, android.graphics.Paint(android.graphics.Paint.FILTER_BITMAP_FLAG))
        }
    }
    Text("Drag to move, pinch to zoom.", style = Type.small, color = Ink.Muted, textAlign = TextAlign.Center)
    Row(horizontalArrangement = Arrangement.spacedBy(12.dp)) {
        Pill("Cancel", onClick = cancel, enabled = !busy)
        Pill(if (busy) "Sending" else "Send to iPod", onClick = { send(box, scale, at.x, at.y) }, fill = Ink.Cyan, enabled = !busy)
    }
}

@Composable
private fun ImportButton(app: KapsApp) {
    val context = LocalContext.current
    val scope = rememberCoroutineScope()
    val open = rememberLauncherForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
        if (uri != null) scope.launch {
            runCatching {
                val text = withContext(Dispatchers.IO) { context.contentResolver.openInputStream(uri)!!.use { String(it.readNBytes(65536)) } }
                Setup.parse(text)
                app.store.saveSetup(text)
                app.broker.reconnect()
            }.onSuccess { app.messages.tryEmit("Set up. You can delete the file from this phone now.") }
                .onFailure { app.messages.tryEmit(if (it is IllegalArgumentException) "${it.message}." else "That file couldn't be read.") }
        }
    }
    Pill("Import setup file", onClick = { open.launch(arrayOf("*/*")) }, fill = Ink.Cyan)
}

@Composable
private fun SettingsScreen(link: Link, app: KapsApp, back: () -> Unit) {
    Header("Settings", "Back", back)
    Card {
        val setup = remember(link) { app.store.setup() }
        Text("Broker", style = Type.name, color = Ink.Text)
        Text(when (link) {
            Link.NOT_SET_UP -> "Not set up"
            Link.CONNECTING -> "Connecting"
            Link.CONNECTED -> "Connected"
            Link.OFFLINE -> "This phone is offline"
            Link.FAILED -> "Not connected"
        }, style = Type.meta, color = if (link == Link.CONNECTED) Ink.Cyan else Ink.Muted)
        if (setup != null) {
            Text("${setup.user} at ${setup.host}", style = Type.small, color = Ink.Muted)
            Text("Certificate: ${setup.certificate.summary}", style = Type.small, color = Ink.Muted)
        }
        ImportButton(app)
    }
    Permissions(always = true)
}

/** The two things Android must allow for a summon to get through. */
@SuppressLint("BatteryLife") // a personal app that has to hear a summon while the phone sleeps
@Composable
private fun Permissions(always: Boolean = false) {
    val context = LocalContext.current
    var notify by remember { mutableStateOf(true) }
    var awake by remember { mutableStateOf(true) }
    fun look() {
        notify = context.getSystemService(android.app.NotificationManager::class.java).areNotificationsEnabled()
        awake = context.getSystemService(PowerManager::class.java).isIgnoringBatteryOptimizations(context.packageName)
    }
    LifecycleResumeEffect(Unit) { look(); onPauseOrDispose { } }
    val settings = { context.startActivity(Intent(Settings.ACTION_APP_NOTIFICATION_SETTINGS).putExtra(Settings.EXTRA_APP_PACKAGE, context.packageName)) }
    val ask = rememberLauncherForActivityResult(ActivityResultContracts.RequestPermission()) { granted -> look(); if (!granted) settings() }
    if (!notify) Card {
        Text("Allow notifications", style = Type.name, color = Ink.Text)
        Text("Without them a summon can't alert you.", style = Type.small, color = Ink.Muted)
        Pill("Allow", fill = Ink.Amber, onClick = { if (Build.VERSION.SDK_INT >= 33) ask.launch(Manifest.permission.POST_NOTIFICATIONS) else settings() })
    }
    if (!awake) Card {
        Text("Let Kaps run in the background", style = Type.name, color = Ink.Text)
        Text("Otherwise a summon can arrive late while the phone sleeps.", style = Type.small, color = Ink.Muted)
        Pill("Allow", fill = Ink.Amber, onClick = {
            context.startActivity(Intent(Settings.ACTION_REQUEST_IGNORE_BATTERY_OPTIMIZATIONS, Uri.parse("package:${context.packageName}")))
        })
    }
    if (always && notify && awake) Text("Notifications and background use are allowed.", style = Type.small, color = Ink.Muted)
}
