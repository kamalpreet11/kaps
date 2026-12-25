package dev.kaps.companion

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

/** The topics and payloads, which must match the iPod's lib/kaps/summon.c, and the rule both share. */
class IpodTest {
    private val a = "0123456789abcdef0123456789abcdef"
    private val b = "f".repeat(32)
    private fun Ipod.heard(topic: String, text: String) = heard(topic, text.toByteArray())
    private val summoned = Ipod().heard("kaps/ipod/summon", """{"id":"$a","at":1798200000}""")

    @Test fun summon_is_active_until_its_own_id_is_cleared() {
        assertEquals(Summon(a, 1798200000), summoned.active)
        assertEquals(a, summoned.heard("kaps/ipod/clear", """{"id":"$b"}""").active?.id)
        assertNull(summoned.heard("kaps/ipod/clear", """{"id":"$a"}""").active)
    }

    @Test fun clear_may_arrive_before_its_summon() =
        assertNull(Ipod().heard("kaps/ipod/clear", """{"id":"$a"}""").heard("kaps/ipod/summon", """{"id":"$a","at":1}""").active)

    @Test fun new_summon_after_a_clear_is_active() =
        assertEquals(b, summoned.heard("kaps/ipod/clear", """{"id":"$a"}""").heard("kaps/ipod/summon", """{"id":"$b","at":2}""").active?.id)

    @Test fun bad_payloads_change_nothing() {
        for (bad in listOf("", "[]", "{}", """{"id":"abc"}""", """{"id":"${a.uppercase()}"}""", "\u0000")) {
            assertEquals(summoned, summoned.heard("kaps/ipod/summon", bad))
            assertEquals(summoned, summoned.heard("kaps/ipod/clear", bad))
        }
        assertEquals(summoned, summoned.heard("kaps/other/summon", """{"id":"$b","at":1}"""))
    }

    @Test fun status_and_name_are_read() {
        assertNull(Ipod().online)
        assertEquals(true, Ipod().heard("kaps/ipod/status", "online").online)
        assertEquals(false, Ipod().heard("kaps/ipod/status", "offline").online)
        assertEquals("Sam", Ipod().heard("kaps/ipod/config", """{"owner":"Sam"}""").owner)
    }

    @Test fun picture_is_kept_and_an_empty_one_removes_it() {
        val with = Ipod().heard("kaps/ipod/avatar", byteArrayOf(-1, -40, -1, 1))
        assertEquals(4, with.picture?.size)
        assertNull(with.heard("kaps/ipod/avatar", ByteArray(0)).picture)
    }

    @Test fun payloads_are_what_the_ipod_reads() {
        assertEquals("""{"id":"$a"}""", String(Payloads.clear(a)))
        assertEquals("""{"owner":"Sam \"S\""}""", String(Payloads.config("Sam \"S\"")))
    }

    @Test fun names_follow_the_ipods_limits() {
        assertEquals("Sam", cleanName("  Sam "))
        assertNull(cleanName("  "))
        assertNull(cleanName("a\nb"))
        assertEquals("é".repeat(24), cleanName("é".repeat(24)))
        assertNull(cleanName("a".repeat(25)))
        assertEquals("an emoji is one character", "😀".repeat(24), cleanName("😀".repeat(24)))
    }
}
