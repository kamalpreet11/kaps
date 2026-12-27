package dev.kaps.companion

import android.Manifest
import android.content.ContentUris
import android.content.Context
import android.content.pm.PackageManager
import android.provider.CalendarContract

/** A calendar on the phone, for the owner to tick. */
data class PhoneCalendar(val id: Long, val name: String, val account: String)

/** Reads the phone's calendar. What counts as a meeting is decided in Meetings.kt, so it can be tested. */
class Calendars(private val context: Context) {
    val allowed: Boolean get() = context.checkSelfPermission(Manifest.permission.READ_CALENDAR) == PackageManager.PERMISSION_GRANTED

    fun list(): List<PhoneCalendar> {
        if (!allowed) return emptyList()
        val columns = arrayOf(CalendarContract.Calendars._ID, CalendarContract.Calendars.CALENDAR_DISPLAY_NAME, CalendarContract.Calendars.ACCOUNT_NAME)
        val found = mutableListOf<PhoneCalendar>()
        context.contentResolver.query(CalendarContract.Calendars.CONTENT_URI, columns, null, null, null)?.use { c ->
            while (c.moveToNext()) found += PhoneCalendar(c.getLong(0), c.getString(1).orEmpty(), c.getString(2).orEmpty())
        }
        return found.sortedWith(compareBy({ it.account }, { it.name }))
    }

    /** Everything on the calendar from [now] for 24 hours, one already on included. */
    fun rows(now: Long): List<CalendarRow> {
        if (!allowed) return emptyList()
        val span = CalendarContract.Instances.CONTENT_URI.buildUpon().also {
            ContentUris.appendId(it, now * 1000)
            ContentUris.appendId(it, (now + Meetings.WINDOW_S) * 1000)
        }.build()
        val columns = arrayOf(
            CalendarContract.Instances.BEGIN, CalendarContract.Instances.END, CalendarContract.Instances.ALL_DAY,
            CalendarContract.Instances.SELF_ATTENDEE_STATUS, CalendarContract.Instances.STATUS,
            CalendarContract.Instances.AVAILABILITY, CalendarContract.Instances.CALENDAR_ID,
        )
        val found = mutableListOf<CalendarRow>()
        context.contentResolver.query(span, columns, null, null, null)?.use { c ->
            while (c.moveToNext()) found += CalendarRow(
                start = c.getLong(0) / 1000, end = c.getLong(1) / 1000, allDay = c.getInt(2) != 0,
                attendeeStatus = c.getInt(3), status = c.getInt(4), availability = c.getInt(5), calendar = c.getLong(6),
            )
        }
        return found
    }
}
