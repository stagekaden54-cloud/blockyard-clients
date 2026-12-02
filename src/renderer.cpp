#include "blockyard/renderer.hpp"

#include <raymath.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string>

namespace blockyard {
namespace {

[[nodiscard]] Color parseColor(const std::string& value) {
    if (value.size() != 7 || value.front() != '#') return BLUE;
    for (std::size_t index = 1; index < value.size(); ++index) {
        if (!std::isxdigit(static_cast<unsigned char>(value[index]))) return BLUE;
    }
    const auto channel = [&value](std::size_t offset) {
        return static_cast<unsigned char>(std::stoul(value.substr(offset, 2), nullptr, 16));
    };
    return Color{channel(1), channel(3), channel(5), 255};
}

void drawAvatar(const Model& cube, const game::Player& player) {
    const Vector3 axis{0.0F, 1.0F, 0.0F};
    const float yawDegrees = static_cast<float>(player.yaw * 57.2957795131);
    const float feetY = static_cast<float>(player.y);

    const auto piece = [&](float x, float y, float z, float width, float height,
                           float depth, Color tint) {
        const Vector3 position{
            static_cast<float>(player.x) + x,
            feetY + y,
            static_cast<float>(player.z) + z
        };
        DrawModelEx(cube, position, axis, yawDegrees,
                    Vector3{width, height, depth}, tint);
    };

    piece(-0.5F, 1.0F, 0.0F, 1.0F, 2.0F, 1.0F, Color{54, 105, 190, 255});
    piece( 0.5F, 1.0F, 0.0F, 1.0F, 2.0F, 1.0F, Color{54, 105, 190, 255});
    piece(0.0F, 3.0F, 0.0F, 2.0F, 2.0F, 1.0F, Color{42, 116, 214, 255});
    piece(-1.5F, 3.0F, 0.0F, 1.0F, 2.0F, 1.0F, GOLD);
    piece( 1.5F, 3.0F, 0.0F, 1.0F, 2.0F, 1.0F, GOLD);
    piece(0.0F, 4.5F, 0.0F, 1.5F, 1.5F, 1.5F, Color{235, 190, 137, 255});
}

void drawRemoteAvatar(const Model& cube, const RemotePlayer& player) {
    const Vector3 axis{0.0F, 1.0F, 0.0F};
    const float yawDegrees = static_cast<float>(player.rotationY * 57.2957795131);
    const Color body = parseColor(player.color);
    const Vector3 feet{
        static_cast<float>(player.x),
        static_cast<float>(player.y),
        static_cast<float>(player.z)
    };
    DrawModelEx(cube, Vector3{feet.x, feet.y + 0.95F, feet.z}, axis, yawDegrees,
                Vector3{0.8F, 1.9F, 0.8F}, body);
    DrawModelEx(cube, Vector3{feet.x, feet.y + 2.15F, feet.z}, axis, yawDegrees,
                Vector3{0.55F, 0.55F, 0.55F}, Color{235, 190, 137, 255});
}

} // namespace

Renderer::Renderer() {
    cube_ = LoadModelFromMesh(GenMeshCube(1.0F, 1.0F, 1.0F));
    cylinder_ = LoadModelFromMesh(GenMeshCylinder(0.5F, 1.0F, 24));
    camera_.position = Vector3{0.0F, 10.0F, -18.0F};
    camera_.target = Vector3{0.0F, 3.0F, 0.0F};
    camera_.up = Vector3{0.0F, 1.0F, 0.0F};
    camera_.fovy = 60.0F;
    camera_.projection = CAMERA_PERSPECTIVE;
}

Renderer::~Renderer() {
    if (cube_.meshCount > 0) UnloadModel(cube_);
    if (cylinder_.meshCount > 0) UnloadModel(cylinder_);
}

void Renderer::draw(
    const BlockyardMap& map,
    const game::Player& player,
    float deltaSeconds,
    const std::vector<RemotePlayer>& remotePlayers,
    const std::string& networkStatus
) {
    cameraDistance_ = std::clamp(cameraDistance_ - GetMouseWheelMove() * 2.0F, 10.0F, 36.0F);

    const float yaw = static_cast<float>(player.yaw);
    const Vector3 target{
        static_cast<float>(player.x),
        static_cast<float>(player.y + 3.0),
        static_cast<float>(player.z)
    };
    const Vector3 desiredPosition{
        static_cast<float>(player.x) - std::sin(yaw) * cameraDistance_,
        static_cast<float>(player.y + 9.0),
        static_cast<float>(player.z) - std::cos(yaw) * cameraDistance_
    };
    const float blend = std::clamp(deltaSeconds * 8.0F, 0.0F, 1.0F);
    camera_.target = Vector3Lerp(camera_.target, target, blend);
    camera_.position = Vector3Lerp(camera_.position, desiredPosition, blend);

    BeginDrawing();
    ClearBackground(Color{158, 204, 235, 255});
    BeginMode3D(camera_);

    if (map.baseplate) {
        DrawPlane(Vector3{0.0F, -0.08F, 0.0F}, Vector2{2048.0F, 2048.0F}, parseColor(map.baseColor));
        DrawGrid(40, 4.0F);
    }

    for (const MapPart& part : map.parts) {
        const Vector3 position{part.x, part.y, part.z};
        const Vector3 scale{part.width, part.height, part.depth};
        const Color tint = parseColor(part.color);
        const Vector3 axis{0.0F, 1.0F, 0.0F};
        const Model& model = part.shape == "cyl" ? cylinder_ : cube_;
        DrawModelEx(model, position, axis, part.rotationDegrees, scale, tint);
    }

    for (const RemotePlayer& remote : remotePlayers) drawRemoteAvatar(cube_, remote);
    drawAvatar(cube_, player);
    EndMode3D();

    DrawFPS(16, 16);
    DrawText("WASD move | SPACE jump | Mouse wheel camera distance",
             16, GetScreenHeight() - 30, 16, DARKGRAY);
    DrawText(TextFormat("Map parts: %i", static_cast<int>(map.parts.size())),
             16, 42, 18, DARKGRAY);
    DrawText(TextFormat("Coins: %i   Deaths: %i   Wins: %i",
                        player.coins, player.deaths, player.wins),
             16, 66, 18, DARKGRAY);
    DrawText(TextFormat("Network: %s   Remote players: %i",
                        networkStatus.c_str(), static_cast<int>(remotePlayers.size())),
             16, 90, 18, DARKGRAY);
    EndDrawing();
}

} // namespace blockyard
