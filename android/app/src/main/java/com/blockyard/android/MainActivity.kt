package com.blockyard.android

import android.app.Activity
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.view.Gravity
import android.view.ViewGroup
import android.widget.Button
import android.widget.EditText
import android.widget.LinearLayout
import android.widget.TextView
import java.nio.charset.StandardCharsets

class MainActivity : Activity() {
    private external fun nativeCreate(transport: AndroidWebSocketTransport, playerName: String): Long
    private external fun nativeConnect(handle: Long, endpoint: String): Boolean
    private external fun nativeTick(handle: Long, deltaSeconds: Double)
    private external fun nativeStatus(handle: Long): ByteArray
    private external fun nativeDisconnect(handle: Long)
    private external fun nativeDestroy(handle: Long)

    private val handler = Handler(Looper.getMainLooper())
    private lateinit var transport: AndroidWebSocketTransport
    private lateinit var endpointInput: EditText
    private lateinit var nameInput: EditText
    private lateinit var statusText: TextView
    private lateinit var connectButton: Button
    private var nativeHandle = 0L
    private var lastTickNanos = 0L

    private val updateLoop = object : Runnable {
        override fun run() {
            if (nativeHandle != 0L) {
                val now = System.nanoTime()
                val delta = if (lastTickNanos == 0L) 1.0 / 60.0
                    else (now - lastTickNanos).toDouble() / 1_000_000_000.0
                lastTickNanos = now
                nativeTick(nativeHandle, delta.coerceAtMost(0.1))
                statusText.text = String(nativeStatus(nativeHandle), StandardCharsets.UTF_8)
                val state = transport.connectionState()
                connectButton.text = if (
                    state == AndroidWebSocketTransport.STATE_CONNECTED ||
                    state == AndroidWebSocketTransport.STATE_CONNECTING ||
                    state == AndroidWebSocketTransport.STATE_RECONNECTING
                ) "Disconnect" else "Connect"
            }
            handler.postDelayed(this, 250L)
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        transport = AndroidWebSocketTransport()
        nativeHandle = nativeCreate(transport, "Android")

        val title = TextView(this).apply {
            text = "BLOCKYARD"
            textSize = 28f
            gravity = Gravity.CENTER
        }
        val subtitle = TextView(this).apply {
            text = "Android multiplayer networking"
            textSize = 16f
            gravity = Gravity.CENTER
        }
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
                    nativeDestroy(nativeHandle)
                    nativeHandle = nativeCreate(transport, name)
                    val started = nativeConnect(nativeHandle, endpointInput.text.toString().trim())
                    if (!started) statusText.text = "Invalid secure endpoint or connection already active."
                }
            }
        }
        statusText = TextView(this).apply {
            textSize = 14f
            gravity = Gravity.CENTER
            text = "Native runtime ready. Enter a secure WebSocket endpoint to join a room."
        }

        val content = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            gravity = Gravity.CENTER
            setPadding(24, 24, 24, 24)
            addView(title)
            addView(subtitle)
            addView(endpointInput, matchWidth())
            addView(nameInput, matchWidth())
            addView(connectButton, matchWidth())
            addView(statusText, matchWidth())
        }
        setContentView(content)
        lastTickNanos = System.nanoTime()
        handler.post(updateLoop)
    }

    override fun onDestroy() {
        handler.removeCallbacks(updateLoop)
        if (nativeHandle != 0L) {
            nativeDestroy(nativeHandle)
            nativeHandle = 0L
        }
        super.onDestroy()
    }

    private fun matchWidth(): LinearLayout.LayoutParams =
        LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT)

    companion object {
        private val NAME_PATTERN = Regex("[A-Za-z0-9 _-]{1,16}")

        init {
            System.loadLibrary("blockyard-android-core")
        }
    }
}
