cmake_minimum_required(VERSION 3.25)

project(BlockyardWindowsClient
    VERSION 0.1.0
    DESCRIPTION "Native Windows client for Blockyard"
    LANGUAGES CXX
)

if(NOT WIN32)
    message(FATAL_ERROR "The Blockyard Windows client currently targets Windows only.")
endif()

add_executable(blockyard-windows WIN32
    src/main.cpp
    src/application.cpp
)

target_include_directories(blockyard-windows
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_features(blockyard-windows PRIVATE cxx_std_20)

target_compile_definitions(blockyard-windows
    PRIVATE
        UNICODE
        _UNICODE
        WIN32_LEAN_AND_MEAN
        NOMINMAX
)

if(MSVC)
    target_compile_options(blockyard-windows PRIVATE
        /W4
        /permissive-
        /Zc:__cplusplus
        /EHsc
    )
else()
    target_compile_options(blockyard-windows PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )
endif()

target_link_libraries(blockyard-windows
    PRIVATE
        user32
        gdi32
)
