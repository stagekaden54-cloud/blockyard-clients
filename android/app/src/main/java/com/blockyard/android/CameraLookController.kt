package com.blockyard.android

import kotlin.math.PI

/** Converts viewport drag distances into a third-person orbit offset. */
internal class CameraLookController(
    private val radiansPerPixel: Float = DEFAULT_RADIANS_PER_PIXEL
) {
    @Volatile
    var yawOffset: Float = 0f
        private set

    @Volatile
    var pitchRadians: Float = DEFAULT_PITCH_RADIANS
        private set

    fun addDrag(deltaX: Float, deltaY: Float) {
        if (!deltaX.isFinite() || !deltaY.isFinite()) return
        yawOffset = wrapAngle(yawOffset - deltaX * radiansPerPixel)
        pitchRadians = (pitchRadians - deltaY * radiansPerPixel)
            .coerceIn(MIN_PITCH_RADIANS, MAX_PITCH_RADIANS)
    }

    private fun wrapAngle(value: Float): Float {
        var angle = value
        val fullTurn = (2.0 * PI).toFloat()
        while (angle > PI.toFloat()) angle -= fullTurn
        while (angle < -PI.toFloat()) angle += fullTurn
        return angle
    }

    companion object {
        private const val DEFAULT_RADIANS_PER_PIXEL = 0.006f
        private const val DEFAULT_PITCH_RADIANS = 0.30f
        private const val MIN_PITCH_RADIANS = 0.12f
        private const val MAX_PITCH_RADIANS = 1.05f
    }
}