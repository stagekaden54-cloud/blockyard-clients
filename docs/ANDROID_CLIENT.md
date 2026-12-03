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

## A4 — Android touch controls

The Android screen now includes a virtual joystick and a dedicated jump
button. Joystick displacement is converted into the shared `InputState`
direction axes, with radial normalization so diagonal movement does not exceed
the normal movement magnitude. Upward screen movement maps to forward movement.
The jump button queues a one-frame jump press for the shared fixed-step
simulation.

The Android activity advances the shared session at approximately 60 Hz and
refreshes connection diagnostics separately at 4 Hz. Touch controls remain
available while the app is connected or offline. The joystick uses Android
pointer tracking and resets when its active pointer is released or cancelled.
The layout keeps the controls in a separate bottom row and applies system
window insets for screen-safe spacing.

### Android screen

The current screen is still a networking and input diagnostic shell. It
accepts a secure WebSocket endpoint and display name, exposes
Connect/Disconnect, advances the shared session, and displays connection
state, room membership, and remote-player count. The native player simulation
now receives touch input, but there is not yet a 3D Android renderer to show
the world or avatar. Rendering is the next A5 milestone.

### Validation and remaining work

Android unit tests cover endpoint policy, terminal close codes, reconnect
backoff, and joystick input normalization. GitHub Actions builds the debug APK
for ARM64 and x86-64 and runs the Android unit tests. The Windows client and
portable C++ test workflows remain unchanged.

Authentication, private Studio creator keys, release signing, and Android
3D rendering remain separate milestones.
