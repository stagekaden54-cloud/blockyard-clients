package com.blockyard.android

import org.junit.Assert.assertEquals
import org.junit.Test

class TouchInputTest {
    @Test
    fun centerProducesNoMovement() {
        val result = TouchInputMath.fromOffset(0f, 0f, 50f)
        assertEquals(0.0, result.directionX, 0.0001)
        assertEquals(0.0, result.directionZ, 0.0001)
    }

    @Test
    fun verticalScreenMovementMapsToForwardAndBackward() {
        val forward = TouchInputMath.fromOffset(0f, -25f, 50f)
        val backward = TouchInputMath.fromOffset(0f, 25f, 50f)
        assertEquals(0.5, forward.directionZ, 0.0001)
        assertEquals(-0.5, backward.directionZ, 0.0001)
    }

    @Test
    fun diagonalInputIsNormalizedToUnitLength() {
        val result = TouchInputMath.fromOffset(100f, -100f, 50f)
        assertEquals(1.0, kotlin.math.hypot(result.directionX, result.directionZ), 0.0001)
        assertEquals(result.directionX, result.directionZ, 0.0001)
    }

    @Test
    fun invalidRadiusProducesNeutralInput() {
        val result = TouchInputMath.fromOffset(10f, 10f, 0f)
        assertEquals(0.0, result.directionX, 0.0001)
        assertEquals(0.0, result.directionZ, 0.0001)
    }
}
