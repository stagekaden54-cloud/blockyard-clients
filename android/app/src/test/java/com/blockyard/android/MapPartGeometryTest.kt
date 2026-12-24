package com.blockyard.android

import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test
import kotlin.math.abs
import kotlin.math.hypot

class MapPartGeometryTest {
    private val color = floatArrayOf(0.2f, 0.4f, 0.6f, 1f)

    @Test
    fun mapsSnapshotShapeCodes() {
        assertEquals(MapPartGeometry.SHAPE_BOX, MapPartGeometry.shapeCode(0f))
        assertEquals(MapPartGeometry.SHAPE_WEDGE, MapPartGeometry.shapeCode(1f))
        assertEquals(MapPartGeometry.SHAPE_CYLINDER, MapPartGeometry.shapeCode(2f))
        assertEquals(MapPartGeometry.SHAPE_BOX, MapPartGeometry.shapeCode(Float.NaN))
    }

    @Test
    fun boxKeepsThePreviousCubeVertexCount() {
        val mesh = build(MapPartGeometry.SHAPE_BOX, width = 4f, height = 2f, depth = 6f)
        assertEquals(36, mesh.vertexCount)
        assertEquals(-2f, mesh.minX, 0.0001f)
        assertEquals(2f, mesh.maxX, 0.0001f)
        assertEquals(0f, mesh.minY, 0.0001f)
        assertEquals(2f, mesh.maxY, 0.0001f)
        assertEquals(-3f, mesh.minZ, 0.0001f)
        assertEquals(3f, mesh.maxZ, 0.0001f)
    }

    @Test
    fun wedgeRisesTowardLocalPositiveZ() {
        val mesh = build(MapPartGeometry.SHAPE_WEDGE, width = 4f, height = 2f, depth = 6f)
        assertEquals(24, mesh.vertexCount)
        val lowTop = mesh.maxYWhere { it.z < -2.9f }
        val highTop = mesh.maxYWhere { it.z > 2.9f }
        assertEquals(0f, lowTop, 0.0001f)
        assertEquals(2f, highTop, 0.0001f)
        assertTrue(highTop > lowTop)
        assertTrue(mesh.slopeNormalY() > 0f)
        assertTrue(mesh.slopeNormalZ() < 0f)
    }

    @Test
    fun cylinderUsesEllipticalFootprint() {
        val mesh = build(MapPartGeometry.SHAPE_CYLINDER, width = 4f, height = 2f, depth = 6f)
        assertEquals(MapPartGeometry.CYLINDER_SLICES * 12, mesh.vertexCount)
        assertEquals(0f, mesh.minY, 0.0001f)
        assertEquals(2f, mesh.maxY, 0.0001f)
        assertTrue(mesh.maxX <= 2.0001f)
        assertTrue(mesh.maxZ <= 3.0001f)
        val rim = mesh.vertices.filter { abs(it.y - 2f) < 0.0001f && hypot(it.x, it.z) > 0.1f }
        assertTrue(rim.isNotEmpty())
        for (vertex in rim) {
            val ellipse = (vertex.x / 2f) * (vertex.x / 2f) + (vertex.z / 3f) * (vertex.z / 3f)
            assertEquals(1f, ellipse, 0.02f)
        }
        assertTrue(mesh.vertices.none { abs(it.x) > 1.9f && abs(it.z) > 2.9f })
    }

    @Test
    fun rotationTurnsTheWedgeHighEndTowardPositiveX() {
        val mesh = build(
            MapPartGeometry.SHAPE_WEDGE,
            width = 4f,
            height = 2f,
            depth = 6f,
            rotationDegrees = 90f
        )
        val highEnd = mesh.vertices.filter { it.y > 1.9f }
        assertTrue(highEnd.isNotEmpty())
        assertTrue(highEnd.all { it.x > 2.9f })
    }

    private fun build(
        shape: Int,
        width: Float,
        height: Float,
        depth: Float,
        rotationDegrees: Float = 0f,
    ): Mesh {
        val data = FloatArray(MapPartGeometry.floatsForShape(shape))
        val cursor = MapPartGeometry.append(
            data, 0, shape, 0f, 1f, 0f, width, height, depth, rotationDegrees, color
        )
        assertEquals(data.size, cursor)
        return Mesh(data)
    }

    private class Mesh(private val data: FloatArray) {
        val vertices: List<Vertex> = data.toList().chunked(MapPartGeometry.FLOATS_PER_VERTEX).map {
            Vertex(it[0], it[1], it[2])
        }
        val vertexCount: Int = vertices.size
        val minX: Float = vertices.minOf { it.x }
        val maxX: Float = vertices.maxOf { it.x }
        val minY: Float = vertices.minOf { it.y }
        val maxY: Float = vertices.maxOf { it.y }
        val minZ: Float = vertices.minOf { it.z }
        val maxZ: Float = vertices.maxOf { it.z }

        fun maxYWhere(predicate: (Vertex) -> Boolean): Float =
            vertices.filter(predicate).maxOf { it.y }

        fun slopeNormalY(): Float = slopeNormal()[1]
        fun slopeNormalZ(): Float = slopeNormal()[2]

        private fun slopeNormal(): FloatArray {
            for (index in vertices.indices step 3) {
                val a = vertices[index]
                val b = vertices[index + 1]
                val c = vertices[index + 2]
                val lowest = minOf(a.y, b.y, c.y)
                val highest = maxOf(a.y, b.y, c.y)
                val spansWidth = minOf(a.x, b.x, c.x) < -1.9f && maxOf(a.x, b.x, c.x) > 1.9f
                val spansDepth = minOf(a.z, b.z, c.z) < -2.9f && maxOf(a.z, b.z, c.z) > 2.9f
                if (lowest < 0.01f && highest > 1.99f && spansWidth && spansDepth) {
                    val ux = b.x - a.x
                    val uy = b.y - a.y
                    val uz = b.z - a.z
                    val vx = c.x - a.x
                    val vy = c.y - a.y
                    val vz = c.z - a.z
                    return floatArrayOf(uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx)
                }
            }
            error("Wedge mesh is missing a sloped face")
        }
    }

    private data class Vertex(val x: Float, val y: Float, val z: Float)
}
