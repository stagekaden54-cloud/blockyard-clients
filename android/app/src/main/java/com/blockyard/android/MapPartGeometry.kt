package com.blockyard.android

import kotlin.math.PI
import kotlin.math.cos
import kotlin.math.sin

/**
 * Builds batched OpenGL ES triangles for Blockyard map parts.
 *
 * Shape codes match the JNI scene snapshot: 0 box, 1 wedge, 2 cylinder.
 * Unknown codes render as boxes. Geometry is centered on the part origin and
 * rotated around Y with the same transform used by the previous cube path.
 */
internal object MapPartGeometry {
    const val FLOATS_PER_VERTEX = 7
    const val SHAPE_BOX = 0
    const val SHAPE_WEDGE = 1
    const val SHAPE_CYLINDER = 2
    const val CYLINDER_SLICES = 16

    fun shapeCode(value: Float): Int = when {
        !value.isFinite() -> SHAPE_BOX
        value >= 1.5f -> SHAPE_CYLINDER
        value >= 0.5f -> SHAPE_WEDGE
        else -> SHAPE_BOX
    }

    fun vertexCount(shape: Int): Int = when (shape) {
        SHAPE_WEDGE -> WEDGE_VERTEX_COUNT
        SHAPE_CYLINDER -> CYLINDER_VERTEX_COUNT
        else -> BOX_VERTEX_COUNT
    }

    fun floatsForShape(shape: Int): Int = vertexCount(shape) * FLOATS_PER_VERTEX

    fun append(
        out: FloatArray,
        start: Int,
        shape: Int,
        x: Float,
        y: Float,
        z: Float,
        width: Float,
        height: Float,
        depth: Float,
        rotationDegrees: Float,
        color: FloatArray,
    ): Int = when (shape) {
        SHAPE_WEDGE -> appendWedge(out, start, x, y, z, width, height, depth, rotationDegrees, color)
        SHAPE_CYLINDER -> appendCylinder(out, start, x, y, z, width, height, depth, rotationDegrees, color)
        else -> appendBox(out, start, x, y, z, width, height, depth, rotationDegrees, color)
    }

    fun appendBox(
        out: FloatArray,
        start: Int,
        x: Float,
        y: Float,
        z: Float,
        width: Float,
        height: Float,
        depth: Float,
        rotationDegrees: Float,
        color: FloatArray,
    ): Int {
        val hx = width * 0.5f
        val hy = height * 0.5f
        val hz = depth * 0.5f
        val radians = Math.toRadians(rotationDegrees.toDouble())
        val c = cos(radians).toFloat()
        val s = sin(radians).toFloat()
        var cursor = start
        for (i in BOX_VERTICES.indices step 3) {
            cursor = emit(
                out, cursor, x, y, z,
                BOX_VERTICES[i] * hx, BOX_VERTICES[i + 1] * hy, BOX_VERTICES[i + 2] * hz,
                c, s, color
            )
        }
        return cursor
    }

    private fun appendWedge(
        out: FloatArray,
        start: Int,
        x: Float,
        y: Float,
        z: Float,
        width: Float,
        height: Float,
        depth: Float,
        rotationDegrees: Float,
        color: FloatArray,
    ): Int {
        val hx = width * 0.5f
        val hy = height * 0.5f
        val hz = depth * 0.5f
        val radians = Math.toRadians(rotationDegrees.toDouble())
        val c = cos(radians).toFloat()
        val s = sin(radians).toFloat()
        // Local +Z is the high end, matching shared wedge collision.
        val lowLeftBottom = floatArrayOf(-hx, -hy, -hz)
        val lowRightBottom = floatArrayOf(hx, -hy, -hz)
        val highLeftBottom = floatArrayOf(-hx, -hy, hz)
        val highRightBottom = floatArrayOf(hx, -hy, hz)
        val highLeftTop = floatArrayOf(-hx, hy, hz)
        val highRightTop = floatArrayOf(hx, hy, hz)
        var cursor = start
        cursor = emitTriangle(out, cursor, x, y, z, c, s, color, lowLeftBottom, highRightBottom, highLeftBottom)
        cursor = emitTriangle(out, cursor, x, y, z, c, s, color, lowLeftBottom, lowRightBottom, highRightBottom)
        cursor = emitTriangle(out, cursor, x, y, z, c, s, color, highLeftBottom, highRightTop, highLeftTop)
        cursor = emitTriangle(out, cursor, x, y, z, c, s, color, highLeftBottom, highRightBottom, highRightTop)
        cursor = emitTriangle(out, cursor, x, y, z, c, s, color, lowLeftBottom, highRightTop, lowRightBottom)
        cursor = emitTriangle(out, cursor, x, y, z, c, s, color, lowLeftBottom, highLeftTop, highRightTop)
        cursor = emitTriangle(out, cursor, x, y, z, c, s, color, lowLeftBottom, highLeftBottom, highLeftTop)
        cursor = emitTriangle(out, cursor, x, y, z, c, s, color, lowRightBottom, highRightTop, highRightBottom)
        return cursor
    }

