# Blockyard Windows client migration plan

## Goal

Create a native Windows client for Blockyard using modern C++ and the existing
Blockyard web service and multiplayer map-host protocol.

The legacy 2016 Windows client is a source of implementation references and
candidate components. It is not the target architecture as-is.

## Current baseline

The first milestone in this branch is a small native Win32 application shell
built with CMake and C++20. It intentionally has no dependency on the old
Roblox build environment.

The legacy WindowsClient/WindowsClient.vcxproj currently specifies:

- Win32 (x86) configurations only.
- Visual Studio toolset v110.
- Legacy Windows version macros.
- Boost 1.56 include and library paths.
- SDL 2-era paths and libraries.
- FMOD, TBB, OpenSSL, curl, zlib, DirectShow and other historical dependencies.
- Pre-build and post-build steps that expect old script conversion, shader,
  and VM-protection tools.

Those settings cannot be treated as a current Visual Studio 2022 build recipe.
The old project also references Roblox-specific application, data-model,
reflection, scripting, asset, and networking systems.

## Migration rules

1. Keep the original legacy project intact on its own branch/repository history.
2. Port only components whose purpose and dependencies are understood.
3. Do not carry over Roblox branding, endpoints, credentials, proprietary
   services, or platform assumptions into Blockyard.
4. Replace Roblox-specific runtime and account integration with Blockyard APIs.
5. Keep multiplayer movement server-authoritative.
6. Add automated build checks before adding gameplay complexity.
7. Record provenance and applicable licenses for every reused component.

## Target modules

| Module | Responsibility | Initial direction |
| --- | --- | --- |
| Application | Process lifetime and window | Win32 shell |
| Renderer | 3D scene and presentation | Evaluate D3D11 and existing engine concepts |
| Networking | HTTPS and WebSocket transport | Windows networking API or a maintained library |
| Protocol | Blockyard message types | Explicit typed C++ structures |
| Authentication | Blockyard sign-in/session | Short-lived client credential; avoid embedding secrets |
| Game | Map, player, camera and prediction | Port Blockyard rules and tested physics |
| Input | Keyboard, mouse and controller | Windows input abstraction |
| UI | Login, game browser and settings | Native UI layer, chosen after renderer review |
| Diagnostics | Logs, crash reports and FPS | Structured local diagnostics |

## Blockyard multiplayer integration

The current Blockyard map host exposes a WebSocket endpoint at /ws/map/:id.
The existing browser client authenticates using the site's session cookie. The
client sends bounded input messages containing a sequence number, horizontal
direction and jump state; the server advances authoritative fixed-step physics
and broadcasts room state.

A native client must not assume that a browser cookie is the best long-term
authentication contract. Before implementing sign-in, add or define a
short-lived native-client credential exchange on the Blockyard server. Do not
hard-code API keys or copy browser session secrets into the executable.

The initial protocol adapter should cover, at minimum:

- Connection and authenticated join.
- Welcome/map metadata.
- Player input with monotonically increasing sequence numbers.
- Authoritative snapshots and correction.
- Chat, reset, leave and disconnect.
- Server-side errors and reconnect behavior.

## Milestones

### M0 — Build foundation

- [x] Add a CMake project targeting Windows x64.
- [x] Add a minimal native Win32 application.
- [x] Add a Visual Studio 2022 configure preset.
- [x] Add a Windows CI build workflow.
- [x] Confirm the first GitHub Actions build passes (Windows MSVC x64 and portable physics jobs succeeded).
- [x] Port Blockyard player movement and collision rules into a portable C++ game module.
- [x] Add tests for spawning, ground collision, movement, coin collection, lava respawn, jumping, checkpoints, teleporters and finishing.

### M1 — Dependency and source audit

- [ ] Inventory the legacy Windows client translation units.
- [ ] Map each candidate component to its dependency tree.
- [ ] Identify components that are safe and useful to port.
- [ ] Record components to replace or leave behind.

### M2 — Blockyard platform layer

- [ ] Add logging, configuration and error reporting.
- [ ] Add HTTPS and WebSocket transport.
- [ ] Define native authentication handoff.
- [ ] Add typed protocol messages and unit tests.

### M3 — First playable vertical slice

- [ ] Load a Blockyard map.
- [ ] Render the map and local player.
- [ ] Send input to the authoritative map host.
- [ ] Display remote players and reconcile snapshots.

### M4 — Tester build

- [ ] Add launcher and settings.
- [ ] Package a signed or clearly identified test build.
- [ ] Collect FPS, frame-time, memory, crash and compatibility reports.
- [ ] Fix high-priority issues before expanding features.

## Build locally

Requirements: Windows 10/11, Visual Studio 2022 with the Desktop development
with C++ workload, and CMake 3.25 or newer.

```powershell
cmake --preset windows-msvc-x64
cmake --build --preset windows-msvc-x64-release
```

The executable is an early application shell, not yet a playable Blockyard
client. CI must pass before this milestone is considered verified.
