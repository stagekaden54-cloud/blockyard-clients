# Blockyard Clients

Native client development for Blockyard.

## Windows client

The Windows client is being developed as a native C++20 application. It uses
CMake and Visual Studio 2022 x64 rather than the historical Visual Studio 2012
build environment from the legacy Windows client source.

### Current status

- Native Win32 application shell: implemented.
- CMake and Visual Studio 2022 preset: implemented.
- Windows GitHub Actions build: configured.
- Blockyard networking, rendering and gameplay: not implemented yet.
- First CI build: pending.

### Build

Requirements: Windows 10/11, Visual Studio 2022 with the Desktop development
with C++ workload, and CMake 3.25 or newer.

```powershell
cmake --preset windows-msvc-x64
cmake --build --preset windows-msvc-x64-release
```

See the migration plan in docs/PORTING_PLAN.md for architecture, source audit
and implementation milestones.

## Legacy source

The historical Windows client is being treated as a reference for selective
porting. Its original project files are not part of this initial clean build
because they depend on an obsolete toolchain and a large collection of
historical third-party libraries.
