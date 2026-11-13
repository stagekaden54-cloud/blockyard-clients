#include "blockyard/renderer.hpp"

#include <raymath.h>

#include <algorithm>
#include <cmath>
#include <string>

namespace blockyard {
namespace {

[[nodiscard]] Color parseColor(const std::string& value) {
    if (value.size() != 7 || value.front() != '#') return BLUE;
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

    // Classic 2016-style block avatar: yellow head/arms, blue torso, green legs.
    piece(-0.5F, 1.0F, 0.0F, 1.0F, 2.0F, 1.0F, Color{38, 92, 190, 255});
    piece( 0.5F, 1.0F, 0.0F, 1.0F, 2.0F, 1.0F, Color{38, 92, 190, 255});
    piece(0.0F, 3.0F, 0.0F, 2.0F, 2.0F, 1.0F, Color{30, 95, 190, 255});
    piece(-1.5F, 3.0F, 0.0F, 1.0F, 2.0F, 1.0F, Color{245, 190, 35, 255});
    piece( 1.5F, 3.0F, 0.0F, 1.0F, 2.0F, 1.0F, Color{245, 190, 35, 255});
    piece(0.0F, 4.5F, 0.0F, 1.5F, 1.5F, 1.5F, Color{255, 205, 55, 255});
}

void drawClassicBaseplate(const Model& cube, const std::string& baseColor) {
    const Color grass = parseColor(baseColor);
    DrawPlane(Vector3{0.0F, -0.08F, 0.0F}, Vector2{512.0F, 512.0F}, grass);

    // A restrained stud pattern evokes the old Baseplate template without
    // creating thousands of expensive mesh submissions.
    const Color studColor{
        static_cast<unsigned char>(std::min(255, static_cast<int>(grass.r) + 18)),
        static_cast<unsigned char>(std::min(255, static_cast<int>(grass.g) + 18)),
        static_cast<unsigned char>(std::min(255, static_cast<int>(grass.b) + 18)),
        255
    };
    for (int x = -16; x <= 16; ++x) {
        for (int z = -16; z <= 16; ++z) {
            const Vector3 position{static_cast<float>(x) * 8.0F, 0.015F,
                                   static_cast<float>(z) * 8.0F};
            DrawModelEx(cube, position, Vector3{0.0F, 1.0F, 0.0F}, 0.0F,
                        Vector3{0.62F, 0.12F, 0.62F}, studColor);
        }
    }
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

void Renderer::draw(const BlockyardMap& map, const game::Player& player, float deltaSeconds) {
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
    ClearBackground(Color{135, 190, 235, 255});
    BeginMode3D(camera_);

    drawClassicBaseplate(cube_, map.baseColor);

    for (const MapPart& part : map.parts) {
        const Vector3 position{part.x, part.y, part.z};
        const Vector3 scale{part.width, part.height, part.depth};
        const Color tint = parseColor(part.color);
        const Vector3 axis{0.0F, 1.0F, 0.0F};

        // Wedges remain a box placeholder until the native ramp mesh milestone.
        const Model& model = part.shape == "cyl" ? cylinder_ : cube_;
        DrawModelEx(model, position, axis, part.rotationDegrees, scale, tint);
    }

    drawAvatar(cube_, player);
    EndMode3D();

    // Compact classic-style client overlay.
    DrawRectangle(12, 12, 174, 34, Color{245, 245, 245, 225});
    DrawRectangleLines(12, 12, 174, 34, Color{90, 90, 90, 255});
    DrawText("BLOCKYARD", 22, 20, 20, Color{45, 75, 115, 255});
    DrawFPS(16, 56);
    DrawText("WASD move | SPACE jump | Mouse wheel camera",
             16, GetScreenHeight() - 30, 16, DARKGRAY);
    DrawText(TextFormat("Map parts: %i", static_cast<int>(map.parts.size())),
             16, 80, 18, DARKGRAY);
    DrawText(TextFormat("Coins: %i   Deaths: %i   Wins: %i",
                        player.coins, player.deaths, player.wins),
             16, 104, 18, DARKGRAY);
    EndDrawing();
}

} // namespace blockyard
