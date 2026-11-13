#include "blockyard/map.hpp"
#include "blockyard/renderer.hpp"

#include <raylib.h>

#include <exception>
#include <iostream>
#include <string>

int main(int argc, char** argv) {
    std::string mapPath = "assets/maps/starter.json";
    if (argc > 1 && argv[1] != nullptr) mapPath = argv[1];

    blockyard::BlockyardMap map;
    try {
        map = blockyard::loadMapFromJson(mapPath);
    } catch (const std::exception& error) {
        std::cerr << "Map load warning: " << error.what()
                  << "\nFalling back to the built-in starter map.\n";
        map = blockyard::makeStarterMap();
    }

    SetConfigFlags(FLAG_VSYNC_HINT | FLAG_MSAA_4X_HINT);
    InitWindow(1280, 800, "Blockyard Windows - Native C++ Client");
    if (!IsWindowReady()) {
        std::cerr << "Could not initialize the Blockyard window.\n";
        return 1;
    }
    SetTargetFPS(144);
    SetExitKey(KEY_NULL);

    int exitCode = 0;
    try {
        blockyard::Renderer renderer;
        while (!WindowShouldClose()) {
            renderer.draw(map, GetFrameTime());
        }
    } catch (const std::exception& error) {
        std::cerr << "Renderer error: " << error.what() << '\n';
        exitCode = 1;
    }

    CloseWindow();
    return exitCode;
}
