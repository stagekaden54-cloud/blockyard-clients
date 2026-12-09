package com.blockyard.android

import android.content.Context
import android.opengl.GLES20
import android.opengl.GLSurfaceView
import android.opengl.Matrix
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.nio.FloatBuffer
import javax.microedition.khronos.egl.EGLConfig
import javax.microedition.khronos.opengles.GL10
import kotlin.math.cos
import kotlin.math.sin

/**
 * OpenGL ES 2.0 renderer consuming the shared native map snapshot.
 * Snapshot header: baseplate, ground RGB, part count. Each part has 11 floats:
 * position XYZ, dimensions WHD, Y rotation, RGB, shape code.
 */
class BlockyardRendererView(context: Context) : GLSurfaceView(context) {
    private val sceneRenderer = BlockyardSceneRenderer()

    init {
        setEGLContextClientVersion(2)
        preserveEGLContextOnPause = true
        setRenderer(sceneRenderer)
        renderMode = RENDERMODE_CONTINUOUSLY
    }

    fun updateScene(snapshot: FloatArray) {
        sceneRenderer.updateScene(snapshot)
    }
}

private class BlockyardSceneRenderer : GLSurfaceView.Renderer {
    @Volatile private var pendingScene = FloatArray(0)
    private var uploadedScene: FloatArray? = null
    private var vertexBuffer: FloatBuffer? = null
    private var vertexCount = 0
    private var program = 0
    private var positionLocation = -1
    private var colorLocation = -1
    private var matrixLocation = -1
    private val viewProjection = FloatArray(16)

    fun updateScene(snapshot: FloatArray) {
        pendingScene = snapshot.copyOf()
    }

    override fun onSurfaceCreated(gl: GL10?, config: EGLConfig?) {
        val vertexShader = compileShader(
            GLES20.GL_VERTEX_SHADER,
            "attribute vec3 aPosition; attribute vec4 aColor; uniform mat4 uMvp; varying vec4 vColor; void main(){ gl_Position=uMvp*vec4(aPosition,1.0); vColor=aColor; }"
        )
        val fragmentShader = compileShader(
            GLES20.GL_FRAGMENT_SHADER,
            "precision mediump float; varying vec4 vColor; void main(){ gl_FragColor=vColor; }"
        )
        program = GLES20.glCreateProgram().also {
            GLES20.glAttachShader(it, vertexShader)
            GLES20.glAttachShader(it, fragmentShader)
            GLES20.glLinkProgram(it)
        }
        GLES20.glDeleteShader(vertexShader)
        GLES20.glDeleteShader(fragmentShader)
        val linkStatus = IntArray(1)
        GLES20.glGetProgramiv(program, GLES20.GL_LINK_STATUS, linkStatus, 0)
        if (linkStatus[0] == 0) {
            val log = GLES20.glGetProgramInfoLog(program)
            GLES20.glDeleteProgram(program)
            program = 0
            throw IllegalStateException("Blockyard shader link failed: $log")
        }
        positionLocation = GLES20.glGetAttribLocation(program, "aPosition")
        colorLocation = GLES20.glGetAttribLocation(program, "aColor")
        matrixLocation = GLES20.glGetUniformLocation(program, "uMvp")
        GLES20.glClearColor(0.62f, 0.80f, 0.92f, 1.0f)
        GLES20.glEnable(GLES20.GL_DEPTH_TEST)
        GLES20.glDepthFunc(GLES20.GL_LEQUAL)
        GLES20.glEnable(GLES20.GL_CULL_FACE)
        GLES20.glCullFace(GLES20.GL_BACK)
        rebuildGeometry(pendingScene)
        uploadedScene = pendingScene
    }

    override fun onSurfaceChanged(gl: GL10?, width: Int, height: Int) {
        val safeWidth = width.coerceAtLeast(1)
        val safeHeight = height.coerceAtLeast(1)
        GLES20.glViewport(0, 0, safeWidth, safeHeight)
        val projection = FloatArray(16)
        Matrix.perspectiveM(projection, 0, 55f, safeWidth.toFloat() / safeHeight, 0.1f, 600f)
        updateCamera(projection)
    }

    override fun onDrawFrame(gl: GL10?) {
        GLES20.glClear(GLES20.GL_COLOR_BUFFER_BIT or GLES20.GL_DEPTH_BUFFER_BIT)
        val latest = pendingScene
        val previous = uploadedScene
        if (previous == null || !previous.contentEquals(latest)) {
            rebuildGeometry(latest)
            uploadedScene = latest
        }
        val buffer = vertexBuffer ?: return
        if (vertexCount <= 0 || program == 0) return
        GLES20.glUseProgram(program)
        GLES20.glUniformMatrix4fv(matrixLocation, 1, false, viewProjection, 0)
        buffer.position(0)
        GLES20.glEnableVertexAttribArray(positionLocation)
        GLES20.glVertexAttribPointer(positionLocation, 3, GLES20.GL_FLOAT, false, STRIDE_BYTES, buffer)
        buffer.position(3)
        GLES20.glEnableVertexAttribArray(colorLocation)
        GLES20.glVertexAttribPointer(colorLocation, 4, GLES20.GL_FLOAT, false, STRIDE_BYTES, buffer)
        GLES20.glDrawArrays(GLES20.GL_TRIANGLES, 0, vertexCount)
        GLES20.glDisableVertexAttribArray(positionLocation)
        GLES20.glDisableVertexAttribArray(colorLocation)
    }

