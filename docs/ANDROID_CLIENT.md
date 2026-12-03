# Android Client

## A2 — application and shared-runtime foundation

The Kotlin application shell and JNI bridge load the same platform-independent
C++20 runtime used by the Windows client. Android builds use the NDK/CMake and
exclude desktop IXWebSocket/OpenSSL and raylib dependencies.

## A3 — Android WebSocket networking

The Android application uses OkHttp 4.12.0 for WebSocket connections. The
Kotlin adapter owns the Android socket lifecycle, bounded event queue, TLS
connection, and reconnection scheduling. The JNI bridge implements the shared
`blockyard::network::Transport` contract and forwards protocol messages to
the existing `GameSession`.

### Connection contract

- Production endpoints must use `wss://host/ws?world=<worldId>`.
- The endpoint must have a host, no embedded credentials, no fragment, and a
  non-empty `world` query parameter.
- Plain `ws://` is rejected; no insecure cleartext fallback is provided.
- OkHttp performs TLS certificate and hostname validation using platform
  trust configuration.
- WebSocket ping frames are sent every 20 seconds.
- Text messages are limited to 2 MiB; binary messages are rejected.
- The Kotlin-to-native event queue is bounded to 256 entries.
- Unexpected connection loss retries after 1, 2, 4, 8, then 15 seconds,
  remaining capped at 15 seconds.
- Application close codes 4000–4999 are terminal and are not retried.
- A successful reconnect causes the shared GameSession to send the same
  display-name join message and replace room state from the next welcome
  snapshot.

### Android screen

The current screen is a networking diagnostic shell. It accepts a secure
WebSocket endpoint and display name, exposes Connect/Disconnect, advances the
shared session update loop, and displays connection state, room membership,
and remote-player count. It is not yet the game renderer.

The default endpoint points to the current Blockyard hosted backend. If the
backend deployment changes, enter its current WebSocket endpoint manually.

### Validation and remaining work

Android unit tests cover endpoint policy, terminal close codes, and retry
backoff. GitHub Actions builds the debug APK for ARM64 and x86-64 and runs the
Android unit tests. The Windows client and portable C++ test workflows remain
unchanged.

A3 does not include rendering, touch controls, authentication, private Studio
creator keys, or release signing. Those remain separate milestones.