    private fun appendCylinder(
        out: FloatArray,
        start: Int,
        x: Float,
        y: Float,
        z: Float,
        width: Float,
        height: Float,
        depth: Float,
        rotationDegrees: Float,
        color: FloatArray,
    ): Int {
        val hx = width * 0.5f
        val hy = height * 0.5f
        val hz = depth * 0.5f
        val radians = Math.toRadians(rotationDegrees.toDouble())
        val c = cos(radians).toFloat()
        val s = sin(radians).toFloat()
        val topCenter = floatArrayOf(0f, hy, 0f)
        val bottomCenter = floatArrayOf(0f, -hy, 0f)
        var cursor = start
        for (slice in 0 until CYLINDER_SLICES) {
            val a0 = (2.0 * PI * slice / CYLINDER_SLICES).toFloat()
            val a1 = (2.0 * PI * (slice + 1) / CYLINDER_SLICES).toFloat()
            val x0 = cos(a0) * hx
            val z0 = sin(a0) * hz
            val x1 = cos(a1) * hx
            val z1 = sin(a1) * hz
            val bottom0 = floatArrayOf(x0, -hy, z0)
            val bottom1 = floatArrayOf(x1, -hy, z1)
            val top0 = floatArrayOf(x0, hy, z0)
            val top1 = floatArrayOf(x1, hy, z1)
            cursor = emitTriangle(out, cursor, x, y, z, c, s, color, bottom0, top1, bottom1)
            cursor = emitTriangle(out, cursor, x, y, z, c, s, color, bottom0, top0, top1)
            cursor = emitTriangle(out, cursor, x, y, z, c, s, color, topCenter, top1, top0)
            cursor = emitTriangle(out, cursor, x, y, z, c, s, color, bottomCenter, bottom0, bottom1)
        }
        return cursor
    }

    private fun emitTriangle(
        out: FloatArray,
        start: Int,
        x: Float,
        y: Float,
        z: Float,
        c: Float,
        s: Float,
        color: FloatArray,
        a: FloatArray,
        b: FloatArray,
        d: FloatArray,
    ): Int {
        var cursor = emit(out, start, x, y, z, a[0], a[1], a[2], c, s, color)
        cursor = emit(out, cursor, x, y, z, b[0], b[1], b[2], c, s, color)
        return emit(out, cursor, x, y, z, d[0], d[1], d[2], c, s, color)
    }

    private fun emit(
        out: FloatArray,
        start: Int,
        x: Float,
        y: Float,
        z: Float,
        lx: Float,
        ly: Float,
        lz: Float,
        c: Float,
        s: Float,
        color: FloatArray,
    ): Int {
        var cursor = start
        out[cursor++] = x + lx * c + lz * s
        out[cursor++] = y + ly
        out[cursor++] = z - lx * s + lz * c
        out[cursor++] = color[0]
        out[cursor++] = color[1]
        out[cursor++] = color[2]
        out[cursor++] = color[3]
        return cursor
    }

    private const val BOX_VERTEX_COUNT = 36
    private const val WEDGE_VERTEX_COUNT = 24
    private const val CYLINDER_VERTEX_COUNT = CYLINDER_SLICES * 12
    private val BOX_VERTICES = floatArrayOf(
        -1f, -1f, 1f, 1f, -1f, 1f, 1f, 1f, 1f, -1f, -1f, 1f, 1f, 1f, 1f, -1f, 1f, 1f,
        1f, -1f, -1f, -1f, -1f, -1f, -1f, 1f, -1f, 1f, -1f, -1f, -1f, 1f, -1f, 1f, 1f, -1f,
        -1f, -1f, -1f, -1f, -1f, 1f, -1f, 1f, 1f, -1f, -1f, -1f, -1f, 1f, 1f, -1f, 1f, -1f,
        1f, -1f, 1f, 1f, -1f, -1f, 1f, 1f, -1f, 1f, -1f, 1f, 1f, 1f, -1f, 1f, 1f, 1f,
        -1f, 1f, 1f, 1f, 1f, 1f, 1f, 1f, -1f, -1f, 1f, 1f, 1f, 1f, -1f, -1f, 1f, -1f,
        -1f, -1f, -1f, 1f, -1f, -1f, 1f, -1f, 1f, -1f, -1f, -1f, 1f, -1f, 1f, -1f, -1f, 1f
    )
}
