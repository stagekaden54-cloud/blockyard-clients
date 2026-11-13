# Legacy Windows client source audit

Repository reviewed: stagekaden54-cloud/roblox-master-2016
Project reviewed: WindowsClient/WindowsClient.vcxproj
Target: a native Blockyard Windows client

## Findings from the actual source files

### WindowsClient/main.cpp

The entry point is a conventional Win32 message-loop application. It:

- Registers a window class and creates the main HWND.
- Dispatches keyboard, mouse, resize, activation and focus messages.
- Creates and initializes the legacy RBX::Application object.
- Loads Roblox client settings and parses Roblox-specific command-line arguments.
- Starts a keep-alive timer and performs application shutdown.

The window registration, message dispatch and lifetime pattern are generic Windows
programming concepts. The RBX::Application initialization, client settings,
security hooks and shutdown behavior are not Blockyard components. The new
Blockyard application shell reimplements the generic Win32 lifecycle without
depending on those legacy classes.

### WindowsClient/Application.h and Application.cpp

The application class is tightly coupled to the original game runtime. Its
implementation includes or coordinates Roblox-specific systems such as:

- The Roblox data model, Game, Workspace and content provider.
- Roblox authentication and service integrations.
- Core scripts, Lua VM, reflection metadata and XML serialization.
- Roblox telemetry, analytics, machine identifiers and upload/reporting.
- Registry settings, patching, hooks and legacy security components.
- The old View, RenderJob, web view and document layers.

This class is not a suitable Blockyard application layer. Reusing it wholesale
would preserve many dependencies and service assumptions that Blockyard does
not need.

### WindowsClient/UserInput.cpp

This file is not a standalone keyboard/mouse module. It depends on Roblox
UserInputService, Workspace, Humanoid, camera/game state, G3D math types,
render settings and Roblox synchronization primitives. Its behavior should be
studied selectively, but Blockyard input should be implemented against a
small platform-neutral input interface.

### WindowsClient/RenderJob.cpp and View.cpp

These files are bound to the legacy render scheduler, GfxBase, ViewBase,
FunctionMarshaller, Roblox DataModel, render settings, Boost smart pointers,
telemetry and other engine internals. They are not drop-in modern renderer
modules. Their frame scheduling and window-resize behavior can inform the new
design, but the renderer should be selected and implemented independently.

## Reuse decision

| Area | Decision |
| --- | --- |
| Win32 window creation and message-loop patterns | Reimplement cleanly; concept is reusable |
| Keyboard/mouse event handling | Use as reference, not a direct port |
| Roblox Application class | Replace |
| Roblox DataModel and Lua runtime | Do not carry into Blockyard |
| Roblox renderer and View classes | Audit only; not drop-in compatible |
| Roblox account, telemetry and service code | Replace with Blockyard-owned services |
| Generic algorithms with isolated dependencies | Evaluate individually before porting |

## Why the first branch is a clean shell

The old project file is tied to Visual Studio toolset v110 and Win32 x86. It
references Boost 1.56, SDL-era libraries, FMOD, TBB, old OpenSSL/curl/zlib,
DirectShow and custom pre/post-build tools. A global toolset upgrade would
expose a large chain of compatibility and missing-dependency problems.

The new branch therefore starts with an independent C++20/CMake x64 shell.
This does not discard the legacy source: it creates a stable target into which
small, understood components can be migrated without dragging the entire old
runtime into Blockyard.

## Next source-level work

1. Inventory the legacy project file's source and library references.
2. Identify any genuinely generic, self-contained components worth porting.
3. Translate Blockyard's own tested map and player physics into a native module.
4. Add a typed protocol client for the existing Blockyard map-host messages.
5. Keep the server authoritative and test the native client against the existing
   backend before building out the full UI.
