package com.blockyard.android

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class PlayChromeTest {
    @Test
    fun liveConnectionHidesTheConnectForm() {
        assertTrue(PlayChrome.isLiveConnection(AndroidWebSocketTransport.STATE_CONNECTING))
        assertTrue(PlayChrome.isLiveConnection(AndroidWebSocketTransport.STATE_CONNECTED))
        assertTrue(PlayChrome.isLiveConnection(AndroidWebSocketTransport.STATE_RECONNECTING))
        assertFalse(PlayChrome.isLiveConnection(AndroidWebSocketTransport.STATE_DISCONNECTED))
        assertFalse(PlayChrome.isLiveConnection(AndroidWebSocketTransport.STATE_CLOSING))
    }

    @Test
    fun chatFocusAndMenuBlockGameplay() {
        assertFalse(PlayChrome.gameplayEnabled(chatFocused = true, menuOpen = false, formFocused = false))
        assertFalse(PlayChrome.gameplayEnabled(chatFocused = false, menuOpen = true, formFocused = false))
        assertFalse(PlayChrome.gameplayEnabled(chatFocused = false, menuOpen = false, formFocused = true))
        assertTrue(PlayChrome.gameplayEnabled(chatFocused = false, menuOpen = false, formFocused = false))
    }

    @Test
    fun parsesHudWireFormat() {
        val hud = PlayChrome.parseHud("3\t1\t2\t1\t12.500000\t1\tConnected")
        assertEquals(3, hud.coins)
        assertEquals(1, hud.deaths)
        assertEquals("2", hud.checkpointLabel())
        assertEquals("1 · 12.50s", hud.finishLabel())
        assertTrue(hud.joined)
        assertEquals("Connected", hud.status)
    }

    @Test
    fun malformedHudFallsBackToOffline() {
        val hud = PlayChrome.parseHud("not-a-hud")
        assertEquals(PlayHud.offline(), hud)
        assertEquals("—", hud.checkpointLabel())
        assertEquals("—", hud.finishLabel())
    }

    @Test
    fun parsesChatWireFormat() {
        val lines = PlayChrome.parseChat("1\u001fSystem\u001fYou respawned.\n0\u001fAda\u001fhellothere")
        assertEquals(2, lines.size)
        assertTrue(lines[0].system)
        assertEquals("System: You respawned.", lines[0].display())
        assertEquals("Ada: hellothere", lines[1].display())
        assertTrue(PlayChrome.parseChat("").isEmpty())
    }
}
