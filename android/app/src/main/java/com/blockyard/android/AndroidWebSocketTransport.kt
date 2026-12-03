package com.blockyard.android

import android.os.Handler
import android.os.Looper
import okhttp3.OkHttpClient
import okhttp3.Request
import okhttp3.Response
import okhttp3.WebSocket
import okhttp3.WebSocketListener
import okio.ByteString
import org.json.JSONObject
import java.net.URI
import java.nio.charset.StandardCharsets
import java.util.ArrayDeque
import java.util.concurrent.TimeUnit

/**
 * Android's WebSocket adapter. It owns socket lifecycle and emits bounded
 * UTF-8 event records for the shared C++ Transport implementation to consume.
 */
internal class AndroidWebSocketTransport {
    private val lock = Any()
    private val mainHandler = Handler(Looper.getMainLooper())
    private val client = OkHttpClient.Builder()
        .pingInterval(20, TimeUnit.SECONDS)
        .connectTimeout(10, TimeUnit.SECONDS)
        .readTimeout(0, TimeUnit.MILLISECONDS)
        .build()

    private val events = ArrayDeque<ByteArray>()
    private var queuedBytes = 0
    private var socket: WebSocket? = null
    private var endpoint: String? = null
    private var state = STATE_DISCONNECTED
    private var intentionalClose = false
    private var hasConnected = false
    private var retryAttempt = 0
    private var retryRunnable: Runnable? = null

    fun connect(value: String): Boolean {
        if (!isAllowedEndpoint(value)) {
            enqueueEvent(event("error", "Endpoint must be a valid wss://host/ws?world=... URL."))
            return false
        }

        synchronized(lock) {
            if (state == STATE_CONNECTING || state == STATE_CONNECTED ||
                state == STATE_RECONNECTING || state == STATE_CLOSING) {
                return false
            }
            endpoint = value
            intentionalClose = false
            hasConnected = false
            retryAttempt = 0
            events.clear()
            queuedBytes = 0
            startSocketLocked()
        }
        return true
    }

    fun sendText(payload: ByteArray): Boolean {
        synchronized(lock) {
            if (state != STATE_CONNECTED || payload.isEmpty() ||
                payload.size > MAX_MESSAGE_BYTES) {
                return false
            }
            return socket?.send(ByteString.of(*payload)) == true
        }
    }

    fun drainEvents(maximum: Int): Array<ByteArray> = synchronized(lock) {
        val count = maximum.coerceAtLeast(0).coerceAtMost(events.size)
        Array(count) {
            events.removeFirst().also { queuedBytes -= it.size }
        }
    }

    fun connectionState(): Int = synchronized(lock) { state }

    fun disconnect() {
        synchronized(lock) {
            intentionalClose = true
            state = STATE_CLOSING
            retryRunnable?.let(mainHandler::removeCallbacks)
            retryRunnable = null
            val oldSocket = socket
            socket = null
            oldSocket?.close(1000, "Client disconnect")
            endpoint = null
            enqueueEvent(event("disconnected", "Disconnected by user."))
            state = STATE_DISCONNECTED
        }
    }

    private fun startSocketLocked() {
        val target = endpoint ?: return
        state = STATE_CONNECTING
        val request = Request.Builder().url(target).build()
        socket = client.newWebSocket(request, listener)
    }

