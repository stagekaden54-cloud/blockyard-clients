package com.blockyard.android

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

class CameraCollisionSolverTest {
    @Test
    fun detectsThinObstacleBetweenFormerSamplePoints() {
        val wall = CameraCollisionBounds(4.8f, -1f, -1f, 5.2f, 1f, 1f)
        val hit = CameraCollisionSolver.firstHitFraction(
            0f, 0f, 0f, 10f, 0f, 0f, listOf(wall), 0f
        )
        assertEquals(0.48f, hit!!, 0.0001f)
    }

    @Test
    fun appliesCameraClearanceAroundObstacle() {
        val wall = CameraCollisionBounds(5f, -1f, -1f, 6f, 1f, 1f)
        val hit = CameraCollisionSolver.firstHitFraction(
            0f, 0f, 0f, 10f, 0f, 0f, listOf(wall), 0.5f
        )
        assertEquals(0.45f, hit!!, 0.0001f)
    }

    @Test
    fun returnsNullWhenSegmentMissesObstacle() {
        val wall = CameraCollisionBounds(4f, 2f, 4f, 6f, 4f, 6f)
        assertNull(CameraCollisionSolver.firstHitFraction(
            0f, 0f, 0f, 10f, 0f, 0f, listOf(wall), 0f
        ))
    }

    @Test
    fun detectsStartingInsideObstacleAtZeroDistance() {
        val wall = CameraCollisionBounds(-1f, -1f, -1f, 1f, 1f, 1f)
        assertEquals(0f, CameraCollisionSolver.firstHitFraction(
            0f, 0f, 0f, 10f, 0f, 0f, listOf(wall), 0f
        )!!, 0f)
    }

    @Test
    fun ignoresNonFiniteSegmentInput() {
        val wall = CameraCollisionBounds(4f, -1f, -1f, 6f, 1f, 1f)
        assertNull(CameraCollisionSolver.firstHitFraction(
            0f, 0f, 0f, Float.NaN, 0f, 0f, listOf(wall), 0f
        ))
    }
}
