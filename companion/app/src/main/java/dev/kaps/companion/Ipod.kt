package dev.kaps.companion

import org.json.JSONObject

/** The topics the iPod uses. Its side is lib/kaps/summon.h and lib/kaps/meetings.h; the design is docs/architecture/summon.md. */
object Topics {
    const val ALL = "kaps/ipod/#"
    const val SUMMON = "kaps/ipod/summon"
    const val CLEAR = "kaps/ipod/clear"
    const val CONFIG = "kaps/ipod/config"
    const val AVATAR = "kaps/ipod/avatar"
    const val STATUS = "kaps/ipod/status"
    const val MEETINGS = "kaps/ipod/meetings"
}

object Payloads {
    fun clear(id: String): ByteArray = JSONObject().put("id", id).toString().toByteArray()
    fun config(owner: String): ByteArray = JSONObject().put("owner", owner).toString().toByteArray()

    /** Only when meetings start and end: no titles, people or places leave the phone. Written out by hand to keep the order. */
    fun meetings(updated: Long, events: List<Meeting>): ByteArray =
        """{"v":1,"updated":$updated,"events":[${events.joinToString(",") { """{"start":${it.start},"end":${it.end}}""" }}]}""".toByteArray()
}

/** One call from the iPod. [at] is the iPod's clock, in Unix seconds. */
data class Summon(val id: String, val at: Long)

/** What the broker has said about the iPod so far. Everything on it is retained. */
data class Ipod(
    val summon: Summon? = null,
    val cleared: String? = null,
    val owner: String? = null,
    val picture: ByteArray? = null,
    val online: Boolean? = null,
) {
    /** There is a summon while its id differs from the last cleared one: the iPod's rule too. */
    val active: Summon? get() = summon?.takeIf { it.id != cleared }

    /** This, after one message. A payload that isn't right changes nothing. */
    fun heard(topic: String, payload: ByteArray): Ipod = when (topic) {
        Topics.SUMMON -> json(payload)?.let { o -> id(o)?.let { copy(summon = Summon(it, o.optLong("at"))) } } ?: this
        Topics.CLEAR -> json(payload)?.let(::id)?.let { copy(cleared = it) } ?: this
        Topics.CONFIG -> json(payload)?.let { cleanName(it.optString("owner")) }?.let { copy(owner = it) } ?: this
        Topics.AVATAR -> copy(picture = payload.takeIf { it.isNotEmpty() })
        Topics.STATUS -> copy(online = String(payload) == "online")
        else -> this
    }

    private fun json(payload: ByteArray) = runCatching { JSONObject(String(payload)) }.getOrNull()
    private fun id(o: JSONObject) = o.optString("id").takeIf { ID.matches(it) }

    private companion object {
        val ID = Regex("[0-9a-f]{32}")
    }
}

const val NAME_MAX = 24

/** The name as the iPod accepts it, or null when it wouldn't. */
fun cleanName(text: String): String? = text.trim(' ').takeIf { name ->
    name.isNotEmpty() && name.codePointCount(0, name.length) <= NAME_MAX && name.none { it < ' ' || it == '\u007f' }
}
