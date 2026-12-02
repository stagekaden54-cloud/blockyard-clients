# Blockyard Clients

Native client development for Blockyard.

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

- Reconcile local movement against server-authoritative state.
- Private Studio draft joining and creator-key handling.
- Manual reconnect controls and configurable retry settings.
- Wedge/ramp mesh rendering (currently shown as a box placeholder).
- Packaged tester release and live end-to-end multiplayer verification.

The current networking milestone connects to the real backend protocol, but it
does not yet make the native client feature-complete or anti-cheat protected.
The server currently accepts client-reported movement positions. See
[the networking milestone](docs/WEBSOCKET_MULTIPLAYER.md), the
[renderer/map-loading milestone](docs/RENDERER_AND_MAP_LOADING.md), and the
[migration plan](docs/PORTING_PLAN.md).

### Connecting to a room

```powershell
blockyard-windows.exe --endpoint "wss://your-host/ws?world=starter-yard" --name "Builder"
```

Without `--endpoint`, the client runs offline. Local `ws://` endpoints require
the explicit `--allow-insecure-localhost` option.
