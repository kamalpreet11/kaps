package dev.kaps.companion

import android.content.Context
import androidx.security.crypto.EncryptedSharedPreferences
import androidx.security.crypto.MasterKey
import java.net.URI

/**
 * How to reach the broker, from one file: the `mqtt.url`, `mqtt.user` and
 * `mqtt.password` lines the iPod's kaps.conf uses too, then the certificate and
 * key as the platform's `bin/mqtt-ca bundle` writes them.
 */
class Setup private constructor(val url: URI, val user: String, val password: String, val certificate: ClientCert) {
    val host: String get() = url.host
    val port: Int get() = if (url.port > 0) url.port else 443
    val path: String get() = url.path.orEmpty().trimStart('/')

    companion object {
        /** Reads a file, or throws [IllegalArgumentException] saying what is wrong with it. */
        fun parse(text: String): Setup {
            val lines = text.substringBefore("-----BEGIN").lines().filterNot { it.trimStart().startsWith("#") }
            fun value(key: String) = lines.firstOrNull { it.substringBefore('=').trim() == key }?.substringAfter('=')?.trim()
                ?.takeIf { it.isNotEmpty() } ?: throw IllegalArgumentException("No $key in the file")
            val url = value("mqtt.url")
            require(url.startsWith("wss://")) { "mqtt.url must start with wss://" }
            val uri = runCatching { URI(url) }.getOrNull()?.takeIf { it.host != null }
                ?: throw IllegalArgumentException("mqtt.url isn't an address")
            return Setup(uri, value("mqtt.user"), value("mqtt.password"), ClientCert.parse(text))
        }
    }
}

/** What stays on the phone, encrypted: the setup file, which summon rang last, and the meetings switch. Never logged. */
class Store(context: Context) {
    private val prefs = EncryptedSharedPreferences.create(
        context, "kaps", MasterKey.Builder(context).setKeyScheme(MasterKey.KeyScheme.AES256_GCM).build(),
        EncryptedSharedPreferences.PrefKeyEncryptionScheme.AES256_SIV, EncryptedSharedPreferences.PrefValueEncryptionScheme.AES256_GCM,
    )

    fun setup(): Setup? = prefs.getString("setup", null)?.let { runCatching { Setup.parse(it) }.getOrNull() }
    fun saveSetup(text: String) = prefs.edit().putString("setup", text).apply()

    var rang: String?
        get() = prefs.getString("rang", null)
        set(id) = prefs.edit().putString("rang", id).apply()

    /** "Meetings on the iPod". Off until the owner turns it on. */
    var meetings: Boolean
        get() = prefs.getBoolean("meetings", false)
        set(on) = prefs.edit().putBoolean("meetings", on).apply()

    /** The calendars whose meetings count, or null for every calendar on the phone, one added later too. */
    var chosen: Set<Long>?
        get() = prefs.getStringSet("meetings.calendars", null)?.mapNotNull { it.toLongOrNull() }?.toSet()
        set(ids) = prefs.edit().apply {
            if (ids == null) remove("meetings.calendars") else putStringSet("meetings.calendars", ids.map { it.toString() }.toSet())
        }.apply()

    /** Whether the broker may still hold a list, so turning meetings off can take it away later. */
    var meetingsSent: Boolean
        get() = prefs.getBoolean("meetings.sent", false)
        set(sent) = prefs.edit().putBoolean("meetings.sent", sent).apply()
}
