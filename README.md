# Blockyard Clients

Native client development for Blockyard.

## Windows client

The Windows client is being developed as a native C++20 application. It uses
CMake and Visual Studio 2022 x64 rather than the historical Visual Studio 2012
build environment from the legacy Windows client source.

### Current status

- Native Win32 application shell: implemented.
- CMake and Visual Studio 2022 preset: implemented.
- Portable Blockyard player physics: ported from the current Blockyard engine.
- Physics tests: passing locally on GCC 14.2 / C++20.
- Windows MSVC build workflow: configured; GitHub Actions result not yet verified.
- Native rendering, authentication, networking and playable multiplayer: not implemented yet.

### Build

Requirements: Windows 10/11, Visual Studio 2022 with the Desktop development
with C++ workload, and CMake 3.25 or newer.

```powershell
cmake --preset windows-msvc-x64
cmake --build --preset windows-msvc-x64-release
ctest --test-dir out/build/windows-msvc-x64 -C Release --output-on-failure
```

For portable physics tests on any C++20 platform:

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

See docs/PORTING_PLAN.md and docs/LEGACY_WINDOWS_AUDIT.md for the architecture,
source audit and implementation milestones.

## Legacy source

The historical Windows client is being treated as a reference for selective
porting. Its original project files are not part of this initial clean build
because they depend on an obsolete toolchain and a large collection of
historical third-party libraries.
