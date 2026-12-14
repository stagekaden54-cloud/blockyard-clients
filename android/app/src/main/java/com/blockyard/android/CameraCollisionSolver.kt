package com.blockyard.android

import kotlin.math.abs
import kotlin.math.max
import kotlin.math.min

/** Axis-aligned world-space bounds used by the third-person camera boom. */
internal data class CameraCollisionBounds(
    val minX: Float, val minY: Float, val minZ: Float,
    val maxX: Float, val maxY: Float, val maxZ: Float
)

/**
 * Swept segment collision against expanded AABBs. Expanding each bound by the
 * camera radius gives the camera a clearance margin without sampling gaps.
 */
internal object CameraCollisionSolver {
    fun firstHitFraction(
        startX: Float, startY: Float, startZ: Float,
        endX: Float, endY: Float, endZ: Float,
        obstacles: List<CameraCollisionBounds>,
        padding: Float
    ): Float? {
        val values = floatArrayOf(startX, startY, startZ, endX, endY, endZ, padding)
        if (values.any { !it.isFinite() }) return null
        val safePadding = padding.coerceAtLeast(0f)
        var firstHit: Float? = null
        for (box in obstacles) {
            val x = axisInterval(startX, endX - startX, box.minX - safePadding, box.maxX + safePadding) ?: continue
            val y = axisInterval(startY, endY - startY, box.minY - safePadding, box.maxY + safePadding) ?: continue
            val z = axisInterval(startZ, endZ - startZ, box.minZ - safePadding, box.maxZ + safePadding) ?: continue
            val entry = max(x.first, max(y.first, z.first))
            val exit = min(x.second, min(y.second, z.second))
            if (entry <= exit && exit >= 0f && entry <= 1f) {
                val fraction = entry.coerceIn(0f, 1f)
                if (firstHit == null || fraction < firstHit) firstHit = fraction
            }
        }
        return firstHit
    }

    private fun axisInterval(origin: Float, delta: Float, minimum: Float, maximum: Float): Pair<Float, Float>? {
        if (abs(delta) < PARALLEL_EPSILON) {
            return if (origin in minimum..maximum) 0f to 1f else null
        }
        val first = (minimum - origin) / delta
        val second = (maximum - origin) / delta
        return min(first, second) to max(first, second)
    }

    private const val PARALLEL_EPSILON = 0.000001f
}