    private val listener = object : WebSocketListener() {
        override fun onOpen(webSocket: WebSocket, response: Response) {
            synchronized(lock) {
                if (socket !== webSocket || intentionalClose) return
                state = STATE_CONNECTED
                retryAttempt = 0
                val detail = if (hasConnected) {
                    "Connection restored; rejoining room."
                } else {
                    "WebSocket connection opened."
                }
                hasConnected = true
                enqueueEvent(event("connected", detail))
            }
        }

        override fun onMessage(webSocket: WebSocket, text: String) {
            val bytes = text.toByteArray(StandardCharsets.UTF_8)
            if (bytes.size > MAX_MESSAGE_BYTES) {
                synchronized(lock) {
                    if (socket === webSocket) {
                        enqueueEvent(event("error", "Server message exceeds the 2 MiB limit."))
                    }
                }
                webSocket.close(1009, "Message too large")
                return
            }
            synchronized(lock) {
                if (socket === webSocket && !intentionalClose) enqueue(bytes)
            }
        }

        override fun onMessage(webSocket: WebSocket, bytes: ByteString) {
            synchronized(lock) {
                if (socket === webSocket && !intentionalClose) {
                    enqueueEvent(event("error", "Binary server messages are not supported."))
                }
            }
            webSocket.close(1003, "Text messages required")
        }

        override fun onClosed(webSocket: WebSocket, code: Int, reason: String) {
            synchronized(lock) {
                if (socket !== webSocket || intentionalClose) return
                socket = null
                if (isTerminalCloseCode(code)) {
                    state = STATE_DISCONNECTED
                    enqueueEvent(event("disconnected", "Server closed the room connection ($code): $reason"))
                } else {
                    scheduleReconnectLocked("Connection closed ($code): $reason")
                }
            }
        }

        override fun onFailure(webSocket: WebSocket, error: Throwable, response: Response?) {
            synchronized(lock) {
                if (socket !== webSocket || intentionalClose) return
                socket = null
                scheduleReconnectLocked("Connection failed: ${error.message ?: "network error"}")
            }
        }
    }

    private fun scheduleReconnectLocked(detail: String) {
        state = STATE_RECONNECTING
        retryAttempt += 1
        val wait = retryDelayMilliseconds(retryAttempt)
        enqueueEvent(
            event(
                "reconnecting",
                "$detail; retrying in about ${(wait + 999L) / 1000L}s.",
                retryAttempt,
                wait.toInt()
            )
        )

        retryRunnable?.let(mainHandler::removeCallbacks)
        val retry = Runnable {
            synchronized(lock) {
                retryRunnable = null
                if (!intentionalClose && state == STATE_RECONNECTING) startSocketLocked()
            }
        }
        retryRunnable = retry
        mainHandler.postDelayed(retry, wait)
    }

    private fun enqueue(bytes: ByteArray) {
        if (bytes.size > MAX_QUEUED_BYTES) return
        while (events.isNotEmpty() &&
            (events.size >= MAX_QUEUED_EVENTS || queuedBytes + bytes.size > MAX_QUEUED_BYTES)) {
            queuedBytes -= events.removeFirst().size
        }
        events.addLast(bytes)
        queuedBytes += bytes.size
    }

    private fun enqueueEvent(bytes: ByteArray) = synchronized(lock) {
        enqueue(bytes)
    }

    private fun event(
        name: String,
        detail: String,
        retryCount: Int = 0,
        retryWaitMilliseconds: Int = 0
    ): ByteArray = JSONObject()
        .put("event", name)
        .put("detail", detail)
        .put("retryCount", retryCount)
        .put("retryWaitMilliseconds", retryWaitMilliseconds)
        .toString()
        .toByteArray(StandardCharsets.UTF_8)

    companion object {
        const val STATE_DISCONNECTED = 0
        const val STATE_CONNECTING = 1
        const val STATE_CONNECTED = 2
        const val STATE_RECONNECTING = 3
        const val STATE_CLOSING = 4

        private const val MAX_MESSAGE_BYTES = 2 * 1024 * 1024
        private const val MAX_QUEUED_EVENTS = 256
        private const val MAX_QUEUED_BYTES = 4 * 1024 * 1024

        internal fun retryDelayMilliseconds(attempt: Int): Long {
            if (attempt <= 0) return 1_000L
            var delay = 1_000L
            repeat((attempt - 1).coerceAtMost(20)) {
                delay = (delay * 2L).coerceAtMost(15_000L)
            }
            return delay.coerceAtMost(15_000L)
        }

        internal fun isTerminalCloseCode(code: Int): Boolean = code in 4000..4999

        internal fun isAllowedEndpoint(value: String): Boolean {
            if (value.isBlank() || value.length > 2048 || value.any { it.isISOControl() }) {
                return false
            }
            return try {
                val uri = URI(value)
                val query = uri.rawQuery ?: return false
                uri.scheme == "wss" &&
                    !uri.host.isNullOrBlank() &&
                    uri.rawUserInfo == null &&
                    uri.rawFragment == null &&
                    uri.rawPath == "/ws" &&
                    query.split("&").any { it.startsWith("world=") && it.length > 6 }
            } catch (_: Exception) {
                false
            }
        }
    }
}
