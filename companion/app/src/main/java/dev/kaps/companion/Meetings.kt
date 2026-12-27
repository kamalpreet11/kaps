package dev.kaps.companion

import java.time.Instant
import java.time.ZoneId
import java.time.format.TextStyle
import java.util.Locale

/** When one meeting starts and ends, in Unix seconds. This is all the iPod is told about it. */
data class Meeting(val start: Long, val end: Long)

/** One row of the phone's calendar, cut down to what the rule needs. Times in Unix seconds. */
data class CalendarRow(
    val start: Long,
    val end: Long,
    val allDay: Boolean,
    val attendeeStatus: Int,
    val status: Int,
    val availability: Int,
    val calendar: Long,
)

/** Which calendar rows count as meetings. No Android in here, so it is unit tested. */
object Meetings {
    /** How far ahead the iPod is told, the same day the Glance knob gets. */
    const val WINDOW_S = 24 * 3600L
    /** The most the iPod reads: lib/kaps/meetings.c. */
    const val MAX = 32

    // CalendarContract's values, copied so this file needs no Android.
    private const val DECLINED = 2
    private const val CANCELLED = 2
    private const val FREE = 1

    /**
     * A meeting is in a [chosen] calendar (any calendar when that is null), not
     * all-day, not declined, not cancelled and not marked free; it ends after
     * [now] and starts within 24 hours of it. The same times are sent once,
     * soonest first.
     */
    fun select(rows: List<CalendarRow>, now: Long, chosen: Set<Long>?): List<Meeting> = rows.asSequence()
        .filter { chosen == null || it.calendar in chosen }
        .filter { !it.allDay && it.attendeeStatus != DECLINED && it.status != CANCELLED && it.availability != FREE }
        .filter { it.end > now && it.start < now + WINDOW_S && it.end > it.start }
        .map { Meeting(it.start, it.end) }
        .distinct()
        .sortedWith(compareBy({ it.start }, { it.end }))
        .take(MAX)
        .toList()

    /** The list for the iPod: empty while "Meetings on the iPod" is off. */
    fun toSend(on: Boolean, rows: List<CalendarRow>, now: Long, chosen: Set<Long>?): List<Meeting> =
        if (on) select(rows, now, chosen) else emptyList()

    /**
     * What the owner ticked, as it is kept: null when every calendar is ticked,
     * so one added to the phone later counts too; otherwise just those ticked.
     */
    fun choice(ticked: Set<Long>, all: Set<Long>): Set<Long>? = if (all.isNotEmpty() && ticked.containsAll(all)) null else ticked

    /** The choice in a few words: "All calendars", "None chosen", the one's name, or "3 calendars". */
    fun chosenLine(chosen: Set<Long>?, calendars: List<PhoneCalendar>): String {
        if (chosen == null) return "All calendars"
        val names = calendars.filter { it.id in chosen }.map { it.name.ifEmpty { "Calendar" } }
        return when (names.size) {
            0 -> "None chosen"
            1 -> names[0]
            else -> "${names.size} calendars"
        }
    }

    /** The first meeting of a list from [select], for the owner to check: "Next: today 2:00 PM". */
    fun nextLine(events: List<Meeting>, now: Long, zone: ZoneId, locale: Locale, time: (Long) -> String): String {
        val next = events.firstOrNull() ?: return "No meetings in the next 24 hours"
        if (next.start <= now) return "On now until ${time(next.end)}"
        fun date(at: Long) = Instant.ofEpochSecond(at).atZone(zone).toLocalDate()
        val day = when (date(next.start)) {
            date(now) -> "today"
            date(now).plusDays(1) -> "tomorrow"
            else -> date(next.start).dayOfWeek.getDisplayName(TextStyle.SHORT, locale)
        }
        return "Next: $day ${time(next.start)}"
    }
}
