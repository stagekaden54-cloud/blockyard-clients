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

## Windows client

The Windows client is a native C++20 application using raylib 5.5, CMake, and
Visual Studio 2022 x64. The legacy 2016 Windows client is a selective porting
reference; its historical project file is not the modern build system.

Implemented Windows capabilities include map loading/rendering, including
wedge and cylinder parts, local movement and collision, checkpoints and
gameplay blocks, WebSocket room joining, remote-player synchronization, chat,
and automatic connection recovery. See [the networking milestone](docs/WEBSOCKET_MULTIPLAYER.md) and
[the renderer/map-loading milestone](docs/RENDERER_AND_MAP_LOADING.md).

## Android client

The Android project lives in `android/` and uses Kotlin for the application
shell with the Android NDK/CMake to build and load the shared C++ runtime.

Implemented Android capabilities include OpenGL ES map and avatar rendering,
including wedge and cylinder parts, touch movement and jump, an orbit camera,
OkHttp WebSocket rooms, a gameplay HUD, and chat. The connect form hides once
a room connection starts. Typing in chat blocks movement. Release signing and
account sign-in are still separate milestones.

### Build locally

Requirements: Android Studio or Android SDK, JDK 17, Gradle 8.9, Android NDK
27.2.12479018, and CMake 3.31.6.

From the repository root:

```bash
cd android
gradle --no-daemon :app:assembleDebug
```

The debug APK is generated under
`android/app/build/outputs/apk/debug/app-debug.apk`.

See [the Android foundation notes](docs/ANDROID_CLIENT.md) for the platform
boundary and next milestones.
