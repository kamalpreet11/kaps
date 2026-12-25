package dev.kaps.companion

import android.content.Context
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.ImageDecoder
import android.graphics.Matrix
import android.graphics.Paint
import android.net.Uri
import java.io.ByteArrayOutputStream
import kotlin.math.max

/** The iPod's limits (lib/kaps/summon.h). */
const val PICTURE_SIDE = 320
const val PICTURE_MAX = 65536

/** The best quality whose bytes fit, or null when none does. */
fun withinLimit(encode: (quality: Int) -> ByteArray): ByteArray? =
    generateSequence(90) { it - 10 }.takeWhile { it >= 20 }.map(encode).firstOrNull { it.size <= PICTURE_MAX }

/** The nearest move, in box pixels, that leaves no gap in a box the picture was fitted to cover. */
fun keepCovered(width: Int, height: Int, box: Float, scale: Float, x: Float, y: Float): Pair<Float, Float> {
    val cover = max(box / width, box / height) * scale
    val spareX = (width * cover - box) / 2
    val spareY = (height * cover - box) / 2
    return x.coerceIn(-spareX, spareX) + 0f to y.coerceIn(-spareY, spareY) + 0f // + 0f turns -0 into 0
}

object Pictures {
    fun open(context: Context, uri: Uri, longest: Int = 2048): Bitmap =
        ImageDecoder.decodeBitmap(ImageDecoder.createSource(context.contentResolver, uri)) { decoder, info, _ ->
            decoder.allocator = ImageDecoder.ALLOCATOR_SOFTWARE
            val side = max(info.size.width, info.size.height)
            if (side > longest) decoder.setTargetSize(max(1, info.size.width * longest / side), max(1, info.size.height * longest / side))
        }

    /** What the box showed, as the JPEG the iPod takes. */
    fun frame(source: Bitmap, box: Float, scale: Float, x: Float, y: Float): ByteArray? {
        val out = Bitmap.createBitmap(PICTURE_SIDE, PICTURE_SIDE, Bitmap.Config.ARGB_8888)
        val cover = max(box / source.width, box / source.height) * scale
        val matrix = Matrix().apply {
            postTranslate(-source.width / 2f, -source.height / 2f)
            postScale(cover, cover)
            postTranslate(box / 2 + x, box / 2 + y)
            postScale(PICTURE_SIDE / box, PICTURE_SIDE / box)
        }
        Canvas(out).apply {
            drawColor(0xFF141414.toInt()) // behind a picture with see-through parts: the iPod's page
            drawBitmap(source, matrix, Paint(Paint.FILTER_BITMAP_FLAG or Paint.ANTI_ALIAS_FLAG))
        }
        return withinLimit { quality -> ByteArrayOutputStream().also { out.compress(Bitmap.CompressFormat.JPEG, quality, it) }.toByteArray() }
    }
}
