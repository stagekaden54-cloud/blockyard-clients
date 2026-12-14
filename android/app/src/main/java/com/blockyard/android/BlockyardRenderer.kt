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
 * OpenGL ES 2.0 renderer for the shared Blockyard map and local player.
 *
 * Snapshot layout:
 * [baseplate, ground RGB, map part count]
 * [map parts: position XYZ, dimensions WHD, Y rotation, RGB, shape]
 * [player: position XYZ, yaw, remote count]
 * [remote records: player ID, position XYZ, yaw, moving, RGB]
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

    fun addCameraLookDelta(deltaX: Float, deltaY: Float) {
        queueEvent { sceneRenderer.addCameraLookDelta(deltaX, deltaY) }
    }
}

private class BlockyardSceneRenderer : GLSurfaceView.Renderer {
    @Volatile private var pendingScene = FloatArray(0)
    private var uploadedMap: FloatArray? = null
    private var mapVertexBuffer: FloatBuffer? = null
    private var mapVertexCount = 0
    private val avatarVertices = FloatArray(AVATAR_FLOATS)
    private val avatarBuffer: FloatBuffer = ByteBuffer.allocateDirect(AVATAR_FLOATS * Float.SIZE_BYTES)
        .order(ByteOrder.nativeOrder()).asFloatBuffer()
    private var avatarVertexCount = 0
    private val remoteAvatarVertices = FloatArray(MAX_REMOTE_PLAYERS * AVATAR_FLOATS)
    private val remoteAvatarBuffer: FloatBuffer = ByteBuffer
        .allocateDirect(remoteAvatarVertices.size * Float.SIZE_BYTES)
        .order(ByteOrder.nativeOrder()).asFloatBuffer()
    private var remoteAvatarVertexCount = 0
    private val remoteAvatars = LinkedHashMap<Int, RemoteAvatarState>()

    private var program = 0
    private var positionLocation = -1
    private var colorLocation = -1
    private var matrixLocation = -1
    private val viewProjection = FloatArray(16)
    private val projection = FloatArray(16)

    private var playerX = 0f
    private var playerY = 0f
    private var playerZ = 0f
    private var playerYaw = 0f
    private var targetPlayerX = 0f
    private var targetPlayerY = 0f
    private var targetPlayerZ = 0f
    private var targetPlayerYaw = 0f
    private var hasPlayerSnapshot = false
    private var cameraX = 0f
    private var cameraY = 0f
    private var cameraZ = 0f
    private var cameraInitialized = false
    private val cameraLook = CameraLookController()
    private var mapParts = emptyList<MapCollisionPart>()

