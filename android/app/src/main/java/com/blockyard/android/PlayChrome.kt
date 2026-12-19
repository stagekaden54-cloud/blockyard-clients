package com.blockyard.android

import kotlin.math.round

internal data class PlayHud(
    val coins: Int,
    val deaths: Int,
    val checkpoint: Int,
    val wins: Int,
    val bestTimeSeconds: Double,
    val joined: Boolean,
    val status: String,
) {
    fun checkpointLabel(): String = if (checkpoint < 0) "—" else checkpoint.toString()

    fun finishLabel(): String {
        if (wins <= 0 || !bestTimeSeconds.isFinite()) return "—"
        val centiseconds = round(bestTimeSeconds.coerceAtLeast(0.0) * 100.0).toLong()
        val whole = centiseconds / 100
        val fraction = (centiseconds % 100).toString().padStart(2, '0')
        return "$wins · $whole.${fraction}s"
    }

    companion object {
        fun offline(): PlayHud = PlayHud(
            coins = 0,
            deaths = 0,
            checkpoint = -1,
            wins = 0,
            bestTimeSeconds = 0.0,
            joined = false,
            status = "Offline",
        )
    }
}

internal data class ChatLine(
    val sender: String,
    val text: String,
    val system: Boolean,
) {
    fun display(): String = if (sender.isBlank()) text else "$sender: $text"
}

/**
 * Presentation rules for the Android play screen.
 *
 * Connection states match [AndroidWebSocketTransport]: 1 connecting, 2 connected,
 * 3 reconnecting. HUD payloads are the seven-field records from encodePlayHud.
 * Chat payloads are the unit-separator records from encodeChatLog.
 */
internal object PlayChrome {
    fun isLiveConnection(state: Int): Boolean = state == 1 || state == 2 || state == 3

    fun gameplayEnabled(chatFocused: Boolean, menuOpen: Boolean, formFocused: Boolean): Boolean =
        !chatFocused && !menuOpen && !formFocused

    fun parseHud(payload: String): PlayHud {
        val parts = payload.split('\t', limit = 7)
        if (parts.size < 7) return PlayHud.offline()
        val coins = parts[0].toIntOrNull() ?: return PlayHud.offline()
        val deaths = parts[1].toIntOrNull() ?: return PlayHud.offline()
        val checkpoint = parts[2].toIntOrNull() ?: return PlayHud.offline()
        val wins = parts[3].toIntOrNull() ?: return PlayHud.offline()
        val bestTime = parts[4].toDoubleOrNull() ?: return PlayHud.offline()
        if (!bestTime.isFinite()) return PlayHud.offline()
        val joined = when (parts[5]) {
            "1" -> true
            "0" -> false
            else -> return PlayHud.offline()
        }
        return PlayHud(
            coins = coins,
            deaths = deaths,
            checkpoint = checkpoint,
            wins = wins,
            bestTimeSeconds = bestTime,
            joined = joined,
            status = parts[6].ifBlank { "Offline" },
        )
    }

    fun parseChat(payload: String): List<ChatLine> {
        if (payload.isEmpty()) return emptyList()
        return payload.split('\n').mapNotNull { record ->
            val fields = record.split('\u001f', limit = 3)
            if (fields.size < 3) return@mapNotNull null
            val system = when (fields[0]) {
                "1" -> true
                "0" -> false
                else -> return@mapNotNull null
            }
            ChatLine(sender = fields[1], text = fields[2], system = system)
        }
    }
}
