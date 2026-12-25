package dev.kaps.companion

/** What to do with the notification. */
sealed interface Alert {
    data class Ring(val summon: Summon) : Alert
    data class Quiet(val summon: Summon) : Alert
    data object Remove : Alert
    data object Nothing : Alert
}

/**
 * A summon rings once. [rang] is the last id that did, kept across restarts;
 * [showing] is the id in the notification now. After a restart an unanswered
 * summon comes back without sound.
 */
fun nextAlert(active: Summon?, rang: String?, showing: String?): Alert = when {
    active == null -> if (showing == null) Alert.Nothing else Alert.Remove
    active.id == showing -> Alert.Nothing
    active.id == rang -> Alert.Quiet(active)
    else -> Alert.Ring(active)
}
