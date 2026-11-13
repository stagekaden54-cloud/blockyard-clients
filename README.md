# Blockyard Clients

Native client development for Blockyard.

## Windows client

The Windows client is a native C++20 application. It uses CMake and Visual
Studio 2022 x64. The legacy 2016 Windows client is being used as a selective
porting reference; its historical project file is not used as the modern build
system.

### Implemented in the current development branch

- Native Windows application using raylib 5.5.
- CMake-based dependency and build configuration.
- Blockyard v1 JSON map loader with input validation.
- Native 3D map rendering for boxes and cylinders.
- Local player avatar, third-person follow camera, WASD movement and jumping.
- Reuse of the portable C++ collision and gameplay simulation.
- Local coins, checkpoints, jump pads, teleport pads, finish blocks and respawn
  behavior supported by the physics module.
- Starter map and FPS/player diagnostics.

### Not implemented yet

- Wedge/ramp mesh rendering (currently shown as a box placeholder).
- Online login, authenticated map download and WebSocket multiplayer.
- Remote player interpolation and synchronized roster.
- Native game browser, chat and settings UI.
- Packaged tester release.

The current milestone is offline/local gameplay only. It does not yet connect to
the live Blockyard website backend. See
[renderer and map-loading milestone](docs/RENDERER_AND_MAP_LOADING.md) for build
instructions and [the migration plan](docs/PORTING_PLAN.md) for the wider roadmap.
