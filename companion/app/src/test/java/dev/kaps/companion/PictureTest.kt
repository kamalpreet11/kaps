package dev.kaps.companion

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test

class PictureTest {
    @Test fun best_quality_that_fits_wins() {
        val tried = mutableListOf<Int>()
        val bytes = withinLimit { q -> tried += q; ByteArray(q * 1000) }
        assertEquals(listOf(90, 80, 70, 60), tried)
        assertEquals(60_000, bytes?.size)
    }

    @Test fun exactly_64_KB_fits() = assertEquals(65536, withinLimit { ByteArray(65536) }?.size)
    @Test fun picture_that_never_fits_is_refused() = assertNull(withinLimit { ByteArray(65537) })

    @Test fun framing_keeps_the_circle_covered() {
        // A 200 x 100 picture covering a 100 box is 200 wide: 50 to spare on each side, none above.
        assertEquals(50f to 0f, keepCovered(200, 100, box = 100f, scale = 1f, x = 80f, y = 30f))
        assertEquals(-50f to 0f, keepCovered(200, 100, box = 100f, scale = 1f, x = -80f, y = -30f))
        assertEquals(80f to 30f, keepCovered(200, 100, box = 100f, scale = 2f, x = 80f, y = 30f))
    }
}
