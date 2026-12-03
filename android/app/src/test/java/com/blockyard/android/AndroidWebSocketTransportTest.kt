package com.blockyard.android

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class AndroidWebSocketTransportTest {
    @Test
    fun acceptsSecureBlockyardEndpoint() {
        assertTrue(
            AndroidWebSocketTransport.isAllowedEndpoint(
                "wss://example.test/ws?world=starter-yard"
            )
        )
    }

    @Test
    fun rejectsInsecureAndMalformedEndpoints() {
        assertFalse(AndroidWebSocketTransport.isAllowedEndpoint("ws://example.test/ws?world=starter-yard"))
        assertFalse(AndroidWebSocketTransport.isAllowedEndpoint("https://example.test/ws?world=starter-yard"))
        assertFalse(AndroidWebSocketTransport.isAllowedEndpoint("wss://example.test/other?world=starter-yard"))
        assertFalse(AndroidWebSocketTransport.isAllowedEndpoint("wss://example.test/ws"))
        assertFalse(AndroidWebSocketTransport.isAllowedEndpoint("wss://user:pass@example.test/ws?world=starter-yard"))
        assertFalse(AndroidWebSocketTransport.isAllowedEndpoint("wss://example.test/ws?world="))
    }

    @Test
    fun retryDelayUsesCappedExponentialBackoff() {
        assertEquals(1_000L, AndroidWebSocketTransport.retryDelayMilliseconds(1))
        assertEquals(2_000L, AndroidWebSocketTransport.retryDelayMilliseconds(2))
        assertEquals(4_000L, AndroidWebSocketTransport.retryDelayMilliseconds(3))
        assertEquals(8_000L, AndroidWebSocketTransport.retryDelayMilliseconds(4))
        assertEquals(15_000L, AndroidWebSocketTransport.retryDelayMilliseconds(5))
        assertEquals(15_000L, AndroidWebSocketTransport.retryDelayMilliseconds(20))
    }

    @Test
    fun applicationCloseCodesAreTerminal() {
        assertFalse(AndroidWebSocketTransport.isTerminalCloseCode(1000))
        assertFalse(AndroidWebSocketTransport.isTerminalCloseCode(1012))
        assertTrue(AndroidWebSocketTransport.isTerminalCloseCode(4004))
        assertTrue(AndroidWebSocketTransport.isTerminalCloseCode(4999))
    }
}
