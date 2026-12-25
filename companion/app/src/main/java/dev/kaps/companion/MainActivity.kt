package dev.kaps.companion

import android.content.Intent
import android.graphics.Color
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.SystemBarStyle
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.compose.runtime.mutableStateOf
import dev.kaps.companion.ui.KapsTheme
import dev.kaps.companion.ui.Kaps
import dev.kaps.companion.ui.Screen

class MainActivity : ComponentActivity() {
    private val screen = mutableStateOf(Screen.DEVICES)

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        // Light icons on the dark ground, whatever the phone's theme.
        enableEdgeToEdge(SystemBarStyle.dark(Color.TRANSPARENT), SystemBarStyle.dark(Color.TRANSPARENT))
        savedInstanceState?.getString(SCREEN)?.let { screen.value = Screen.valueOf(it) }
        if (savedInstanceState == null) follow(intent)
        KapsService.start(this)
        setContent { KapsTheme { Kaps(application as KapsApp, screen) } }
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        follow(intent)
    }

    override fun onSaveInstanceState(outState: Bundle) {
        super.onSaveInstanceState(outState)
        outState.putString(SCREEN, screen.value.name)
    }

    /** The summon notification opens the iPod's screen. */
    private fun follow(intent: Intent) {
        if (intent.getBooleanExtra(IPOD, false)) screen.value = Screen.IPOD
    }

    companion object {
        const val IPOD = "ipod"
        private const val SCREEN = "screen"
    }
}
