# Native renderer and map-loading milestone

## Current Windows renderer

- Native C++20 desktop client using raylib 5.5.
- Loads validated Blockyard v1 JSON maps and the built-in starter map.
- Renders the baseplate, grid, blocks, local player, and interpolated remote players.
- Displays gameplay statistics, connection status, remote-player count, and room chat.
- Supports keyboard movement, jumping, mouse-wheel zoom, and right-mouse-drag camera orbit.\n- Supports Xbox-compatible gamepads: left stick movement, A-button jump, and right stick camera orbit, with an analog dead zone. Keyboard and mouse remain available.
- Camera orbit is independent of character rotation; vertical orbit is clamped to keep the camera above the ground.
- Chat input suppresses camera drag so text entry does not unexpectedly move the view.

## Map compatibility

The loader supports block, lava, spawn, checkpoint, coin, jump, teleport and
finish parts. It validates map bounds and part counts before rendering. Optional
map scripts are deliberately not executed by this client; BlockScript remains
a separate, server-side feature.

## Current limitations

- Wedge parts render as triangular prisms whose local `+Z` end is the high face, matching shared ramp collision. Cylinder parts continue to use the existing raylib cylinder mesh.
- Camera collision still uses conservative world-space AABBs around wedges and cylinders.
- The current Windows client has no in-game menu screens yet; controller menu navigation will be added alongside the first native menus.
- Windows camera collision now sweeps the camera boom against conservative world-space bounds for map parts. Rotated parts use enclosing AABBs; collision retracts immediately while unobstructed camera motion remains smoothed. Physical Windows testing is still required.
- The client needs hands-on testing on a Windows PC before it can be considered a tester release.
- Native authentication handoff and secure credential exchange remain separate backend work.

## Build

Use Visual Studio 2022 x64. CMake downloads raylib and nlohmann/json at
configure time, so the first configure requires network access.

```powershell
cmake --preset windows-msvc-x64
cmake --build --preset windows-msvc-x64-release
ctest --test-dir out/build/windows-msvc-x64 -C Release --output-on-failure
```

The executable is an early native client, not a release-ready distribution.


## Windows in-game menu (A1.4)

The native Windows client has a compact red **B** launcher in the upper-right corner.
It opens a three-tab overlay:

- **Players:** scrollable room roster, including the local Windows player. Remote
  platform labels are read from the optional `platform` field in player snapshots
  (`Windows`, `Android`, `iOS`, `Xbox`, or `PlayStation`). Older servers that
  do not send the field display `Unknown` rather than guessing.
- **Settings:** camera sensitivity and Low / Medium / High graphics presets.
  The presets adjust grid detail and the frame cap (30 / 60 / 120 FPS); actual
  frame rate remains subject to display refresh and VSync.
- **Controls:** keyboard/mouse and Xbox controller reference.

The menu pauses local gameplay input. Keyboard users can use B / Escape and
arrow keys; Xbox users can use B, A, and the D-pad. The roster scrolls with the
mouse wheel or D-pad. Platform badges currently use readable text labels; branded
platform artwork can be added when approved icon assets are available.


## Platform identification (A1.5)

- The local roster entry uses the platform compiled into this client rather
  than a hardcoded Windows label.
- Supported target macros cover Windows, Android, iOS, macOS, Linux, Xbox
  (when the Xbox SDK defines its target macro), and PlayStation (when the
  platform SDK defines its target macro).
- Remote `platform` fields are treated as untrusted server-reported metadata.
  The client only displays allowlisted platform names; arbitrary values become
  `Unknown`.
- The roster distinguishes local build-target detection from remote
  server-reported labels. Neither a compile-time macro nor a client-supplied
  string is cryptographic proof of a physical device.
- Server-side authenticated platform claims and platform attestation are not
  implemented by this client-only repository milestone. Android Play Integrity,
  Apple App Attest, and official console identity services require separate
  platform/backend integration and credentials. Until that work exists, remote
  labels must never be presented as verified.


## Player fall recovery (A1.9)

Players who fall below the existing world kill plane are returned to their
current respawn point. The initial point comes from the room welcome spawn;
touching a checkpoint updates the respawn point. Respawn clears vertical
velocity, grounded state, facing direction, and teleport lock, and stops
remaining movement input for that simulation step. The session immediately
sends the new position and idle state to the multiplayer server when connected.


## Checkpoint feedback (A1.10)

- Touching a new checkpoint updates the local respawn position through the
  shared physics runtime.
- The session adds a system chat notification: "Checkpoint activated. You will
  respawn here."
- The notification is emitted only when the physics runtime reports a newly
  activated checkpoint, not on every frame spent standing on it.
- The checkpoint's respawn position is currently session-local. Persisting
  checkpoint progress across reconnects or validating it on the server requires
  a corresponding backend protocol.


## Checkpoint identity and respawn reliability (A1.11)

- The shared physics runtime tracks the active checkpoint by its map-part identity,
  not by comparing only its X/Z coordinates.
- Activating a different checkpoint updates the respawn position and emits one
  activation event. Remaining on the same checkpoint does not emit repeated events.
- If checkpoint volumes overlap, the runtime selects the closest checkpoint
  center; exact distance ties are resolved by map-part order. This prevents
  overlapping checkpoints from alternating activation events frame to frame.
- Completing a course resets the active checkpoint to the room spawn so the next
  run starts from the correct baseline.
- Checkpoint state remains local to the current session; persistence and
  server-authoritative validation require backend protocol support.


## Checkpoint reset safety (A1.12)

- Rebuilding the live world after server block edits invalidates the current
  checkpoint and returns the respawn target to the room spawn. Server-backed
  block removal can reorder map-part vector indices, so stale checkpoint indices
  are never reused as if they were stable identities.
- Course completion clears any checkpoint activation event accumulated in
  earlier physics substeps of the same frame. The finish result takes precedence,
  preventing a stale checkpoint-activated notification.
- Checkpoint progress remains session-local and is intentionally reset after a
  live map rebuild until the room protocol supplies stable part identifiers.
