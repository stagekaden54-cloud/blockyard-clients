package com.blockyard.android

import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

class CameraLookControllerTest {
    @Test
    fun horizontalDragOrbitsWithoutChangingPitch() {
        val camera = CameraLookController()
        val initialPitch = camera.pitchRadians

        camera.addDrag(100f, 0f)

        assertEquals(-0.6f, camera.yawOffset, 0.0001f)
        assertEquals(initialPitch, camera.pitchRadians, 0.0001f)
    }

    @Test
    fun verticalDragClampsPitchAtBothLimits() {
        val camera = CameraLookController()

        camera.addDrag(0f, -10_000f)
        assertTrue(camera.pitchRadians <= 1.05f)

        camera.addDrag(0f, 10_000f)
        assertTrue(camera.pitchRadians >= 0.12f)
    }

    @Test
    fun nonFiniteInputIsIgnored() {
        val camera = CameraLookController()
        val yaw = camera.yawOffset
        val pitch = camera.pitchRadians

        camera.addDrag(Float.NaN, Float.POSITIVE_INFINITY)

        assertEquals(yaw, camera.yawOffset, 0f)
        assertEquals(pitch, camera.pitchRadians, 0f)
    }
}