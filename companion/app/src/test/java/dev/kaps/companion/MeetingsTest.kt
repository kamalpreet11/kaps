package dev.kaps.companion

import org.junit.Assert.assertEquals
import org.junit.Test
import java.time.ZoneId
import java.time.ZonedDateTime
import java.util.Locale

/** What counts as a meeting, and the payload, which must match the iPod's lib/kaps/meetings.c. */
class MeetingsTest {
    private val now = 1798200000L
    private val hour = 3600L
    private val day = 24 * hour
    private fun row(
        start: Long = now + hour, end: Long = start + hour, allDay: Boolean = false,
        attendee: Int = 0, status: Int = 0, availability: Int = 0, calendar: Long = 1,
    ) = CalendarRow(start, end, allDay, attendee, status, availability, calendar)
    private fun select(vararg rows: CalendarRow, chosen: Set<Long>? = null) = Meetings.select(rows.toList(), now, chosen)

    @Test fun an_ordinary_event_is_a_meeting() = assertEquals(listOf(Meeting(now + hour, now + 2 * hour)), select(row()))

    @Test fun every_calendar_counts_until_some_are_chosen() {
        val one = row(calendar = 1)
        val two = row(start = now + 3 * hour, calendar = 2)
        assertEquals(2, select(one, two).size)
        assertEquals(listOf(Meeting(now + hour, now + 2 * hour)), select(one, two, chosen = setOf(1)))
        assertEquals("several can be chosen", 2, select(one, two, row(start = now + 5 * hour, calendar = 3), chosen = setOf(1, 2)).size)
        assertEquals("a calendar added later isn't one of them", 0, select(row(calendar = 9), chosen = setOf(1)).size)
        assertEquals("none chosen is no meetings", 0, select(one, two, chosen = emptySet()).size)
    }

    @Test fun the_choice_is_said_in_a_few_words() {
        val all = listOf(PhoneCalendar(1, "Work", "a@example.com"), PhoneCalendar(2, "Home", "a@example.com"), PhoneCalendar(3, "Birthdays", "b@example.com"))
        assertEquals("All calendars", Meetings.chosenLine(null, all))
        assertEquals("None chosen", Meetings.chosenLine(emptySet(), all))
        assertEquals("Work", Meetings.chosenLine(setOf(1), all))
        assertEquals("2 calendars", Meetings.chosenLine(setOf(1, 3), all))
        assertEquals("one that has gone from the phone doesn't count", "Home", Meetings.chosenLine(setOf(2, 77), all))
    }

    @Test fun ticking_every_calendar_means_all_of_them() {
        assertEquals(null, Meetings.choice(setOf(1, 2, 3), setOf(1, 2, 3)))
        assertEquals(setOf(1L, 3L), Meetings.choice(setOf(1, 3), setOf(1, 2, 3)))
        assertEquals(emptySet<Long>(), Meetings.choice(emptySet(), setOf(1, 2, 3)))
    }

    @Test fun all_day_declined_cancelled_and_free_events_are_left_out() {
        assertEquals(emptyList<Meeting>(), select(row(allDay = true)))
        assertEquals(emptyList<Meeting>(), select(row(attendee = 2)))
        assertEquals(emptyList<Meeting>(), select(row(status = 2)))
        assertEquals(emptyList<Meeting>(), select(row(availability = 1)))
    }

    @Test fun accepted_tentative_and_busy_events_stay() =
        assertEquals(3, select(row(attendee = 1), row(start = now + 3 * hour, attendee = 4, status = 1), row(start = now + 5 * hour, availability = 2)).size)

    @Test fun a_meeting_must_end_after_now() {
        assertEquals(emptyList<Meeting>(), select(row(start = now - 2 * hour, end = now - hour)))
        assertEquals(emptyList<Meeting>(), select(row(start = now - hour, end = now)))
        assertEquals("one that is on", listOf(Meeting(now - hour, now + 1)), select(row(start = now - hour, end = now + 1)))
    }

