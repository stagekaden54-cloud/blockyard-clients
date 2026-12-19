cmake_minimum_required(VERSION 3.25)

project(BlockyardClients
    VERSION 0.3.0
    DESCRIPTION "Shared native client foundation for Blockyard"
    LANGUAGES C CXX
)

include(FetchContent)

option(BUILD_NATIVE_RENDERER "Build the native raylib renderer and Windows app" ${WIN32})
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

FetchContent_Declare(
    nlohmann_json
    URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

# The current IXWebSocket adapter is used by desktop builds. Android provides
# its own Transport adapter, so the NDK build must not fetch or link OpenSSL /
# IXWebSocket merely to compile the shared runtime.
if(NOT ANDROID)
    find_package(OpenSSL REQUIRED)
    find_package(Threads REQUIRED)

    set(USE_TLS ON CACHE BOOL "" FORCE)
    set(USE_OPEN_SSL ON CACHE BOOL "" FORCE)
    set(USE_MBED_TLS OFF CACHE BOOL "" FORCE)
    set(USE_ZLIB OFF CACHE BOOL "" FORCE)
    set(IXWEBSOCKET_INSTALL OFF CACHE BOOL "" FORCE)

    FetchContent_Declare(
        ixwebsocket
        URL https://github.com/machinezone/IXWebSocket/archive/refs/tags/v11.4.6.tar.gz
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
endif()

# raylib/GLFW is only needed for the native Windows renderer in this milestone.
if(WIN32 AND BUILD_NATIVE_RENDERER)
    FetchContent_Declare(
        raylib
        URL https://github.com/raysan5/raylib/archive/refs/tags/5.5.tar.gz
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    FetchContent_MakeAvailable(raylib nlohmann_json)
else()
    FetchContent_MakeAvailable(nlohmann_json)
endif()

if(NOT ANDROID)
    FetchContent_MakeAvailable(ixwebsocket)
endif()

# Platform-independent gameplay, map, protocol, and session modules.
add_library(blockyard-game STATIC
    src/game/physics.cpp
)
target_include_directories(blockyard-game PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_features(blockyard-game PUBLIC cxx_std_20)

add_library(blockyard-map STATIC
    src/map.cpp
)
target_include_directories(blockyard-map PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_features(blockyard-map PUBLIC cxx_std_20)
target_link_libraries(blockyard-map PUBLIC nlohmann_json::nlohmann_json)

add_library(blockyard-protocol STATIC
    src/network/protocol.cpp
)
target_include_directories(blockyard-protocol PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_features(blockyard-protocol PUBLIC cxx_std_20)
target_link_libraries(blockyard-protocol PUBLIC nlohmann_json::nlohmann_json)

add_library(blockyard-runtime STATIC
    src/session.cpp
)
target_include_directories(blockyard-runtime PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_features(blockyard-runtime PUBLIC cxx_std_20)
target_link_libraries(blockyard-runtime
    PUBLIC blockyard-game blockyard-map blockyard-protocol
)

set(BLOCKYARD_COMPILE_TARGETS
    blockyard-game
    blockyard-map
    blockyard-protocol
    blockyard-runtime
)

# IXWebSocket is a desktop transport adapter, not a dependency of the shared
# gameplay/session runtime. Android can supply a different Transport adapter.
if(NOT ANDROID)
    add_library(blockyard-network STATIC
        src/network/client.cpp
    )
    target_include_directories(blockyard-network PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_compile_features(blockyard-network PUBLIC cxx_std_20)
    target_link_libraries(blockyard-network
        PUBLIC blockyard-protocol ixwebsocket::ixwebsocket Threads::Threads
    )
    list(APPEND BLOCKYARD_COMPILE_TARGETS blockyard-network)
endif()

if(WIN32 AND BUILD_NATIVE_RENDERER)
    add_library(blockyard-renderer STATIC
        src/renderer.cpp
    )
    target_include_directories(blockyard-renderer PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_compile_features(blockyard-renderer PUBLIC cxx_std_20)
    target_link_libraries(blockyard-renderer PUBLIC raylib blockyard-map)

    add_executable(blockyard-windows src/main.cpp)
    target_compile_features(blockyard-windows PRIVATE cxx_std_20)
    target_compile_definitions(blockyard-windows PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_link_libraries(blockyard-windows PRIVATE
        blockyard-runtime blockyard-renderer blockyard-network raylib
    )
else()
    message(STATUS "Native renderer disabled: building portable Blockyard modules and tests only.")
endif()

# Android's Kotlin application loads this JNI bridge. It links the same
# platform-independent runtime as the Windows application. Networking and
# rendering stay in the Android shell; this target only adapts the session.
if(ANDROID)
    add_library(blockyard-android-core SHARED
        android/app/src/main/cpp/jni_bridge.cpp
    )
    target_compile_features(blockyard-android-core PRIVATE cxx_std_20)
    target_compile_definitions(blockyard-android-core PRIVATE
        BLOCKYARD_VERSION="${PROJECT_VERSION}"
    )
    target_link_libraries(blockyard-android-core PRIVATE blockyard-runtime)
    list(APPEND BLOCKYARD_COMPILE_TARGETS blockyard-android-core)
endif()

if(MSVC)
    foreach(target IN LISTS BLOCKYARD_COMPILE_TARGETS)
        target_compile_options(${target} PRIVATE /W4 /permissive- /Zc:__cplusplus)
    endforeach()
    if(TARGET blockyard-renderer)
        target_compile_options(blockyard-renderer PRIVATE /W4 /permissive- /Zc:__cplusplus)
    endif()
    if(TARGET blockyard-windows)
        target_compile_options(blockyard-windows PRIVATE /W4 /permissive- /Zc:__cplusplus /EHsc)
    endif()
else()
    foreach(target IN LISTS BLOCKYARD_COMPILE_TARGETS)
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endforeach()
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(blockyard-physics-tests tests/physics_tests.cpp)
    target_link_libraries(blockyard-physics-tests PRIVATE blockyard-game)
    target_compile_features(blockyard-physics-tests PRIVATE cxx_std_20)
    add_test(NAME blockyard-physics COMMAND blockyard-physics-tests)

    add_executable(blockyard-player-identity-tests tests/player_identity_tests.cpp)
    target_include_directories(blockyard-player-identity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_compile_features(blockyard-player-identity-tests PRIVATE cxx_std_20)
    add_test(NAME blockyard-player-identity COMMAND blockyard-player-identity-tests)

    add_executable(blockyard-platform-identity-tests tests/platform_identity_tests.cpp)
    target_include_directories(blockyard-platform-identity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_compile_features(blockyard-platform-identity-tests PRIVATE cxx_std_20)
    add_test(NAME blockyard-platform-identity COMMAND blockyard-platform-identity-tests)

    add_executable(blockyard-gamepad-input-tests tests/gamepad_input_tests.cpp)
    target_include_directories(blockyard-gamepad-input-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_compile_features(blockyard-gamepad-input-tests PRIVATE cxx_std_20)
    add_test(NAME blockyard-gamepad-input COMMAND blockyard-gamepad-input-tests)

    add_executable(blockyard-camera-collision-tests tests/camera_collision_tests.cpp)
    target_include_directories(blockyard-camera-collision-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_compile_features(blockyard-camera-collision-tests PRIVATE cxx_std_20)
    add_test(NAME blockyard-camera-collision COMMAND blockyard-camera-collision-tests)

    add_executable(blockyard-play-snapshot-tests tests/play_snapshot_tests.cpp)
    target_include_directories(blockyard-play-snapshot-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_compile_features(blockyard-play-snapshot-tests PRIVATE cxx_std_20)
    add_test(NAME blockyard-play-snapshot COMMAND blockyard-play-snapshot-tests)

    add_executable(blockyard-map-tests tests/map_tests.cpp)
    target_link_libraries(blockyard-map-tests PRIVATE blockyard-map)
    target_compile_features(blockyard-map-tests PRIVATE cxx_std_20)
    add_test(NAME blockyard-map-loader COMMAND blockyard-map-tests)
    set_tests_properties(blockyard-map-loader PROPERTIES
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    )

    add_executable(blockyard-network-protocol-tests tests/network_protocol_tests.cpp)
    target_link_libraries(blockyard-network-protocol-tests PRIVATE blockyard-protocol)
    target_compile_features(blockyard-network-protocol-tests PRIVATE cxx_std_20)
    add_test(NAME blockyard-network-protocol COMMAND blockyard-network-protocol-tests)

    if(TARGET blockyard-network)
        add_executable(blockyard-network-client-tests tests/network_client_tests.cpp)
        target_link_libraries(blockyard-network-client-tests PRIVATE blockyard-network)
        target_compile_features(blockyard-network-client-tests PRIVATE cxx_std_20)
        add_test(NAME blockyard-network-client COMMAND blockyard-network-client-tests)
    endif()

    add_executable(blockyard-session-tests tests/session_tests.cpp)
    target_link_libraries(blockyard-session-tests PRIVATE blockyard-runtime)
    target_compile_features(blockyard-session-tests PRIVATE cxx_std_20)
    add_test(NAME blockyard-session COMMAND blockyard-session-tests)
endif()
