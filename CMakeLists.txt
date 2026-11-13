cmake_minimum_required(VERSION 3.25)

project(BlockyardWindowsClient
    VERSION 0.1.0
    DESCRIPTION "Native Windows client for Blockyard"
    LANGUAGES CXX
)

add_library(blockyard-game STATIC
    src/game/physics.cpp
)

target_include_directories(blockyard-game
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_features(blockyard-game PUBLIC cxx_std_20)

if(MSVC)
    target_compile_options(blockyard-game PRIVATE /W4 /permissive- /Zc:__cplusplus)
else()
    target_compile_options(blockyard-game PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(WIN32)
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
else()
    message(STATUS "Skipping the Win32 shell; building portable game modules and tests.")
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(blockyard-physics-tests
        tests/physics_tests.cpp
    )
    target_link_libraries(blockyard-physics-tests PRIVATE blockyard-game)
    target_compile_features(blockyard-physics-tests PRIVATE cxx_std_20)

    if(MSVC)
        target_compile_options(blockyard-physics-tests PRIVATE /W4 /permissive-)
    else()
        target_compile_options(blockyard-physics-tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    add_test(NAME blockyard-physics COMMAND blockyard-physics-tests)
endif()
