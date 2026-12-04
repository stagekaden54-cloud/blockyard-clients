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

The Android screen includes a virtual joystick and a dedicated jump button.
Joystick displacement is converted into the shared `InputState` direction
axes, with radial normalization so diagonal movement does not exceed the
normal movement magnitude. Upward screen movement maps to forward movement.
The jump button queues a one-frame jump press for the shared fixed-step
simulation.

The Android activity advances the shared session at approximately 60 Hz and
refreshes connection diagnostics separately at 4 Hz. Touch controls remain
available while the app is connected or offline. The joystick uses Android
pointer tracking and resets when its active pointer is released or cancelled.
The layout keeps the controls in a separate bottom row and applies system
window insets for screen-safe spacing.

## A5.1 — Android OpenGL ES rendering foundation

The Android app now owns a dedicated `GLSurfaceView` using OpenGL ES 2.0.
The renderer establishes the EGL context, viewport, depth buffer, sky-colored
clear frame, and continuous render loop. Surface pause/resume follows the
Activity lifecycle, and the gameplay/session tick is paused while the Activity
is backgrounded.

The existing Windows raylib renderer remains unchanged and is not linked into
the Android APK. This step is intentionally a graphics foundation: map
geometry, the local avatar, third-person camera, and remote players are the
next A5 rendering increments.

### Validation and remaining work

GitHub Actions builds the debug APK for ARM64 and x86-64 and runs Android
unit tests. A real-device visual and lifecycle test is still required. Android
release signing, authentication, and production distribution remain separate
milestones.
