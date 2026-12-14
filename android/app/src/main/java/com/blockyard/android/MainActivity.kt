package com.blockyard.android

import android.app.Activity
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.view.Gravity
import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import android.widget.Button
import android.widget.EditText
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import java.nio.charset.StandardCharsets

class MainActivity : Activity() {
    private external fun nativeCreate(transport: AndroidWebSocketTransport, playerName: String): Long
    private external fun nativeConnect(handle: Long, endpoint: String): Boolean
    private external fun nativeTick(handle: Long, deltaSeconds: Double, directionX: Double, directionZ: Double, jumpPressed: Boolean)
    private external fun nativeStatus(handle: Long): ByteArray
    private external fun nativeScene(handle: Long): FloatArray
    private external fun nativeDisconnect(handle: Long)
    private external fun nativeDestroy(handle: Long)

    private val handler = Handler(Looper.getMainLooper())
    private lateinit var transport: AndroidWebSocketTransport
    private lateinit var endpointInput: EditText
    private lateinit var nameInput: EditText
    private lateinit var statusText: TextView
    private lateinit var connectButton: Button
    private lateinit var joystick: JoystickView
    private lateinit var rendererView: BlockyardRendererView
    private var nativeHandle = 0L
    private var lastTickNanos = 0L
    private var lastStatusNanos = 0L
    private var lastSceneNanos = 0L
    private var jumpPending = false
    private var cameraTouchPointerId = MotionEvent.INVALID_POINTER_ID
    private var lastCameraTouchX = 0f
    private var lastCameraTouchY = 0f