    fun addCameraLookDelta(deltaX: Float, deltaY: Float) {
        cameraLook.addDrag(deltaX, deltaY)
    }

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
    }

    override fun onSurfaceChanged(gl: GL10?, width: Int, height: Int) {
        val safeWidth = width.coerceAtLeast(1)
        val safeHeight = height.coerceAtLeast(1)
        GLES20.glViewport(0, 0, safeWidth, safeHeight)
        Matrix.perspectiveM(projection, 0, 55f, safeWidth.toFloat() / safeHeight, 0.1f, 600f)
    }

    override fun onDrawFrame(gl: GL10?) {
        GLES20.glClear(GLES20.GL_COLOR_BUFFER_BIT or GLES20.GL_DEPTH_BUFFER_BIT)
        val scene = pendingScene
        if (scene.size < HEADER_FLOATS) return

        val declaredCount = scene[4].toInt().coerceIn(0, MAX_RENDERED_PARTS)
        val safeCount = minOf(declaredCount, (scene.size - HEADER_FLOATS) / PART_FLOATS)
        val playerOffset = HEADER_FLOATS + safeCount * PART_FLOATS
        if (scene.size < playerOffset + PLAYER_TRAILER_FLOATS) return

        val mapKey = scene.copyOfRange(0, playerOffset)
        val oldMap = uploadedMap
        if (oldMap == null || !oldMap.contentEquals(mapKey)) {
            rebuildMapGeometry(mapKey, safeCount)
            uploadedMap = mapKey
            mapParts = readCollisionParts(mapKey, safeCount)
        }

        readPlayer(scene, playerOffset)
        updateAvatarGeometry()
        val declaredRemoteCount = scene[playerOffset + 4].toInt().coerceIn(0, MAX_REMOTE_PLAYERS)
        val remoteOffset = playerOffset + PLAYER_TRAILER_FLOATS
        updateRemoteAvatars(scene, remoteOffset, declaredRemoteCount)
        updateCamera()

        GLES20.glUseProgram(program)
        GLES20.glUniformMatrix4fv(matrixLocation, 1, false, viewProjection, 0)

        val mapBuffer = mapVertexBuffer
        if (mapBuffer != null && mapVertexCount > 0) {
            mapBuffer.position(0)
            GLES20.glEnableVertexAttribArray(positionLocation)
            GLES20.glVertexAttribPointer(positionLocation, 3, GLES20.GL_FLOAT, false, STRIDE_BYTES, mapBuffer)
            mapBuffer.position(3)
            GLES20.glEnableVertexAttribArray(colorLocation)
            GLES20.glVertexAttribPointer(colorLocation, 4, GLES20.GL_FLOAT, false, STRIDE_BYTES, mapBuffer)
            GLES20.glDrawArrays(GLES20.GL_TRIANGLES, 0, mapVertexCount)
        }

        if (avatarVertexCount > 0) {
            avatarBuffer.position(0)
            GLES20.glVertexAttribPointer(positionLocation, 3, GLES20.GL_FLOAT, false, STRIDE_BYTES, avatarBuffer)
            avatarBuffer.position(3)
            GLES20.glVertexAttribPointer(colorLocation, 4, GLES20.GL_FLOAT, false, STRIDE_BYTES, avatarBuffer)
            GLES20.glDrawArrays(GLES20.GL_TRIANGLES, 0, avatarVertexCount)
        }

        if (remoteAvatarVertexCount > 0) {
            remoteAvatarBuffer.position(0)
            GLES20.glVertexAttribPointer(positionLocation, 3, GLES20.GL_FLOAT, false, STRIDE_BYTES, remoteAvatarBuffer)
            remoteAvatarBuffer.position(3)
            GLES20.glVertexAttribPointer(colorLocation, 4, GLES20.GL_FLOAT, false, STRIDE_BYTES, remoteAvatarBuffer)
            GLES20.glDrawArrays(GLES20.GL_TRIANGLES, 0, remoteAvatarVertexCount)
        }
        GLES20.glDisableVertexAttribArray(positionLocation)
        GLES20.glDisableVertexAttribArray(colorLocation)
    }

    private fun readPlayer(scene: FloatArray, offset: Int) {
        targetPlayerX = scene[offset]
        targetPlayerY = scene[offset + 1]
        targetPlayerZ = scene[offset + 2]
        targetPlayerYaw = scene[offset + 3]
        if (!hasPlayerSnapshot) {
            playerX = targetPlayerX
            playerY = targetPlayerY
            playerZ = targetPlayerZ
            playerYaw = targetPlayerYaw
            hasPlayerSnapshot = true
        }
        // Interpolation runs on the GL thread at display refresh rate while
        // native snapshots arrive less frequently.
        val blend = 0.22f
        playerX += (targetPlayerX - playerX) * blend
        playerY += (targetPlayerY - playerY) * blend
        playerZ += (targetPlayerZ - playerZ) * blend
        playerYaw += shortestAngle(targetPlayerYaw - playerYaw) * blend
    }

    private fun updateRemoteAvatars(scene: FloatArray, offset: Int, declaredCount: Int) {
        val snapshots = RemotePlayerSnapshotReader.read(scene, offset, declaredCount)
        val activeIds = HashSet<Int>(snapshots.size)
        for (snapshot in snapshots) {
            activeIds.add(snapshot.id)
            val state = remoteAvatars.getOrPut(snapshot.id) { RemoteAvatarState(snapshot) }
            state.setTarget(snapshot)
        }
        remoteAvatars.keys.retainAll(activeIds)

        var cursor = 0
        for (state in remoteAvatars.values.take(MAX_REMOTE_PLAYERS)) {
            state.interpolate()
            cursor = appendCube(
                remoteAvatarVertices, cursor,
                state.x, state.y + 1.35f, state.z,
                1.25f, 1.55f, 0.62f, Math.toDegrees(state.yaw.toDouble()).toFloat(),
                state.bodyColor
            )
            cursor = appendCube(
                remoteAvatarVertices, cursor,
                state.x, state.y + 2.35f, state.z,
                0.82f, 0.82f, 0.82f, Math.toDegrees(state.yaw.toDouble()).toFloat(), YELLOW
            )
            cursor = appendCube(
                remoteAvatarVertices, cursor,
                state.x - 0.88f, state.y + 1.35f, state.z,
                0.42f, 1.45f, 0.48f, Math.toDegrees(state.yaw.toDouble()).toFloat(), YELLOW
            )
            cursor = appendCube(
                remoteAvatarVertices, cursor,
                state.x + 0.88f, state.y + 1.35f, state.z,
                0.42f, 1.45f, 0.48f, Math.toDegrees(state.yaw.toDouble()).toFloat(), YELLOW
            )
            cursor = appendCube(
                remoteAvatarVertices, cursor,
                state.x - 0.34f, state.y + 0.38f, state.z,
                0.52f, 0.78f, 0.55f, Math.toDegrees(state.yaw.toDouble()).toFloat(), GREEN
            )
            cursor = appendCube(
                remoteAvatarVertices, cursor,
                state.x + 0.34f, state.y + 0.38f, state.z,
                0.52f, 0.78f, 0.55f, Math.toDegrees(state.yaw.toDouble()).toFloat(), GREEN
            )
        }
        remoteAvatarBuffer.clear()
        remoteAvatarBuffer.put(remoteAvatarVertices, 0, cursor)
        remoteAvatarBuffer.flip()
        remoteAvatarVertexCount = cursor / FLOATS_PER_VERTEX
    }

    private fun updateCamera() {
        val focusX = playerX
        val focusY = playerY + AVATAR_HEIGHT * 0.72f
        val focusZ = playerZ
        val cameraYaw = playerYaw + cameraLook.yawOffset
        val pitch = cameraLook.pitchRadians
        val distance = cameraDistance(focusX, focusY, focusZ, cameraYaw, pitch)
        val horizontalDistance = distance * cos(pitch.toDouble()).toFloat()
        val desiredX = focusX - sin(cameraYaw.toDouble()).toFloat() * horizontalDistance
        val desiredY = focusY + sin(pitch.toDouble()).toFloat() * distance
        val desiredZ = focusZ - cos(cameraYaw.toDouble()).toFloat() * horizontalDistance

        if (!cameraInitialized) {
            cameraX = desiredX
            cameraY = desiredY
            cameraZ = desiredZ
            cameraInitialized = true
        } else {
            cameraX += (desiredX - cameraX) * CAMERA_SMOOTHING
            cameraY += (desiredY - cameraY) * CAMERA_SMOOTHING
            cameraZ += (desiredZ - cameraZ) * CAMERA_SMOOTHING
        }

        val view = FloatArray(16)
        Matrix.setLookAtM(view, 0, cameraX, cameraY, cameraZ, focusX, focusY, focusZ, 0f, 1f, 0f)
        Matrix.multiplyMM(viewProjection, 0, projection, 0, view, 0)
    }

    /**
     * Samples the camera boom against map-part AABBs. Rotated parts use a
     * conservative world-space bound, keeping the camera outside solid blocks.
     */
    private fun cameraDistance(fx: Float, fy: Float, fz: Float, yaw: Float, pitch: Float): Float {
        val desiredDistance = CAMERA_DISTANCE
        val horizontalDistance = desiredDistance * cos(pitch.toDouble()).toFloat()
        val backX = -sin(yaw.toDouble()).toFloat()
        val backZ = -cos(yaw.toDouble()).toFloat()
        val endX = fx + backX * horizontalDistance
        val endY = fy + sin(pitch.toDouble()).toFloat() * desiredDistance
        val endZ = fz + backZ * horizontalDistance
        var allowed = desiredDistance
        for (step in 1..CAMERA_SAMPLES) {
            val t = step.toFloat() / CAMERA_SAMPLES
            val px = fx + (endX - fx) * t
            val py = fy + (endY - fy) * t
            val pz = fz + (endZ - fz) * t
            if (mapParts.any { it.contains(px, py, pz, CAMERA_CLEARANCE) }) {
                allowed = (desiredDistance * t - CAMERA_CLEARANCE).coerceAtLeast(MIN_CAMERA_DISTANCE)
                break
            }
        }
        return allowed
    }

    private fun updateAvatarGeometry() {
        var cursor = 0
        val yawDegrees = Math.toDegrees(playerYaw.toDouble()).toFloat()
        // Classic six-part block avatar proportions. The shared player position
        // is the feet/root location, so every body segment is built relative to it.
        cursor = appendCube(avatarVertices, cursor, playerX, playerY + 1.35f, playerZ,
            1.25f, 1.55f, 0.62f, yawDegrees, BLUE)
        cursor = appendCube(avatarVertices, cursor, playerX, playerY + 2.35f, playerZ,
            0.82f, 0.82f, 0.82f, yawDegrees, YELLOW)
        cursor = appendCube(avatarVertices, cursor, playerX - 0.88f, playerY + 1.35f, playerZ,
            0.42f, 1.45f, 0.48f, yawDegrees, YELLOW)
        cursor = appendCube(avatarVertices, cursor, playerX + 0.88f, playerY + 1.35f, playerZ,
            0.42f, 1.45f, 0.48f, yawDegrees, YELLOW)
        cursor = appendCube(avatarVertices, cursor, playerX - 0.34f, playerY + 0.38f, playerZ,
            0.52f, 0.78f, 0.55f, yawDegrees, GREEN)
        cursor = appendCube(avatarVertices, cursor, playerX + 0.34f, playerY + 0.38f, playerZ,
            0.52f, 0.78f, 0.55f, yawDegrees, GREEN)
        avatarBuffer.clear()
        avatarBuffer.put(avatarVertices, 0, cursor)
        avatarBuffer.flip()
        avatarVertexCount = cursor / FLOATS_PER_VERTEX
    }

    private fun rebuildMapGeometry(scene: FloatArray, count: Int) {
        val baseplate = scene[0] > 0.5f
        val ground = floatArrayOf(scene[1], scene[2], scene[3], 1f)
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
        val buffer = mapVertexBuffer?.takeIf { it.capacity() >= data.size }
            ?: ByteBuffer.allocateDirect(data.size * Float.SIZE_BYTES)
                .order(ByteOrder.nativeOrder()).asFloatBuffer()
        buffer.clear()
        buffer.put(data)
        buffer.flip()
        mapVertexBuffer = buffer
        mapVertexCount = cursor / FLOATS_PER_VERTEX
    }

    private fun readCollisionParts(scene: FloatArray, count: Int): List<MapCollisionPart> {
        val result = ArrayList<MapCollisionPart>(count)
        for (index in 0 until count) {
            val offset = HEADER_FLOATS + index * PART_FLOATS
            val width = scene[offset + 3].coerceAtLeast(0.1f)
            val depth = scene[offset + 5].coerceAtLeast(0.1f)
            val radians = Math.toRadians(scene[offset + 6].toDouble())
            val cosine = cos(radians).toFloat()
            val sine = sin(radians).toFloat()
            val halfX = (kotlin.math.abs(cosine) * width + kotlin.math.abs(sine) * depth) * 0.5f
            val halfZ = (kotlin.math.abs(sine) * width + kotlin.math.abs(cosine) * depth) * 0.5f
            result.add(MapCollisionPart(
                scene[offset], scene[offset + 1], scene[offset + 2],
                halfX, scene[offset + 4] * 0.5f, halfZ
            ))
        }
        return result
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

    private fun shortestAngle(value: Float): Float {
        var result = value
        while (result > Math.PI) result -= (Math.PI * 2.0).toFloat()
        while (result < -Math.PI) result += (Math.PI * 2.0).toFloat()
        return result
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

    private class RemoteAvatarState(initial: RemotePlayerSnapshot) {
        var x = initial.x
        var y = initial.y
        var z = initial.z
        var yaw = initial.yaw
        private var targetX = initial.x
        private var targetY = initial.y
        private var targetZ = initial.z
        private var targetYaw = initial.yaw
        val bodyColor = floatArrayOf(initial.red, initial.green, initial.blue, 1f)

        fun setTarget(snapshot: RemotePlayerSnapshot) {
            targetX = snapshot.x
            targetY = snapshot.y
            targetZ = snapshot.z
            targetYaw = snapshot.yaw
            bodyColor[0] = snapshot.red
            bodyColor[1] = snapshot.green
            bodyColor[2] = snapshot.blue
        }

        fun interpolate() {
            val blend = 0.22f
            x += (targetX - x) * blend
            y += (targetY - y) * blend
            z += (targetZ - z) * blend
            yaw += shortestAngle(targetYaw - yaw) * blend
        }

        private fun shortestAngle(value: Float): Float {
            var result = value
            while (result > Math.PI) result -= (Math.PI * 2.0).toFloat()
            while (result < -Math.PI) result += (Math.PI * 2.0).toFloat()
            return result
        }
    }

    private data class MapCollisionPart(
        val x: Float, val y: Float, val z: Float,
        val halfX: Float, val halfY: Float, val halfZ: Float
    ) {
        fun contains(px: Float, py: Float, pz: Float, padding: Float): Boolean =
            px >= x - halfX - padding && px <= x + halfX + padding &&
            py >= y - halfY - padding && py <= y + halfY + padding &&
            pz >= z - halfZ - padding && pz <= z + halfZ + padding
    }

    companion object {
        private const val HEADER_FLOATS = 5
        private const val PART_FLOATS = 11
        private const val PLAYER_TRAILER_FLOATS = 5
        private const val MAX_RENDERED_PARTS = 2048
        private const val MAX_REMOTE_PLAYERS = 64
        private const val FLOATS_PER_VERTEX = 7
        private const val CUBE_FLOATS = 36 * FLOATS_PER_VERTEX
        private const val AVATAR_PARTS = 6
        private const val AVATAR_FLOATS = AVATAR_PARTS * CUBE_FLOATS
        private const val STRIDE_BYTES = FLOATS_PER_VERTEX * Float.SIZE_BYTES
        private const val CAMERA_DISTANCE = 9f
        private const val CAMERA_HEIGHT = 4f
        private const val CAMERA_SMOOTHING = 0.16f
        private const val CAMERA_SAMPLES = 24
        private const val CAMERA_CLEARANCE = 0.35f
        private const val MIN_CAMERA_DISTANCE = 1.8f
        private const val AVATAR_HEIGHT = 2.75f
        private val BLUE = floatArrayOf(0.15f, 0.35f, 0.85f, 1f)
        private val YELLOW = floatArrayOf(1f, 0.78f, 0.12f, 1f)
        private val GREEN = floatArrayOf(0.18f, 0.62f, 0.24f, 1f)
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
