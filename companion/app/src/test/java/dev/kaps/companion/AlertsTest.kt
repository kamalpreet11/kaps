package dev.kaps.companion

import org.junit.Assert.assertEquals
import org.junit.Test

class AlertsTest {
    private val a = Summon("a".repeat(32), 1)
    private val b = Summon("b".repeat(32), 2)

    @Test fun new_summon_rings() = assertEquals(Alert.Ring(a), nextAlert(a, rang = null, showing = null))
    @Test fun same_summon_again_does_nothing() = assertEquals(Alert.Nothing, nextAlert(a, rang = a.id, showing = a.id))
    @Test fun after_a_restart_it_comes_back_quietly() = assertEquals(Alert.Quiet(a), nextAlert(a, rang = a.id, showing = null))
    @Test fun another_summon_rings_again() = assertEquals(Alert.Ring(b), nextAlert(b, rang = a.id, showing = a.id))
    @Test fun cleared_summon_takes_it_away() = assertEquals(Alert.Remove, nextAlert(null, rang = a.id, showing = a.id))
    @Test fun nothing_to_take_away() = assertEquals(Alert.Nothing, nextAlert(null, rang = a.id, showing = null))
}
