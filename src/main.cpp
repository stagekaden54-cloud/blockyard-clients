#include "blockyard/game/physics.hpp"
#include "blockyard/map.hpp"
#include "blockyard/renderer.hpp"

#include <raylib.h>

#include <algorithm>
#include <exception>
#include <iostream>
#include <string>
#include <vector>

namespace {

[[nodiscard]] blockyard::game::MapPart toPhysicsPart(const blockyard::MapPart& source) {
    using blockyard::game::MapPart;
    using blockyard::game::PartKind;
    using blockyard::game::PartShape;

    MapPart part;
    if (source.kind == "lava") part.kind = PartKind::Lava;
    else if (source.kind == "spawn") part.kind = PartKind::Spawn;
    else if (source.kind == "checkpoint") part.kind = PartKind::Checkpoint;
    else if (source.kind == "coin") part.kind = PartKind::Coin;
    else if (source.kind == "jump") part.kind = PartKind::Jump;
    else if (source.kind == "teleport") part.kind = PartKind::Teleport;
    else if (source.kind == "finish") part.kind = PartKind::Finish;
    else part.kind = PartKind::Block;

    if (source.shape == "wedge") part.shape = PartShape::Wedge;
    else if (source.shape == "cyl") part.shape = PartShape::Cylinder;
    else part.shape = PartShape::Box;

    part.x = source.x;
    part.y = source.y;
    part.z = source.z;
    part.width = source.width;
    part.height = source.height;
    part.depth = source.depth;
    part.rotationDegrees = source.rotationDegrees;
    return part;
}

} // namespace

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

    std::vector<blockyard::game::MapPart> physicsParts;
    physicsParts.reserve(map.parts.size());
    for (const auto& part : map.parts) physicsParts.push_back(toPhysicsPart(part));

    const blockyard::game::World world = blockyard::game::buildWorld(physicsParts);
    blockyard::game::Player player = blockyard::game::createPlayer(world);

    SetConfigFlags(FLAG_VSYNC_HINT | FLAG_MSAA_4X_HINT);
    InitWindow(1280, 800, "Blockyard Windows - Native C++ Client");
    if (!IsWindowReady()) {
        std::cerr << "Could not initialize the Blockyard window.\n";
        return 1;
    }
    SetTargetFPS(60);
    SetExitKey(KEY_NULL);

    int exitCode = 0;
    try {
        blockyard::Renderer renderer;
        constexpr double fixedStep = 1.0 / 60.0;
        double accumulator = 0.0;
        bool jumpPending = false;

        while (!WindowShouldClose()) {
            const float frameTime = std::min(GetFrameTime(), 0.1F);
            accumulator += static_cast<double>(frameTime);

            blockyard::game::Input input;
            input.directionX = (IsKeyDown(KEY_D) ? 1.0 : 0.0) -
                               (IsKeyDown(KEY_A) ? 1.0 : 0.0);
            input.directionZ = (IsKeyDown(KEY_W) ? 1.0 : 0.0) -
                               (IsKeyDown(KEY_S) ? 1.0 : 0.0);
            jumpPending = jumpPending || IsKeyPressed(KEY_SPACE);

            while (accumulator >= fixedStep) {
                input.jump = jumpPending;
                (void)blockyard::game::stepPlayer(player, world, input, fixedStep);
                jumpPending = false;
                accumulator -= fixedStep;
            }

            renderer.draw(map, player, frameTime);
        }
    } catch (const std::exception& error) {
        std::cerr << "Renderer error: " << error.what() << '\n';
        exitCode = 1;
    }

    CloseWindow();
    return exitCode;
}
