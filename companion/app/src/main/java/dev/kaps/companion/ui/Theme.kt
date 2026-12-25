package dev.kaps.companion.ui

import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.material3.darkColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.Font
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontVariation
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.em
import androidx.compose.ui.unit.sp
import dev.kaps.companion.R

/** Glance's palette: cyan for what is live, amber for a summon. */
object Ink {
    val Ground = Color(0xFF08090C)
    val Raised = Color(0xFF121316)
    val Cyan = Color(0xFF00F0FF)
    val Amber = Color(0xFFFF9500)
    val Text = Color(0xFFF5F7FA)
    val Muted = Color(0xFF8F9CAE)
    val Slate = Color(0xFF414955)
    val Danger = Color(0xFFFFB4AB)
    val Hairline = Color.White.copy(alpha = 0.08f)
    val Glass = Color.White.copy(alpha = 0.04f)
}

private fun face(res: Int, vararg weights: FontWeight) =
    FontFamily(weights.map { Font(res, weight = it, variationSettings = FontVariation.Settings(FontVariation.weight(it.weight))) })

private val Grotesk = face(R.font.space_grotesk, FontWeight.Normal, FontWeight.Medium, FontWeight.SemiBold)
private val Mono = face(R.font.jetbrains_mono, FontWeight.Medium, FontWeight.SemiBold)

object Type {
    val title = TextStyle(fontFamily = Grotesk, fontSize = 26.sp, fontWeight = FontWeight.SemiBold, lineHeight = 30.sp, letterSpacing = (-0.02).em)
    val name = TextStyle(fontFamily = Grotesk, fontSize = 18.sp, fontWeight = FontWeight.SemiBold, lineHeight = 22.sp)
    val body = TextStyle(fontFamily = Grotesk, fontSize = 16.sp, fontWeight = FontWeight.Medium, lineHeight = 22.sp)
    val small = TextStyle(fontFamily = Grotesk, fontSize = 14.sp, fontWeight = FontWeight.Normal, lineHeight = 19.sp)
    val meta = TextStyle(fontFamily = Mono, fontSize = 12.sp, fontWeight = FontWeight.Medium, lineHeight = 16.sp)
}

val CardShape = RoundedCornerShape(24.dp)

@Composable
fun KapsTheme(content: @Composable () -> Unit) = MaterialTheme(
    colorScheme = darkColorScheme(
        primary = Ink.Cyan, onPrimary = Ink.Ground, secondary = Ink.Amber, onSecondary = Ink.Ground,
        background = Ink.Ground, onBackground = Ink.Text, surface = Ink.Ground, onSurface = Ink.Text,
        surfaceVariant = Ink.Raised, onSurfaceVariant = Ink.Muted, outline = Ink.Slate, error = Ink.Danger, onError = Ink.Ground,
    ),
    content = content,
)

/** A pill button; `fill` makes it the main one. */
@Composable
fun Pill(text: String, onClick: () -> Unit, modifier: Modifier = Modifier, fill: Color? = null, enabled: Boolean = true) = Button(
    onClick = onClick, modifier = modifier, enabled = enabled, shape = CircleShape, contentPadding = PaddingValues(horizontal = 20.dp, vertical = 10.dp),
    border = if (fill == null) BorderStroke(1.dp, Ink.Slate) else null,
    colors = ButtonDefaults.buttonColors(
        containerColor = fill ?: Ink.Glass, contentColor = if (fill == null) Ink.Text else Ink.Ground,
        disabledContainerColor = Ink.Glass, disabledContentColor = Ink.Muted,
    ),
) { Text(text, style = Type.body) }
