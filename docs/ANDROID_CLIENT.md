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

The Android screen includes a virtual joystick and dedicated jump button. Joystick displacement maps to the shared `InputState` direction axes with radial normalization. The activity advances the shared session at approximately 60 Hz and refreshes diagnostics at 4 Hz and player/map snapshots at 20 Hz.

## A5.1 — OpenGL ES rendering foundation

The Android app owns a dedicated `GLSurfaceView` using OpenGL ES 2.0. It establishes the EGL context, viewport, depth buffer, and continuous render loop. Surface pause/resume follows the Activity lifecycle. The Windows raylib renderer remains unchanged.

## A5.2 — starter map and baseplate

The JNI bridge exports a bounded snapshot of the shared native `GameSession` map model. The Android renderer converts that snapshot into colored geometry, applies each part's position, dimensions, and Y rotation, and draws the baseplate and parts in a single batched OpenGL ES draw call. Snapshots are transferred at 4 Hz rather than on every rendered frame.

To bound mobile memory and frame time, the first pass renders at most 2,048 map parts. Dedicated wedge and cylinder meshes were added in A7. Chunked visibility culling can follow. Local/remote avatars and camera following are subsequent A5 steps.

A real-device visual/performance test remains required. Android release signing, authentication, and production distribution remain separate milestones.

## A5.3 — local player and third-person camera

The JNI scene snapshot now includes the authoritative local player position and yaw
from the shared `GameSession`, after the bounded map-part records. The Android
OpenGL ES renderer draws a classic six-part block avatar (head, torso, two arms,
and two legs) from that state. Player snapshots are transferred at 20 Hz and
interpolated on the render thread to avoid visibly stepping at the network/UI
refresh interval.

The camera follows behind the local avatar with smoothing. Its camera boom
samples the path back toward the desired camera position against conservative
world-space bounds for map parts, shortening the boom when geometry obstructs
the view. The Windows renderer and shared gameplay physics remain unchanged.

The current camera collision pass is intentionally conservative: rotated map
parts use an enclosing axis-aligned bound, and camera sampling is discrete.
A real-device visual test is still required, especially around narrow gaps,
sloped parts, and dense geometry. Remote avatar rendering, camera look input,
and more exact camera collision are follow-up work.

## A5.4 — remote player avatars

The JNI scene snapshot now exports each remote player's stable runtime ID,
position, yaw, movement flag, and RGB color. The record is bounded to 64
players and validated on the Kotlin side before it reaches rendering.

The Android OpenGL ES renderer builds six-part block avatars for remote players,
uses the server-provided player color for each torso, and interpolates position
and yaw on the GL thread between scene snapshots. Remote avatar state is keyed
by player ID and removed when that player leaves the current snapshot. Remote
geometry is submitted as one batched draw call after the map and local avatar.

The snapshot record is now:
- Local player trailer: position XYZ, yaw, remote-player count.
- Remote player record: player ID, position XYZ, yaw, movement flag, RGB.

The movement flag is retained for future animation work; this milestone renders
the stable block avatar and smooths its transform. A real-device multiplayer
visual test remains required.


## A5.5 — touch-controlled orbit camera

The Android renderer accepts single-finger drag gestures over the 3D viewport. Horizontal movement orbits the camera around the local player; vertical movement adjusts camera elevation. The camera remains in third-person follow mode and continues smoothing its position while the player moves.

Touch input is handled by the renderer view, independently of the movement joystick and jump button below it. The active pointer is tracked across multi-touch pointer changes, and camera elevation is clamped to keep the view above the horizon. Camera look changes only the view; it does not rotate or steer the player character. A real-device usability test remains required.


## A5.6 — swept camera collision

The camera boom now uses continuous segment-versus-expanded-AABB intersection
instead of discrete point samples. This prevents thin map parts from being
skipped between sample positions and applies a clearance radius around each
obstacle. Rotated parts remain conservatively represented by enclosing
world-space AABBs. When an obstruction is detected, the camera retracts
immediately to the safe boom distance; unobstructed camera movement retains
the existing smoothing. Unit tests cover thin obstacles, clearance, misses,
starting inside an obstacle, and non-finite input. A real-device test remains
required around rotated parts, dense geometry, and narrow passages.

## A6 — playable HUD and chat

The connect form is a centered card over the world. It hides while the socket
is connecting, connected, or reconnecting, and returns if the connection ends.
Disconnect lives in a Menu button instead of on that card. Joystick and jump
stay on screen.

The JNI bridge exports `nativeHud` and `nativeChat` from the shared
`GameSession`. The overlay shows coins, deaths, the active checkpoint, finish
count with best time, and the network status. Chat history is polled at 4 Hz.
Sending a message calls `GameSession::sendChat`. While the chat field is
focused, the menu is open, or a connect field is focused, `nativeTick` passes
`gameplayEnabled = false`, so typing does not move or jump the player.

HUD and chat use a small tab- and unit-separator wire format covered by
`blockyard-play-snapshot` and `PlayChromeTest`. Release signing and account
sign-in remain separate milestones.

## A7 — wedge and cylinder map geometry

The JNI scene snapshot already exported a shape code for each map part:
`0` box, `1` wedge, and `2` cylinder. The Android OpenGL ES renderer now
builds dedicated meshes from those codes instead of drawing every part as a
box.

- Boxes keep the previous 36-vertex cube path, including avatar pieces.
- Wedges are triangular prisms whose local `+Z` end is the high face, matching
  shared ramp collision.
- Cylinders are elliptical columns scaled independently on width and depth,
  matching shared cylinder collision.
- Unknown shape codes still render as boxes.
- Camera collision continues to use conservative world-space AABBs.

`MapPartGeometryTest` covers shape-code mapping, wedge slope orientation,
cylinder elliptical footprints, and Y rotation. A real-device visual test
remains required.

