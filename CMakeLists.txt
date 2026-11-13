cmake_minimum_required(VERSION 3.25)

project(BlockyardWindowsClient
    VERSION 0.2.1
    DESCRIPTION "Native Windows client for Blockyard"
    LANGUAGES C CXX
)

include(FetchContent)

option(BUILD_NATIVE_RENDERER "Build the graphical raylib client (Windows only)" ${WIN32})
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)

# The map and physics libraries are portable and are tested on Linux as well
# as Windows. raylib/GLFW is only needed for the actual Windows desktop client.
if(WIN32 AND BUILD_NATIVE_RENDERER)
    set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
        raylib
        URL https://github.com/raysan5/raylib/archive/refs/tags/5.5.tar.gz
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
endif()

FetchContent_Declare(
    nlohmann_json
    URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

if(WIN32 AND BUILD_NATIVE_RENDERER)
    FetchContent_MakeAvailable(raylib nlohmann_json)
else()
    FetchContent_MakeAvailable(nlohmann_json)
endif()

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
    target_link_libraries(blockyard-windows PRIVATE blockyard-game blockyard-map blockyard-renderer raylib)
else()
    message(STATUS "Native renderer disabled: building portable Blockyard modules and tests only.")
endif()

if(MSVC)
    foreach(target blockyard-game blockyard-map)
        target_compile_options(${target} PRIVATE /W4 /permissive- /Zc:__cplusplus)
    endforeach()
    if(TARGET blockyard-renderer)
        target_compile_options(blockyard-renderer PRIVATE /W4 /permissive- /Zc:__cplusplus)
    endif()
    if(TARGET blockyard-windows)
        target_compile_options(blockyard-windows PRIVATE /W4 /permissive- /Zc:__cplusplus /EHsc)
    endif()
else()
    foreach(target blockyard-game blockyard-map)
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endforeach()
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(blockyard-physics-tests tests/physics_tests.cpp)
    target_link_libraries(blockyard-physics-tests PRIVATE blockyard-game)
    target_compile_features(blockyard-physics-tests PRIVATE cxx_std_20)
    add_test(NAME blockyard-physics COMMAND blockyard-physics-tests)

    add_executable(blockyard-map-tests tests/map_tests.cpp)
    target_link_libraries(blockyard-map-tests PRIVATE blockyard-map)
    target_compile_features(blockyard-map-tests PRIVATE cxx_std_20)
    add_test(NAME blockyard-map-loader COMMAND blockyard-map-tests)
    set_tests_properties(blockyard-map-loader PROPERTIES
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    )
endif()