    private val updateLoop = object : Runnable {
        override fun run() {
            if (nativeHandle != 0L) {
                val now = System.nanoTime()
                val delta = if (lastTickNanos == 0L) 1.0 / 60.0 else (now - lastTickNanos).toDouble() / 1_000_000_000.0
                lastTickNanos = now
                val movement = joystick.inputVector()
                nativeTick(nativeHandle, delta.coerceIn(0.0, 0.1), movement.directionX, movement.directionZ, jumpPending)
                jumpPending = false
                if (now - lastSceneNanos >= SCENE_INTERVAL_NANOS) {
                    rendererView.updateScene(nativeScene(nativeHandle))
                    lastSceneNanos = now
                }
                if (now - lastStatusNanos >= STATUS_INTERVAL_NANOS) {
                    statusText.text = String(nativeStatus(nativeHandle), StandardCharsets.UTF_8)
                    lastStatusNanos = now
                    val state = transport.connectionState()
                    connectButton.text = if (
                        state == AndroidWebSocketTransport.STATE_CONNECTED ||
                        state == AndroidWebSocketTransport.STATE_CONNECTING ||
                        state == AndroidWebSocketTransport.STATE_RECONNECTING
                    ) "Disconnect" else "Connect"
                }
            }
            handler.postDelayed(this, FRAME_INTERVAL_MS)
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        transport = AndroidWebSocketTransport()
        nativeHandle = nativeCreate(transport, "Android")
        rendererView = BlockyardRendererView(this).apply {
            contentDescription = "Blockyard 3D map. Drag to orbit the camera."
            minimumHeight = dp(180)
            setOnTouchListener { _, event -> handleCameraTouch(event) }
        }
        val title = TextView(this).apply { text = "BLOCKYARD"; textSize = 28f; gravity = Gravity.CENTER }
        val subtitle = TextView(this).apply { text = "Android multiplayer networking"; textSize = 16f; gravity = Gravity.CENTER }
        endpointInput = EditText(this).apply {
            hint = "wss://your-host/ws?world=starter-yard"
            setSingleLine(true)
            setText("wss://blockyard-iomh.onrender.com/ws?world=starter-yard")
        }
        nameInput = EditText(this).apply {
            hint = "Display name (1–16 letters, numbers, spaces, _ or -)"
            setSingleLine(true)
            setText("Android")
        }
        statusText = TextView(this).apply {
            textSize = 14f
            gravity = Gravity.CENTER
            text = if (nativeHandle == 0L) "Native runtime could not be initialized."
                else "Native runtime ready. Connect to a room to begin."
        }
        connectButton = Button(this).apply {
            text = "Connect"
            setOnClickListener {
                val state = transport.connectionState()
                if (state == AndroidWebSocketTransport.STATE_CONNECTED ||
                    state == AndroidWebSocketTransport.STATE_CONNECTING ||
                    state == AndroidWebSocketTransport.STATE_RECONNECTING) {
                    nativeDisconnect(nativeHandle)
                    text = "Connect"
                } else {
                    val name = nameInput.text.toString().trim()
                    if (!NAME_PATTERN.matches(name)) {
                        statusText.text = "Display name must be 1–16 ASCII letters, numbers, spaces, _ or -."
                        return@setOnClickListener
                    }
                    if (nativeHandle != 0L) nativeDestroy(nativeHandle)
                    nativeHandle = nativeCreate(transport, name)
                    val started = nativeHandle != 0L && nativeConnect(nativeHandle, endpointInput.text.toString().trim())
                    if (!started) statusText.text = "Invalid secure endpoint or connection could not start."
                }
            }
        }
        val fields = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            gravity = Gravity.CENTER
            addView(title, matchWidth())
            addView(subtitle, matchWidth())
            addView(endpointInput, matchWidth())
            addView(nameInput, matchWidth())
            addView(connectButton, matchWidth())
            addView(statusText, matchWidth())
        }
        val scroll = ScrollView(this).apply { isFillViewport = true; addView(fields) }
        joystick = JoystickView(this).apply {
            contentDescription = "Movement joystick. Drag in a direction to move."
            layoutParams = LinearLayout.LayoutParams(dp(164), dp(164))
        }
        val jumpButton = Button(this).apply {
            text = "JUMP"; textSize = 18f; contentDescription = "Jump"
            layoutParams = LinearLayout.LayoutParams(dp(112), dp(112))
            setOnClickListener { jumpPending = true }
            setOnTouchListener { _, event ->
                if (event.actionMasked == MotionEvent.ACTION_DOWN) {
                    jumpPending = true
                    performHapticFeedback(android.view.HapticFeedbackConstants.KEYBOARD_TAP)
                    true
                } else event.actionMasked == MotionEvent.ACTION_UP || event.actionMasked == MotionEvent.ACTION_CANCEL
            }
        }
        val controls = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
            weightSum = 1f
            addView(joystick)
            addView(View(this@MainActivity), LinearLayout.LayoutParams(0, 1, 1f))
            addView(jumpButton)
            setPadding(dp(8), dp(8), dp(8), dp(8))
        }
        val root = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            fitsSystemWindows = true
            setPadding(dp(12), dp(8), dp(12), dp(8))
            addView(rendererView, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1.25f))
            addView(scroll, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f))
            addView(controls, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT))
        }
        setContentView(root)
        lastTickNanos = System.nanoTime()
    }

    override fun onResume() {
        super.onResume()
        if (::rendererView.isInitialized) rendererView.onResume()
        handler.removeCallbacks(updateLoop)
        handler.post(updateLoop)
    }

    override fun onPause() {
        handler.removeCallbacks(updateLoop)
        if (::rendererView.isInitialized) rendererView.onPause()
        super.onPause()
    }

    override fun onDestroy() {
        handler.removeCallbacks(updateLoop)
        if (nativeHandle != 0L) {
            nativeDestroy(nativeHandle)
            nativeHandle = 0L
        }
        super.onDestroy()
    }

    private fun handleCameraTouch(event: MotionEvent): Boolean {
        when (event.actionMasked) {
            MotionEvent.ACTION_DOWN -> {
                cameraTouchPointerId = event.getPointerId(0)
                lastCameraTouchX = event.x
                lastCameraTouchY = event.y
                return true
            }
            MotionEvent.ACTION_MOVE -> {
                val index = event.findPointerIndex(cameraTouchPointerId)
                if (index >= 0) {
                    val x = event.getX(index)
                    val y = event.getY(index)
                    val density = resources.displayMetrics.density.coerceAtLeast(1f)
                    rendererView.addCameraLookDelta(
                        (x - lastCameraTouchX) / density,
                        (y - lastCameraTouchY) / density
                    )
                    lastCameraTouchX = x
                    lastCameraTouchY = y
                }
                return true
            }
            MotionEvent.ACTION_POINTER_UP -> {
                if (event.getPointerId(event.actionIndex) == cameraTouchPointerId) {
                    val replacement = if (event.actionIndex == 0) 1 else 0
                    if (replacement < event.pointerCount) {
                        cameraTouchPointerId = event.getPointerId(replacement)
                        lastCameraTouchX = event.getX(replacement)
                        lastCameraTouchY = event.getY(replacement)
                    } else cameraTouchPointerId = MotionEvent.INVALID_POINTER_ID
                }
                return true
            }
            MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> {
                cameraTouchPointerId = MotionEvent.INVALID_POINTER_ID
                return true
            }
        }
        return true
    }

    private fun matchWidth(): LinearLayout.LayoutParams =
        LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT)

    private fun dp(value: Int): Int = (value * resources.displayMetrics.density).toInt()

    companion object {
        private val NAME_PATTERN = Regex("[A-Za-z0-9 _-]{1,16}")
        private const val FRAME_INTERVAL_MS = 16L
        private const val STATUS_INTERVAL_NANOS = 250_000_000L
        private const val SCENE_INTERVAL_NANOS = 50_000_000L
        init { System.loadLibrary("blockyard-android-core") }
    }
}
