# Native renderer and map-loading milestone

## What this milestone adds

- A native C++20 graphics path using raylib 5.5.
- A typed Blockyard map representation.
- JSON loading with nlohmann/json 3.11.3.
- Validation for the current Blockyard v1 map format.
- A starter map at `assets/maps/starter.json`.
- A 3D camera, ground plane, grid, cube parts and cylinder parts.
- FPS and map-part count overlays.
- A command-line map path override; if loading fails, the client reports the error and uses the built-in starter map.

## Map compatibility

The loader follows the current Blockyard map schema from `map-data.js`. It
supports block, lava, spawn, checkpoint, coin, jump, teleport and finish parts.
It validates map bounds and part counts before rendering. Optional map scripts
are deliberately not executed by this client; BlockScript remains a separate,
server-side feature.

## Current limitations

- Wedge parts currently render as cube placeholders; the sloped mesh is a follow-up.
- The first renderer uses orbit-camera controls for inspection, not a first-person player camera.
- The player is not yet drawn or simulated in this renderer.
- This milestone loads local JSON files. Fetching authenticated maps from the Blockyard API is a later networking milestone.
- The app falls back to a built-in map if the requested JSON file is missing or invalid.

## Build

Use Visual Studio 2022 x64. CMake downloads raylib and nlohmann/json at
configure time, so the first configure requires network access.

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
.\build\Release\blockyard-windows.exe
```

Pass a map file as the first argument to load a different map:

```powershell
.\build\Release\blockyard-windows.exe C:\path\to\map.json
```

This is a renderer/map-viewer milestone, not a playable multiplayer build.