    @Test fun a_meeting_must_start_within_a_day() {
        assertEquals(listOf(Meeting(now + day - 1, now + day + hour)), select(row(start = now + day - 1, end = now + day + hour)))
        assertEquals(emptyList<Meeting>(), select(row(start = now + day)))
        assertEquals(emptyList<Meeting>(), select(row(start = now + day + hour)))
    }

    @Test fun a_meeting_must_end_after_it_starts() {
        assertEquals(emptyList<Meeting>(), select(row(start = now + hour, end = now + hour)))
        assertEquals(emptyList<Meeting>(), select(row(start = now + 2 * hour, end = now + hour)))
    }

    @Test fun the_same_times_are_sent_once() {
        val twice = select(row(calendar = 1), row(calendar = 2), row(end = now + 3 * hour))
        assertEquals(listOf(Meeting(now + hour, now + 2 * hour), Meeting(now + hour, now + 3 * hour)), twice)
    }

    @Test fun meetings_are_sorted_by_start_then_end() {
        val sorted = select(row(start = now + 5 * hour), row(start = now + hour, end = now + 4 * hour), row(start = now + hour, end = now + 2 * hour), row(start = now - hour, end = now + hour))
        assertEquals(listOf(Meeting(now - hour, now + hour), Meeting(now + hour, now + 2 * hour), Meeting(now + hour, now + 4 * hour), Meeting(now + 5 * hour, now + 6 * hour)), sorted)
    }

    @Test fun at_most_32_are_sent_and_they_are_the_soonest() {
        val many = (40 downTo 1).map { row(start = now + it * hour / 2) } // every half hour, all inside the day
        val kept = Meetings.select(many, now, null)
        assertEquals(32, kept.size)
        assertEquals(now + hour / 2, kept.first().start)
        assertEquals(now + 16 * hour, kept.last().start)
    }

    @Test fun off_sends_an_empty_list() {
        assertEquals(emptyList<Meeting>(), Meetings.toSend(on = false, listOf(row()), now, null))
        assertEquals(listOf(Meeting(now + hour, now + 2 * hour)), Meetings.toSend(on = true, listOf(row()), now, null))
    }

    @Test fun payload_is_what_the_ipod_reads() {
        assertEquals("kaps/ipod/meetings", Topics.MEETINGS)
        assertEquals(
            """{"v":1,"updated":1798200000,"events":[{"start":1798203600,"end":1798207200},{"start":1798210800,"end":1798214400}]}""",
            String(Payloads.meetings(now, listOf(Meeting(now + hour, now + 2 * hour), Meeting(now + 3 * hour, now + 4 * hour)))),
        )
        assertEquals("""{"v":1,"updated":1798200000,"events":[]}""", String(Payloads.meetings(now, emptyList())))
    }

    @Test fun the_phone_ignores_its_own_list() {
        val ipod = Ipod(owner = "Sam")
        assertEquals(ipod, ipod.heard(Topics.MEETINGS, Payloads.meetings(now, listOf(Meeting(now + hour, now + 2 * hour)))))
    }

    @Test fun the_next_line_names_the_day_and_the_time() {
        val zone = ZoneId.of("America/New_York")
        val noon = ZonedDateTime.of(2026, 12, 28, 12, 0, 0, 0, zone).toEpochSecond() // a Monday
        val time = { at: Long -> "t${(at - noon) / hour}" }
        fun line(vararg events: Meeting) = Meetings.nextLine(events.toList(), noon, zone, Locale.US, time)
        assertEquals("No meetings in the next 24 hours", line())
        assertEquals("Next: today t2", line(Meeting(noon + 2 * hour, noon + 3 * hour), Meeting(noon + 30 * hour, noon + 31 * hour)))
        assertEquals("Next: tomorrow t21", line(Meeting(noon + 21 * hour, noon + 22 * hour)))
        assertEquals("Next: Thu t70", line(Meeting(noon + 70 * hour, noon + 71 * hour)))
        assertEquals("On now until t1", line(Meeting(noon - hour, noon + hour)))
    }
}
