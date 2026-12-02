#include "blockyard/renderer.hpp"

#include <raymath.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string>
#include <vector>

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

    piece(-0.2F, 0.4F, 0.0F, 0.38F, 0.8F, 0.38F, Color{54, 72, 116, 255});
    piece( 0.2F, 0.4F, 0.0F, 0.38F, 0.8F, 0.38F, Color{54, 72, 116, 255});
    piece(0.0F, 1.175F, 0.0F, 0.8F, 0.75F, 0.4F, Color{42, 116, 214, 255});
    piece(-0.55F, 1.175F, 0.0F, 0.3F, 0.75F, 0.3F, GOLD);
    piece( 0.55F, 1.175F, 0.0F, 0.3F, 0.75F, 0.3F, GOLD);
    piece(0.0F, 1.8F, 0.0F, 0.45F, 0.45F, 0.45F, Color{235, 190, 137, 255});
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
    DrawModelEx(cube, Vector3{feet.x, feet.y + 0.4F, feet.z}, axis, yawDegrees,
                Vector3{0.76F, 0.8F, 0.38F}, Color{54, 72, 116, 255});
    DrawModelEx(cube, Vector3{feet.x, feet.y + 1.175F, feet.z}, axis, yawDegrees,
                Vector3{0.8F, 0.75F, 0.4F}, body);
    DrawModelEx(cube, Vector3{feet.x, feet.y + 1.8F, feet.z}, axis, yawDegrees,
                Vector3{0.45F, 0.45F, 0.45F}, Color{235, 190, 137, 255});
}

} // namespace

Renderer::Renderer() {
    cube_ = LoadModelFromMesh(GenMeshCube(1.0F, 1.0F, 1.0F));
    cylinder_ = LoadModelFromMesh(GenMeshCylinder(0.5F, 1.0F, 24));
    camera_.position = Vector3{0.0F, 4.0F, -18.0F};
    camera_.target = Vector3{0.0F, 1.2F, 0.0F};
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

    // Smooth remote snapshots at render frequency rather than displaying each
    // 15-20 Hz network update as an immediate position jump.
    const double blend = 1.0 - std::exp(-12.0 * static_cast<double>(std::clamp(deltaSeconds, 0.0F, 0.1F)));
    std::vector<RemotePlayer> interpolatedRemotePlayers;
    interpolatedRemotePlayers.reserve(remotePlayers.size());
    for (const RemotePlayer& target : remotePlayers) {
        auto& visual = remotePlayerVisuals_[target.id];
        if (!visual.initialized) {
            visual.player = target;
            visual.initialized = true;
        } else {
            const double dx = target.x - visual.player.x;
            const double dy = target.y - visual.player.y;
            const double dz = target.z - visual.player.z;
            // Large discontinuities are usually a spawn/teleport, not movement.
            if ((dx * dx + dy * dy + dz * dz) > 64.0) {
                visual.player.x = target.x;
                visual.player.y = target.y;
                visual.player.z = target.z;
                visual.player.rotationY = target.rotationY;
            } else {
                visual.player.x += dx * blend;
                visual.player.y += dy * blend;
                visual.player.z += dz * blend;
                constexpr double twoPi = 6.28318530717958647692;
                const double yawDelta = std::remainder(target.rotationY - visual.player.rotationY, twoPi);
                visual.player.rotationY += yawDelta * blend;
            }
            visual.player.name = target.name;
            visual.player.color = target.color;
            visual.player.moving = target.moving;
        }
        interpolatedRemotePlayers.push_back(visual.player);
    }

    // Drop render state for players no longer present in the latest room snapshot.
    for (auto it = remotePlayerVisuals_.begin(); it != remotePlayerVisuals_.end();) {
        const bool present = std::any_of(remotePlayers.begin(), remotePlayers.end(),
            [id = it->first](const RemotePlayer& player) { return player.id == id; });
        if (!present) it = remotePlayerVisuals_.erase(it);
        else ++it;
    }

    const float yaw = static_cast<float>(player.yaw);
    const Vector3 target{
        static_cast<float>(player.x),
        static_cast<float>(player.y + 1.2),
        static_cast<float>(player.z)
    };
    const Vector3 desiredPosition{
        static_cast<float>(player.x) - std::sin(yaw) * cameraDistance_,
        static_cast<float>(player.y + 3.5),
        static_cast<float>(player.z) - std::cos(yaw) * cameraDistance_
    };
    const float cameraBlend = std::clamp(deltaSeconds * 8.0F, 0.0F, 1.0F);
    camera_.target = Vector3Lerp(camera_.target, target, cameraBlend);
    camera_.position = Vector3Lerp(camera_.position, desiredPosition, cameraBlend);

    BeginDrawing();
    ClearBackground(Color{158, 204, 235, 255});
    BeginMode3D(camera_);

    if (map.baseplate) {
        DrawPlane(Vector3{0.0F, -0.08F, 0.0F}, Vector2{128.0F, 128.0F}, parseColor(map.baseColor));
        DrawGrid(128, 1.0F);
    }

    for (const MapPart& part : map.parts) {
        const Vector3 position{part.x, part.y, part.z};
        const Vector3 scale{part.width, part.height, part.depth};
        const Color tint = parseColor(part.color);
        const Vector3 axis{0.0F, 1.0F, 0.0F};
        const Model& model = part.shape == "cyl" ? cylinder_ : cube_;
        DrawModelEx(model, position, axis, part.rotationDegrees, scale, tint);
    }

    for (const RemotePlayer& remote : interpolatedRemotePlayers) drawRemoteAvatar(cube_, remote);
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
