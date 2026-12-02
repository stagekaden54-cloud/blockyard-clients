# Blockyard Clients

Native client development for Blockyard, with a shared C++20 gameplay and
multiplayer runtime and platform-specific application shells.

## Shared runtime

The platform-independent runtime owns:

- Blockyard map loading and server-world synchronization.
- Player physics, collision, checkpoints, respawning, and gameplay state.
- Room membership, remote-player snapshots, and movement reconciliation.
- Chat history and message sanitization.
- Fixed-step simulation and the shared input contract.

Platform applications translate their native input into
`blockyard::InputState`, provide a `blockyard::network::Transport` adapter,
and render the resulting session state. The shared runtime does not depend on
raylib, Win32, Android SDK classes, or IXWebSocket.

The Windows client currently supplies the first renderer and transport
adapters. Android is the next platform target; the Android application,
touch controls, Android networking adapter, and APK packaging are not part of
the current A1 shared-runtime extraction.

## Windows client

The Windows client is a native C++20 application using CMake and Visual Studio
2022 x64. The legacy 2016 Windows client is a selective porting reference; its
historical project file is not the modern build system.

### Implemented

- Native Windows application using raylib 5.5.
- CMake-based dependency and build configuration.
- Blockyard v1 JSON map loader with input validation.
- Native 3D map rendering for boxes and cylinders.
- Local player avatar, third-person follow camera, WASD movement and jumping.
- Portable C++ collision and gameplay simulation.
- Local coins, checkpoints, jump pads, teleport pads, finish blocks and respawn.
- Starter map and FPS/player diagnostics.
- Native WebSocket transport using IXWebSocket 11.4.6.
- Protocol messages aligned with the existing Blockyard server contract.
- Public-room join, periodic local player-state updates, and remote-player
  snapshot handling.
- Server world snapshot loading, baseplate/spawn synchronization, and live
  block placement/removal/batch edit updates with collision-world rebuilds.
- Native player physics and avatar scale aligned with the browser world units.
- Remote player placeholders with smoothed movement and connection status display.
- Native multiplayer room chat with Enter-to-type, bounded message input, and player/system message history.
- Automatic WebSocket recovery with capped exponential backoff, same-room rejoin, and fresh world/roster snapshots.

### Still to implement

- Private Studio draft joining and creator-key handling.
- Manual reconnect controls and configurable retry settings.
- Wedge/ramp mesh rendering (currently shown as a box placeholder).
- Packaged tester release and live end-to-end multiplayer verification.
- Android application, touch controls, and Android package validation.

The native networking layer connects to the real backend protocol, but it does
not yet make the Windows client feature-complete or anti-cheat protected.
Movement is server-validated, but the server does not yet simulate all
character movement from input commands. See
[the networking milestone](docs/WEBSOCKET_MULTIPLAYER.md), the
[renderer/map-loading milestone](docs/RENDERER_AND_MAP_LOADING.md), and the
[migration plan](docs/PORTING_PLAN.md).

### Connecting to a room

```powershell
blockyard-windows.exe --endpoint "wss://your-host/ws?world=starter-yard" --name "Builder"
```

Without `--endpoint`, the client runs offline. Local `ws://` endpoints require
the explicit `--allow-insecure-localhost` option.
