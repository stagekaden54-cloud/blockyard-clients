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
- Native WebSocket transport foundation using IXWebSocket 11.4.6.
- Typed Blockyard server-message parsing and input/chat/reset serialization.
- Background WebSocket callbacks bridged to the game thread through a bounded
  event queue.

### Still to implement

- Native login/session acquisition and authenticated map download.
- Live server-authoritative movement reconciliation and remote-player interpolation.
- Native game browser, chat and settings UI.
- Wedge/ramp mesh rendering (currently shown as a box placeholder).
- Packaged tester release and live end-to-end multiplayer verification.

The networking foundation is transport and protocol infrastructure, not a
claim that online multiplayer is already playable. See
[the networking milestone](docs/WEBSOCKET_MULTIPLAYER.md), the
[renderer/map-loading milestone](docs/RENDERER_AND_MAP_LOADING.md), and the
[migration plan](docs/PORTING_PLAN.md).
