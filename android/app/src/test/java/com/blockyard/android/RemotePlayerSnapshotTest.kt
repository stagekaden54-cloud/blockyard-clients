package com.blockyard.android

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class RemotePlayerSnapshotTest {
    @Test
    fun readsIdentityTransformMovementAndColor() {
        val records = RemotePlayerSnapshotReader.read(
            floatArrayOf(42f, 1f, 2f, 3f, 0.5f, 1f, 0.2f, 0.4f, 0.8f),
            0,
            1
        )

        assertEquals(1, records.size)
        val player = records.single()
        assertEquals(42, player.id)
        assertEquals(1f, player.x, 0.0001f)
        assertEquals(2f, player.y, 0.0001f)
        assertEquals(3f, player.z, 0.0001f)
        assertEquals(0.5f, player.yaw, 0.0001f)
        assertTrue(player.moving)
        assertEquals(0.2f, player.red, 0.0001f)
        assertEquals(0.4f, player.green, 0.0001f)
        assertEquals(0.8f, player.blue, 0.0001f)
    }

    @Test
    fun clampsColorsToValidOpenGlRange() {
        val player = RemotePlayerSnapshotReader.read(
            floatArrayOf(7f, 0f, 0f, 0f, 0f, 0f, -1f, 0.5f, 2f),
            0,
            1
        ).single()

        assertEquals(0f, player.red, 0.0001f)
        assertEquals(0.5f, player.green, 0.0001f)
        assertEquals(1f, player.blue, 0.0001f)
    }

    @Test
    fun ignoresTruncatedAndNonFiniteRecords() {
        val truncated = RemotePlayerSnapshotReader.read(
            floatArrayOf(1f, 2f, 3f, 4f, 5f),
            0,
            1
        )
        val invalid = RemotePlayerSnapshotReader.read(
            floatArrayOf(1f, 0f, 0f, Float.NaN, 0f, 0f, 1f, 1f, 1f),
            0,
            1
        )

        assertTrue(truncated.isEmpty())
        assertTrue(invalid.isEmpty())
    }

    @Test
    fun capsRemotePlayerCountAtSixtyFour() {
        val records = FloatArray(65 * RemotePlayerSnapshotReader.FLOATS_PER_REMOTE)
        for (index in 0 until 65) {
            records[index * 9] = index.toFloat()
            records[index * 9 + 6] = 1f
            records[index * 9 + 7] = 1f
            records[index * 9 + 8] = 1f
        }

        val result = RemotePlayerSnapshotReader.read(records, 0, 65)

        assertEquals(64, result.size)
    }

    @Test
    fun movementFlagDefaultsToFalseForStationaryPlayer() {
        val player = RemotePlayerSnapshotReader.read(
            floatArrayOf(3f, 0f, 0f, 0f, 0f, 0f, 1f, 1f, 1f),
            0,
            1
        ).single()

        assertFalse(player.moving)
    }
}
