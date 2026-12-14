package com.blockyard.android

/**
 * One validated remote-player record from the JNI scene snapshot.
 *
 * Layout: player ID, position XYZ, yaw, moving flag, RGB.
 */
internal data class RemotePlayerSnapshot(
    val id: Int,
    val x: Float,
    val y: Float,
    val z: Float,
    val yaw: Float,
    val moving: Boolean,
    val red: Float,
    val green: Float,
    val blue: Float
)

internal object RemotePlayerSnapshotReader {
    const val FLOATS_PER_REMOTE = 9
    private const val MAX_REMOTE_PLAYERS = 64

    fun read(scene: FloatArray, offset: Int, declaredCount: Int): List<RemotePlayerSnapshot> {
        if (offset < 0 || offset > scene.size || declaredCount <= 0) return emptyList()
        val available = (scene.size - offset) / FLOATS_PER_REMOTE
        val count = minOf(declaredCount.coerceAtMost(MAX_REMOTE_PLAYERS), available)
        val result = ArrayList<RemotePlayerSnapshot>(count)
        for (index in 0 until count) {
            val start = offset + index * FLOATS_PER_REMOTE
            val record = scene.copyOfRange(start, start + FLOATS_PER_REMOTE)
            if (record.any { !it.isFinite() }) continue
            result.add(
                RemotePlayerSnapshot(
                    id = record[0].toInt(),
                    x = record[1],
                    y = record[2],
                    z = record[3],
                    yaw = record[4],
                    moving = record[5] > 0.5f,
                    red = record[6].coerceIn(0f, 1f),
                    green = record[7].coerceIn(0f, 1f),
                    blue = record[8].coerceIn(0f, 1f)
                )
            )
        }
        return result
    }
}