    private fun updateCamera(projection: FloatArray) {
        val view = FloatArray(16)
        Matrix.setLookAtM(view, 0, 22f, 18f, -26f, 0f, 1.5f, 8f, 0f, 1f, 0f)
        Matrix.multiplyMM(viewProjection, 0, projection, 0, view, 0)
    }

    private fun rebuildGeometry(scene: FloatArray) {
        if (scene.size < HEADER_FLOATS) {
            vertexBuffer = null
            vertexCount = 0
            return
        }
        val baseplate = scene[0] > 0.5f
        val ground = floatArrayOf(scene[1], scene[2], scene[3], 1f)
        val declaredCount = scene[4].toInt().coerceIn(0, MAX_RENDERED_PARTS)
        val count = minOf(declaredCount, (scene.size - HEADER_FLOATS) / PART_FLOATS)
        val cubeCount = count + if (baseplate) 1 else 0
        val data = FloatArray(cubeCount * CUBE_FLOATS)
        var cursor = 0
        if (baseplate) {
            cursor = appendCube(data, cursor, 0f, -0.55f, 8f, 128f, 1f, 128f, 0f, ground)
        }
        for (index in 0 until count) {
            val offset = HEADER_FLOATS + index * PART_FLOATS
            val color = floatArrayOf(
                scene[offset + 7].coerceIn(0f, 1f),
                scene[offset + 8].coerceIn(0f, 1f),
                scene[offset + 9].coerceIn(0f, 1f),
                1f
            )
            cursor = appendCube(
                data, cursor,
                scene[offset], scene[offset + 1], scene[offset + 2],
                scene[offset + 3], scene[offset + 4], scene[offset + 5],
                scene[offset + 6], color
            )
        }

        // Reuse the direct native-order buffer when the next map snapshot fits.
        // This avoids boxing hundreds of thousands of Floats and allocating a
        // fresh multi-megabyte direct buffer on every map refresh.
        val buffer = vertexBuffer?.takeIf { it.capacity() >= data.size }
            ?: ByteBuffer.allocateDirect(data.size * Float.SIZE_BYTES)
                .order(ByteOrder.nativeOrder()).asFloatBuffer()
        buffer.clear()
        buffer.put(data)
        buffer.flip()
        vertexBuffer = buffer
        vertexCount = cursor / FLOATS_PER_VERTEX
    }

    private fun appendCube(
        out: FloatArray,
        start: Int,
        x: Float, y: Float, z: Float,
        width: Float, height: Float, depth: Float,
        rotationDegrees: Float, color: FloatArray
    ): Int {
        val hx = width * 0.5f
        val hy = height * 0.5f
        val hz = depth * 0.5f
        val radians = Math.toRadians(rotationDegrees.toDouble())
        val c = cos(radians).toFloat()
        val s = sin(radians).toFloat()
        var cursor = start
        for (i in CUBE_VERTICES.indices step 3) {
            val lx = CUBE_VERTICES[i] * hx
            val ly = CUBE_VERTICES[i + 1] * hy
            val lz = CUBE_VERTICES[i + 2] * hz
            out[cursor++] = x + lx * c + lz * s
            out[cursor++] = y + ly
            out[cursor++] = z - lx * s + lz * c
            out[cursor++] = color[0]
            out[cursor++] = color[1]
            out[cursor++] = color[2]
            out[cursor++] = color[3]
        }
        return cursor
    }

    private fun compileShader(type: Int, source: String): Int {
        val shader = GLES20.glCreateShader(type)
        GLES20.glShaderSource(shader, source)
        GLES20.glCompileShader(shader)
        val status = IntArray(1)
        GLES20.glGetShaderiv(shader, GLES20.GL_COMPILE_STATUS, status, 0)
        if (status[0] == 0) {
            val log = GLES20.glGetShaderInfoLog(shader)
            GLES20.glDeleteShader(shader)
            throw IllegalStateException("Blockyard shader compilation failed: $log")
        }
        return shader
    }

    companion object {
        private const val HEADER_FLOATS = 5
        private const val PART_FLOATS = 11
        private const val MAX_RENDERED_PARTS = 2048
        private const val FLOATS_PER_VERTEX = 7
        private const val CUBE_FLOATS = 36 * FLOATS_PER_VERTEX
        private const val STRIDE_BYTES = FLOATS_PER_VERTEX * Float.SIZE_BYTES
        private val CUBE_VERTICES = floatArrayOf(
            -1f,-1f,1f, 1f,-1f,1f, 1f,1f,1f, -1f,-1f,1f, 1f,1f,1f, -1f,1f,1f,
            1f,-1f,-1f, -1f,-1f,-1f, -1f,1f,-1f, 1f,-1f,-1f, -1f,1f,-1f, 1f,1f,-1f,
            -1f,-1f,-1f, -1f,-1f,1f, -1f,1f,1f, -1f,-1f,-1f, -1f,1f,1f, -1f,1f,-1f,
            1f,-1f,1f, 1f,-1f,-1f, 1f,1f,-1f, 1f,-1f,1f, 1f,1f,-1f, 1f,1f,1f,
            -1f,1f,1f, 1f,1f,1f, 1f,1f,-1f, -1f,1f,1f, 1f,1f,-1f, -1f,1f,-1f,
            -1f,-1f,-1f, 1f,-1f,-1f, 1f,-1f,1f, -1f,-1f,-1f, 1f,-1f,1f, -1f,-1f,1f
        )
    }
}
