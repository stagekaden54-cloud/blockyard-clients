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
- 3D scene with ground plane, grid, boxes and cylinders.
- Starter map and FPS/map-part diagnostics.
- Existing portable Blockyard physics module and tests.

### Not implemented yet

- Wedge/ramp mesh rendering (currently shown as a box placeholder).
- First-person player camera and visible player.
- Authenticated map download and WebSocket multiplayer.
- Native login, game browser, chat and settings UI.
- Packaged tester release.

See [renderer and map-loading milestone](docs/RENDERER_AND_MAP_LOADING.md)
for build instructions and limitations, and [the migration plan](docs/PORTING_PLAN.md)
for the wider roadmap.
