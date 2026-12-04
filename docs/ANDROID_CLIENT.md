# Android Client

## A2 — application and shared-runtime foundation

The Kotlin application shell and JNI bridge load the same platform-independent C++20 runtime used by the Windows client. Android builds use the NDK/CMake and exclude desktop IXWebSocket/OpenSSL and raylib dependencies.

## A3 — Android WebSocket networking

The Android application uses OkHttp 4.12.0 for WebSocket connections. The Kotlin adapter owns the Android socket lifecycle, bounded event queue, TLS connection, and reconnection scheduling. The JNI bridge implements the shared `blockyard::network::Transport` contract and forwards protocol messages to the existing `GameSession`.

- Production endpoints must use `wss://host/ws?world=<worldId>`; plain `ws://` is rejected.
- OkHttp performs TLS certificate and hostname validation using platform trust configuration.
- Text messages are limited to 2 MiB; binary messages are rejected.
- The event queue is bounded to 256 entries; reconnect delays are capped at 15 seconds.
- Application close codes 4000–4999 are terminal and are not retried.

## A4 — Android touch controls

The Android screen includes a virtual joystick and dedicated jump button. Joystick displacement maps to the shared `InputState` direction axes with radial normalization. The activity advances the shared session at approximately 60 Hz and refreshes diagnostics and map snapshots separately at 4 Hz.

## A5.1 — OpenGL ES rendering foundation

The Android app owns a dedicated `GLSurfaceView` using OpenGL ES 2.0. It establishes the EGL context, viewport, depth buffer, and continuous render loop. Surface pause/resume follows the Activity lifecycle. The Windows raylib renderer remains unchanged.

## A5.2 — starter map and baseplate

The JNI bridge exports a bounded snapshot of the shared native `GameSession` map model. The Android renderer converts that snapshot into colored box geometry, applies each part's position, dimensions, and Y rotation, and draws the baseplate and parts in a single batched OpenGL ES draw call. Snapshots are transferred at 4 Hz rather than on every rendered frame.

To bound mobile memory and frame time, the first pass renders at most 2,048 map parts. Wedge and cylinder shape codes are retained in the snapshot but are rendered as boxes in this increment; dedicated shape geometry and chunked visibility culling can follow. Local/remote avatars and camera following are subsequent A5 steps.

A real-device visual/performance test remains required. Android release signing, authentication, and production distribution remain separate milestones.
