# Android Client Foundation

## A2 scope

A2 creates the native Android application shell and proves that a Kotlin
Activity can load a JNI shared library built from the same C++ runtime used by
the Windows client.

The application module is under `android/app`. Kotlin owns Android activity
lifecycle and presentation of the current diagnostic status. The JNI bridge
lives in `android/app/src/main/cpp/jni_bridge.cpp` and links
`blockyard-runtime`.

## Build architecture

- Gradle 8.9 orchestrates the Android application build.
- Android Gradle Plugin 8.7.3 configures SDK and NDK integration.
- JDK 17 is used by Gradle.
- Android NDK 27.2.12479018 and CMake 3.31.6 compile the native code.
- Initial ABIs are `arm64-v8a` (physical Android devices) and `x86_64`
  (emulators).
- The root CMake project builds the platform-independent game, map, protocol,
  and session targets, then links them into `libblockyard-android-core.so`.
- Desktop IXWebSocket/OpenSSL and raylib targets are excluded from Android.

The JNI smoke test creates a temporary offline transport and a
`GameSession`, advances one neutral simulation frame, and reports runtime
version, starter-map part count, and session status to the Activity. This
verifies more than library loading: it exercises construction and one update
of the shared session.

## Current boundaries

A2 does not implement a renderer, touch controls, Android networking, or
multiplayer room joining. The offline transport is a test adapter only and
must not be mistaken for a production network implementation.

## Next milestones

- A3: Android WebSocket transport implementing `network::Transport`.
- A4: touch joystick, jump/action controls, and UI input focus handling.
- A5: Android rendering integration using the shared map and player state.
- A6: APK packaging, device compatibility testing, performance profiling,
  and release signing.
