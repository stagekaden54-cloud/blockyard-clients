package com.blockyard.android

import android.app.Activity
import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.text.InputFilter
import android.view.Gravity
import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import android.view.inputmethod.EditorInfo
import android.view.inputmethod.InputMethodManager
import android.widget.Button
import android.widget.EditText
import android.widget.FrameLayout
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import java.nio.charset.StandardCharsets

class MainActivity : Activity() {
    private external fun nativeCreate(transport: AndroidWebSocketTransport, playerName: String): Long
    private external fun nativeConnect(handle: Long, endpoint: String): Boolean
    private external fun nativeTick(
        handle: Long,
        deltaSeconds: Double,
        directionX: Double,
        directionZ: Double,
        jumpPressed: Boolean,
        gameplayEnabled: Boolean,
    )
    private external fun nativeHud(handle: Long): ByteArray
    private external fun nativeChat(handle: Long): ByteArray
    private external fun nativeSendChat(handle: Long, text: String): Boolean
    private external fun nativeScene(handle: Long): FloatArray
    private external fun nativeDisconnect(handle: Long)
    private external fun nativeDestroy(handle: Long)

    private val handler = Handler(Looper.getMainLooper())
    private lateinit var transport: AndroidWebSocketTransport
    private lateinit var endpointInput: EditText
    private lateinit var nameInput: EditText
    private lateinit var connectError: TextView
    private lateinit var connectCard: LinearLayout
    private lateinit var joystick: JoystickView
    private lateinit var rendererView: BlockyardRendererView
    private lateinit var coinsView: TextView
    private lateinit var deathsView: TextView
    private lateinit var checkpointView: TextView
    private lateinit var finishView: TextView
    private lateinit var statusView: TextView
    private lateinit var menuButton: Button
    private lateinit var menuPanel: LinearLayout
    private lateinit var chatStrip: LinearLayout
    private lateinit var chatLog: TextView
    private lateinit var chatScroll: ScrollView
    private lateinit var chatField: EditText
    private var nativeHandle = 0L
    private var lastTickNanos = 0L
    private var lastStatusNanos = 0L
    private var lastSceneNanos = 0L
    private var jumpPending = false
    private var menuOpen = false
    private var lastChatPayload = ""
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
                nativeTick(
                    nativeHandle,
                    delta.coerceIn(0.0, 0.1),
                    movement.directionX,
                    movement.directionZ,
                    jumpPending,
                    PlayChrome.gameplayEnabled(chatField.hasFocus(), menuOpen, connectFormFocused()),
                )
                jumpPending = false
                if (now - lastSceneNanos >= SCENE_INTERVAL_NANOS) {
                    rendererView.updateScene(nativeScene(nativeHandle))
                    lastSceneNanos = now
                }
                if (now - lastStatusNanos >= STATUS_INTERVAL_NANOS) {
                    applyHud(PlayChrome.parseHud(String(nativeHud(nativeHandle), StandardCharsets.UTF_8)))
                    applyChat(String(nativeChat(nativeHandle), StandardCharsets.UTF_8))
                    lastStatusNanos = now
                }
            }
            syncChrome()
            handler.postDelayed(this, FRAME_INTERVAL_MS)
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        transport = AndroidWebSocketTransport()
        nativeHandle = nativeCreate(transport, "Android")
        rendererView = BlockyardRendererView(this).apply {
            contentDescription = "Blockyard 3D map. Drag to orbit the camera."
            setOnTouchListener { _, event -> handleCameraTouch(event) }
        }
        buildHud()
        buildMenu()
        buildConnectCard()
        buildChat()
        val controls = buildControls()
        val root = FrameLayout(this).apply {
            fitsSystemWindows = true
            setBackgroundColor(Color.parseColor("#101820"))
            addView(rendererView, FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT,
            ))
            addView(hudBar, FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT,
                Gravity.TOP,
            ).apply { setMargins(dp(10), dp(10), dp(10), 0) })
            addView(menuPanel, FrameLayout.LayoutParams(
                dp(180),
                ViewGroup.LayoutParams.WRAP_CONTENT,
                Gravity.TOP or Gravity.END,
            ).apply { setMargins(0, dp(58), dp(10), 0) })
            addView(connectCard, FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT,
                Gravity.CENTER_HORIZONTAL or Gravity.TOP,
            ).apply { setMargins(dp(20), dp(88), dp(20), 0) })
            addView(chatStrip, FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT,
                Gravity.BOTTOM,
            ).apply { setMargins(dp(10), 0, dp(10), dp(196)) })
            addView(controls, FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.WRAP_CONTENT,
                Gravity.BOTTOM,
            ))
        }
        setContentView(root)
        if (nativeHandle == 0L) showConnectError("Native runtime could not be initialized.")
        syncChrome()
        lastTickNanos = System.nanoTime()
    }

    private lateinit var hudBar: LinearLayout

    private fun buildHud() {
        coinsView = hudStat("Coins 0")
        deathsView = hudStat("Deaths 0")
        checkpointView = hudStat("CP —")
        finishView = hudStat("Finish —")
        statusView = TextView(this).apply {
            text = "Offline"
            textSize = 12f
            setPadding(dp(8), dp(4), dp(8), dp(4))
            contentDescription = "Connection status"
        }
        menuButton = Button(this).apply {
            text = "Menu"
            textSize = 14f
            contentDescription = "Open menu"
            setOnClickListener {
                menuOpen = !menuOpen
                syncChrome()
            }
        }
        val stats = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            layoutParams = LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f)
            addView(row(coinsView, deathsView))
            addView(row(checkpointView, finishView))
        }
        hudBar = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
            setPadding(dp(10), dp(8), dp(8), dp(8))
            background = panel(Color.parseColor("#CC122033"), 14)
            addView(stats)
            addView(statusView)
            addView(menuButton, LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT,
                ViewGroup.LayoutParams.WRAP_CONTENT,
            ).apply { marginStart = dp(6) })
        }
        styleStatus("Offline")
    }

    private fun buildMenu() {
        val disconnect = Button(this).apply {
            text = "Disconnect"
            contentDescription = "Disconnect from the room"
            setOnClickListener {
                if (nativeHandle != 0L) nativeDisconnect(nativeHandle)
                menuOpen = false
                chatField.setText("")
                chatField.clearFocus()
                hideKeyboard()
                syncChrome()
            }
        }
        menuPanel = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(8), dp(8), dp(8), dp(8))
            background = panel(Color.parseColor("#F7F4EE"), 12)
            visibility = View.GONE
            addView(disconnect, matchWidth())
        }
    }

    private fun buildConnectCard() {
        val title = TextView(this).apply {
            text = "BLOCKYARD"
            textSize = 28f
            gravity = Gravity.CENTER
            setTextColor(Color.parseColor("#1C2430"))
            setTypeface(typeface, Typeface.BOLD)
        }
        val subtitle = TextView(this).apply {
            text = "Join a world"
            textSize = 15f
            gravity = Gravity.CENTER
            setTextColor(Color.parseColor("#3E4C59"))
        }
        endpointInput = EditText(this).apply {
            hint = "wss://your-host/ws?world=starter-yard"
            setSingleLine(true)
            setText("wss://blockyard-iomh.onrender.com/ws?world=starter-yard")
            contentDescription = "World server address"
        }
        nameInput = EditText(this).apply {
            hint = "Display name (1–16 letters, numbers, spaces, _ or -)"
            setSingleLine(true)
            setText("Android")
            filters = arrayOf(InputFilter.LengthFilter(16))
            contentDescription = "Display name"
        }
        connectError = TextView(this).apply {
            textSize = 14f
            setTextColor(Color.parseColor("#9B2335"))
            visibility = View.GONE
        }
        val connectButton = Button(this).apply {
            text = "Connect"
            setOnClickListener { connect() }
        }
        connectCard = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(16), dp(16), dp(16), dp(16))
            background = panel(Color.parseColor("#F7F4EE"), 16)
            addView(title, matchWidth())
            addView(subtitle, matchWidth())
            addView(endpointInput, matchWidth())
            addView(nameInput, matchWidth())
            addView(connectButton, matchWidth())
            addView(connectError, matchWidth())
        }
    }

    private fun buildChat() {
        chatLog = TextView(this).apply {
            textSize = 13f
            setTextColor(Color.parseColor("#F4F1EA"))
        }
        chatScroll = ScrollView(this).apply {
            addView(chatLog)
            layoutParams = LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                dp(88),
            )
        }
        chatField = EditText(this).apply {
            hint = "Message"
            setSingleLine(true)
            filters = arrayOf(InputFilter.LengthFilter(200))
            imeOptions = EditorInfo.IME_ACTION_SEND
            contentDescription = "Chat message"
            layoutParams = LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f)
            setOnEditorActionListener { _, actionId, _ ->
                if (actionId == EditorInfo.IME_ACTION_SEND) {
                    sendChat()
                    true
                } else {
                    false
                }
            }
        }
        val send = Button(this).apply {
            text = "Send"
            contentDescription = "Send chat message"
            setOnClickListener { sendChat() }
        }
        val row = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
            addView(chatField)
            addView(send)
        }
        chatStrip = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(8), dp(6), dp(8), dp(6))
            background = panel(Color.parseColor("#CC122033"), 12)
            visibility = View.GONE
            addView(chatScroll)
            addView(row, matchWidth())
        }
    }

    private fun buildControls(): LinearLayout {
        joystick = JoystickView(this).apply {
            contentDescription = "Movement joystick. Drag in a direction to move."
            layoutParams = LinearLayout.LayoutParams(dp(164), dp(164))
        }
        val jumpButton = Button(this).apply {
            text = "JUMP"
            textSize = 18f
            contentDescription = "Jump"
            background = panel(Color.parseColor("#E8B84A"), 56)
            layoutParams = LinearLayout.LayoutParams(dp(112), dp(112))
            setOnTouchListener { _, event ->
                if (event.actionMasked == MotionEvent.ACTION_DOWN) {
                    jumpPending = true
                    performHapticFeedback(android.view.HapticFeedbackConstants.KEYBOARD_TAP)
                    true
                } else {
                    event.actionMasked == MotionEvent.ACTION_UP ||
                        event.actionMasked == MotionEvent.ACTION_CANCEL
                }
            }
        }
        return LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
            setPadding(dp(8), dp(8), dp(8), dp(8))
            addView(joystick)
            addView(View(this@MainActivity), LinearLayout.LayoutParams(0, 1, 1f))
            addView(jumpButton)
        }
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

    private fun connect() {
        val state = transport.connectionState()
        if (PlayChrome.isLiveConnection(state)) return
        val name = nameInput.text.toString().trim()
        if (!NAME_PATTERN.matches(name)) {
            showConnectError("Display name must be 1–16 ASCII letters, numbers, spaces, _ or -.")
            return
        }
        if (nativeHandle != 0L) nativeDestroy(nativeHandle)
        nativeHandle = nativeCreate(transport, name)
        lastHud = PlayHud.offline()
        applyHud(lastHud)
        lastChatPayload = ""
        chatLog.text = ""
        endpointInput.clearFocus()
        nameInput.clearFocus()
        val started = nativeHandle != 0L &&
            nativeConnect(nativeHandle, endpointInput.text.toString().trim())
        if (!started) {
            showConnectError("Invalid secure endpoint or connection could not start.")
        } else {
            connectError.visibility = View.GONE
        }
        menuOpen = false
        syncChrome()
    }

    private fun sendChat() {
        val outgoing = chatField.text.toString()
        if (outgoing.isBlank() || nativeHandle == 0L) return
        nativeSendChat(nativeHandle, outgoing)
        chatField.setText("")
        chatField.clearFocus()
        hideKeyboard()
        if (nativeHandle != 0L) {
            applyChat(String(nativeChat(nativeHandle), StandardCharsets.UTF_8))
        }
    }

    private var lastHud = PlayHud.offline()

    private fun applyHud(hud: PlayHud) {
        lastHud = hud
        coinsView.text = "Coins ${hud.coins}"
        deathsView.text = "Deaths ${hud.deaths}"
        checkpointView.text = "CP ${hud.checkpointLabel()}"
        finishView.text = "Finish ${hud.finishLabel()}"
        statusView.text = hud.status
        styleStatus(hud.status)
        if (!PlayChrome.isLiveConnection(transport.connectionState()) &&
            hud.status != "Offline" && hud.status != "Connected") {
            showConnectError(hud.status)
        }
    }

    private fun applyChat(payload: String) {
        if (payload == lastChatPayload) return
        lastChatPayload = payload
        chatLog.text = PlayChrome.parseChat(payload).joinToString("\n") { it.display() }
        chatScroll.post { chatScroll.fullScroll(View.FOCUS_DOWN) }
    }

    private fun syncChrome() {
        val playing = PlayChrome.isLiveConnection(transport.connectionState())
        connectCard.visibility = if (playing) View.GONE else View.VISIBLE
        menuButton.visibility = if (playing) View.VISIBLE else View.GONE
        if (!playing && menuOpen) menuOpen = false
        menuPanel.visibility = if (playing && menuOpen) View.VISIBLE else View.GONE
        val showChat = playing && lastHud.joined
        chatStrip.visibility = if (showChat) View.VISIBLE else View.GONE
        if (!showChat && ::chatField.isInitialized && chatField.hasFocus()) {
            chatField.clearFocus()
            hideKeyboard()
        }
    }

    private fun connectFormFocused(): Boolean =
        ::endpointInput.isInitialized && (endpointInput.hasFocus() || nameInput.hasFocus())

    private fun showConnectError(message: String) {
        connectError.text = message
        connectError.visibility = View.VISIBLE
    }

    private fun styleStatus(status: String) {
        val connected = status == "Connected"
        statusView.setTextColor(Color.parseColor(if (connected) "#14532D" else "#1C2430"))
        statusView.background = panel(Color.parseColor(if (connected) "#D8F3DC" else "#F4E3C3"), 8)
    }

    private fun hideKeyboard() {
        val imm = getSystemService(InputMethodManager::class.java)
        imm?.hideSoftInputFromWindow(window.decorView.windowToken, 0)
    }

    private fun hudStat(label: String): TextView = TextView(this).apply {
        text = label
        textSize = 13f
        setTextColor(Color.parseColor("#F4F1EA"))
        setPadding(0, dp(1), dp(12), dp(1))
    }

    private fun row(first: TextView, second: TextView): LinearLayout = LinearLayout(this).apply {
        orientation = LinearLayout.HORIZONTAL
        addView(first)
        addView(second)
    }

    private fun panel(color: Int, radiusDp: Int): GradientDrawable = GradientDrawable().apply {
        setColor(color)
        cornerRadius = dp(radiusDp).toFloat()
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
                        (y - lastCameraTouchY) / density,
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
                    } else {
                        cameraTouchPointerId = MotionEvent.INVALID_POINTER_ID
                    }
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
