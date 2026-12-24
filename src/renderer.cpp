#include "blockyard/renderer.hpp"
#include "blockyard/camera_collision.hpp"
#include "blockyard/gamepad_input.hpp"
#include "blockyard/platform_identity.hpp"
#include "blockyard/player_identity.hpp"

#include <raymath.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string>
#include <utility>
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

void appendWedgeVertex(
    float* vertices,
    float* normals,
    int& cursor,
    Vector3 point,
    Vector3 normal
) {
    vertices[cursor * 3] = point.x;
    vertices[cursor * 3 + 1] = point.y;
    vertices[cursor * 3 + 2] = point.z;
    normals[cursor * 3] = normal.x;
    normals[cursor * 3 + 1] = normal.y;
    normals[cursor * 3 + 2] = normal.z;
    ++cursor;
}

void appendWedgeTriangle(
    float* vertices,
    float* normals,
    int& cursor,
    Vector3 a,
    Vector3 b,
    Vector3 c
) {
    const Vector3 normal = Vector3Normalize(Vector3CrossProduct(
        Vector3Subtract(b, a), Vector3Subtract(c, a)
    ));
    appendWedgeVertex(vertices, normals, cursor, a, normal);
    appendWedgeVertex(vertices, normals, cursor, b, normal);
    appendWedgeVertex(vertices, normals, cursor, c, normal);
}

[[nodiscard]] Mesh makeUnitWedgeMesh() {
    constexpr int triangleCount = 8;
    constexpr int vertexCount = triangleCount * 3;
    Mesh mesh{};
    mesh.triangleCount = triangleCount;
    mesh.vertexCount = vertexCount;
    mesh.vertices = static_cast<float*>(MemAlloc(static_cast<unsigned int>(vertexCount * 3 * sizeof(float))));
    mesh.normals = static_cast<float*>(MemAlloc(static_cast<unsigned int>(vertexCount * 3 * sizeof(float))));

    // Unit wedge centered at the origin. Local +Z is the high end, matching
    // shared wedge collision so a ramp rises along the part's depth axis.
    const Vector3 lowLeftBottom{-0.5F, -0.5F, -0.5F};
    const Vector3 lowRightBottom{0.5F, -0.5F, -0.5F};
    const Vector3 highLeftBottom{-0.5F, -0.5F, 0.5F};
    const Vector3 highRightBottom{0.5F, -0.5F, 0.5F};
    const Vector3 highLeftTop{-0.5F, 0.5F, 0.5F};
    const Vector3 highRightTop{0.5F, 0.5F, 0.5F};

    int cursor = 0;
    appendWedgeTriangle(mesh.vertices, mesh.normals, cursor, lowLeftBottom, highRightBottom, highLeftBottom);
    appendWedgeTriangle(mesh.vertices, mesh.normals, cursor, lowLeftBottom, lowRightBottom, highRightBottom);
    appendWedgeTriangle(mesh.vertices, mesh.normals, cursor, highLeftBottom, highRightTop, highLeftTop);
    appendWedgeTriangle(mesh.vertices, mesh.normals, cursor, highLeftBottom, highRightBottom, highRightTop);
    appendWedgeTriangle(mesh.vertices, mesh.normals, cursor, lowLeftBottom, highRightTop, lowRightBottom);
    appendWedgeTriangle(mesh.vertices, mesh.normals, cursor, lowLeftBottom, highLeftTop, highRightTop);
    appendWedgeTriangle(mesh.vertices, mesh.normals, cursor, lowLeftBottom, highLeftBottom, highLeftTop);
    appendWedgeTriangle(mesh.vertices, mesh.normals, cursor, lowRightBottom, highRightTop, highRightBottom);
    UploadMesh(&mesh, false);
    return mesh;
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

[[nodiscard]] std::string truncateChatLine(std::string value, std::size_t maximumBytes) {
    if (value.size() <= maximumBytes) return value;
    std::size_t end = maximumBytes - 3;
    while (end > 0) {
        std::size_t start = end - 1;
        while (start > 0 &&
               (static_cast<unsigned char>(value[start]) & 0xc0) == 0x80) {
            --start;
        }
        const unsigned char lead = static_cast<unsigned char>(value[start]);
        const std::size_t sequenceLength = lead < 0x80 ? 1 :
            ((lead & 0xe0) == 0xc0 ? 2 :
             ((lead & 0xf0) == 0xe0 ? 3 :
              ((lead & 0xf8) == 0xf0 ? 4 : 1)));
        if (start + sequenceLength <= end) break;
        end = start;
    }
    value.resize(end);
    value += "...";
    return value;
}

void drawChatPanel(
    const std::vector<ChatMessageLine>& messages,
    bool chatAvailable,
    bool inputActive,
    const std::string& draft
) {
    constexpr int panelX = 16;
    constexpr int panelY = 126;
    constexpr int panelWidth = 448;
    constexpr int panelHeight = 226;
    constexpr int fontSize = 16;
    constexpr std::size_t visibleMessages = 7;

    DrawRectangle(panelX, panelY, panelWidth, panelHeight, Fade(Color{20, 28, 40, 255}, 0.84F));
    DrawRectangleLinesEx(
        Rectangle{static_cast<float>(panelX), static_cast<float>(panelY),
                  static_cast<float>(panelWidth), static_cast<float>(panelHeight)},
        1.0F,
        Fade(WHITE, 0.45F)
    );
    DrawText("ROOM CHAT", panelX + 12, panelY + 10, 17, RAYWHITE);
    DrawLine(panelX + 12, panelY + 34, panelX + panelWidth - 12, panelY + 34, Fade(WHITE, 0.25F));

    const std::size_t firstMessage = messages.size() > visibleMessages
        ? messages.size() - visibleMessages : 0;
    int rowY = panelY + 43;
    for (std::size_t index = firstMessage; index < messages.size(); ++index) {
        const ChatMessageLine& message = messages[index];
        std::string line = message.system
            ? "* " + message.text
            : message.sender + ": " + message.text;
        line = truncateChatLine(std::move(line), 51);
        DrawText(line.c_str(), panelX + 12, rowY, fontSize,
                 message.system ? SKYBLUE : RAYWHITE);
        rowY += 20;
    }

    DrawLine(panelX + 12, panelY + panelHeight - 38,
             panelX + panelWidth - 12, panelY + panelHeight - 38,
             Fade(WHITE, 0.25F));

    std::string prompt;
    if (inputActive) {
        prompt = "> " + draft + "_";
        prompt = truncateChatLine(std::move(prompt), 51);
    } else if (chatAvailable) {
        prompt = "Press ENTER to chat";
    } else {
        prompt = "Chat is available in a connected room";
    }
    DrawText(prompt.c_str(), panelX + 12, panelY + panelHeight - 28, fontSize,
             inputActive ? YELLOW : LIGHTGRAY);
}

} // namespace

Renderer::Renderer() {
    cube_ = LoadModelFromMesh(GenMeshCube(1.0F, 1.0F, 1.0F));
    cylinder_ = LoadModelFromMesh(GenMeshCylinder(0.5F, 1.0F, 24));
    wedge_ = LoadModelFromMesh(makeUnitWedgeMesh());
    camera_.position = Vector3{0.0F, 4.0F, -18.0F};
    camera_.target = Vector3{0.0F, 1.2F, 0.0F};
    camera_.up = Vector3{0.0F, 1.0F, 0.0F};
    camera_.fovy = 60.0F;
    camera_.projection = CAMERA_PERSPECTIVE;
}

Renderer::~Renderer() {
    if (cube_.meshCount > 0) UnloadModel(cube_);
    if (cylinder_.meshCount > 0) UnloadModel(cylinder_);
    if (wedge_.meshCount > 0) UnloadModel(wedge_);
}

void Renderer::updateUi(bool chatInputActive) {
    if (chatInputActive && !menuOpen_) return;
    const int screenWidth = GetScreenWidth();
    const Vector2 mouse = GetMousePosition();
    const Rectangle launcher{static_cast<float>(screenWidth - 58), 14.0F, 42.0F, 38.0F};
    const bool controller = IsGamepadAvailable(0);
    const bool controllerB = controller &&
        IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT);
    const bool controllerA = controller &&
        IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN);

    if (IsKeyPressed(KEY_B) || controllerB ||
        (CheckCollisionPointRec(mouse, launcher) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT))) {
        menuOpen_ = !menuOpen_;
    }
    if (!menuOpen_) return;
    if (IsKeyPressed(KEY_ESCAPE)) {
        menuOpen_ = false;
        return;
    }

    const float panelWidth = 390.0F;
    const float panelHeight = std::min(470.0F, static_cast<float>(GetScreenHeight()) - 36.0F);
    const float panelX = static_cast<float>(screenWidth) - panelWidth - 16.0F;
    const float panelY = 62.0F;
    const float tabWidth = (panelWidth - 24.0F) / 3.0F;
    for (int tab = 0; tab < 3; ++tab) {
        const Rectangle tabRect{panelX + 12.0F + tabWidth * static_cast<float>(tab),
                                panelY + 44.0F, tabWidth - 3.0F, 34.0F};
        if (CheckCollisionPointRec(mouse, tabRect) &&
            IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            activeMenuTab_ = tab;
            selectedMenuItem_ = 0;
        }
    }

    if (controller) {
        if (IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_LEFT)) {
            if (activeMenuTab_ == 1 && selectedMenuItem_ == 0)
                cameraSensitivity_ = std::max(0.05F, cameraSensitivity_ - 0.05F);
            else if (activeMenuTab_ == 1 && selectedMenuItem_ == 1)
                graphicsQuality_ = std::max(0, graphicsQuality_ - 1);
            else activeMenuTab_ = std::max(0, activeMenuTab_ - 1);
        }
        if (IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_RIGHT)) {
            if (activeMenuTab_ == 1 && selectedMenuItem_ == 0)
                cameraSensitivity_ = std::min(1.0F, cameraSensitivity_ + 0.05F);
            else if (activeMenuTab_ == 1 && selectedMenuItem_ == 1)
                graphicsQuality_ = std::min(2, graphicsQuality_ + 1);
            else activeMenuTab_ = std::min(2, activeMenuTab_ + 1);
        }
        if (IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_UP)) {
            if (activeMenuTab_ == 0) playerListScroll_ = std::max(0.0F, playerListScroll_ - 1.0F);
            else selectedMenuItem_ = std::max(0, selectedMenuItem_ - 1);
        }
        if (IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_DOWN)) {
            if (activeMenuTab_ == 0) playerListScroll_ += 1.0F;
            else selectedMenuItem_ = std::min(1, selectedMenuItem_ + 1);
        }
        if (controllerA && activeMenuTab_ == 1) {
            if (selectedMenuItem_ == 0) cameraSensitivity_ = std::min(1.0F, cameraSensitivity_ + 0.05F);
            else graphicsQuality_ = (graphicsQuality_ + 1) % 3;
        }
    }
    if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A)) {
        if (activeMenuTab_ == 1 && selectedMenuItem_ == 0)
            cameraSensitivity_ = std::max(0.05F, cameraSensitivity_ - 0.05F);
        else if (activeMenuTab_ == 1 && selectedMenuItem_ == 1)
            graphicsQuality_ = std::max(0, graphicsQuality_ - 1);
        else if (activeMenuTab_ > 0) activeMenuTab_--;
    }
    if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D)) {
        if (activeMenuTab_ == 1 && selectedMenuItem_ == 0)
            cameraSensitivity_ = std::min(1.0F, cameraSensitivity_ + 0.05F);
        else if (activeMenuTab_ == 1 && selectedMenuItem_ == 1)
            graphicsQuality_ = std::min(2, graphicsQuality_ + 1);
        else if (activeMenuTab_ < 2) activeMenuTab_++;
    }
    if (IsKeyPressed(KEY_UP)) {
        if (activeMenuTab_ == 0) playerListScroll_ = std::max(0.0F, playerListScroll_ - 1.0F);
        else selectedMenuItem_ = std::max(0, selectedMenuItem_ - 1);
    }
    if (IsKeyPressed(KEY_DOWN)) {
        if (activeMenuTab_ == 0) playerListScroll_ += 1.0F;
        else selectedMenuItem_ = std::min(1, selectedMenuItem_ + 1);
    }

    const int contentY = static_cast<int>(panelY + 94.0F);
    const int contentX = static_cast<int>(panelX + 16.0F);
    const int contentWidth = static_cast<int>(panelWidth - 32.0F);
    if (activeMenuTab_ == 0) {
        const int visibleRows = std::max(1, static_cast<int>((panelHeight - 166.0F) / 34.0F));
        playerListScroll_ = std::clamp(playerListScroll_, 0.0F, 100000.0F);
        const Rectangle listArea{static_cast<float>(contentX), static_cast<float>(contentY + 40),
                                 static_cast<float>(contentWidth), static_cast<float>(visibleRows * 34)};
        if (CheckCollisionPointRec(mouse, listArea)) {
            playerListScroll_ = std::max(0.0F, playerListScroll_ - GetMouseWheelMove());
        }
    } else if (activeMenuTab_ == 1) {
        const Rectangle sensitivityBar{static_cast<float>(contentX), static_cast<float>(contentY + 42),
                                       static_cast<float>(contentWidth), 20.0F};
        if (CheckCollisionPointRec(mouse, sensitivityBar) &&
            IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            const float ratio = std::clamp((mouse.x - sensitivityBar.x) / sensitivityBar.width, 0.0F, 1.0F);
            cameraSensitivity_ = 0.05F + ratio * 0.95F;
        }
        const Rectangle qualityArea{static_cast<float>(contentX), static_cast<float>(contentY + 112),
                                    static_cast<float>(contentWidth), 42.0F};
        if (CheckCollisionPointRec(mouse, qualityArea) &&
            IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            graphicsQuality_ = (graphicsQuality_ + 1) % 3;
        }
    }
    SetTargetFPS(graphicsQuality_ == 0 ? 30 : (graphicsQuality_ == 1 ? 60 : 120));
}

void Renderer::draw(
    const BlockyardMap& map,
    const game::Player& player,
    float deltaSeconds,
    const std::vector<RemotePlayer>& remotePlayers,
    const std::string& networkStatus,
    const std::vector<ChatMessageLine>& chatMessages,
    bool chatAvailable,
    bool chatInputActive,
    const std::string& chatDraft,
    const std::string& playerName,
    const std::string& playerIdentityId
) {
    if (!menuOpen_) {
        cameraDistance_ = std::clamp(cameraDistance_ - GetMouseWheelMove() * 2.0F, 6.0F, 36.0F);
    }

    // Right-drag orbits the desktop camera without rotating the character.
    // Ignore camera gestures while chat is capturing keyboard/mouse focus.
    if (!chatInputActive && !menuOpen_ && IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) {
        const Vector2 mouseDelta = GetMouseDelta();
        cameraYawOffset_ -= mouseDelta.x * cameraSensitivity_ * DEG2RAD;
        cameraPitchDegrees_ = std::clamp(
            cameraPitchDegrees_ - mouseDelta.y * cameraSensitivity_,
            8.0F,
            72.0F
        );
    }
    // The right stick orbits the camera; mouse and controller can both be used.
    if (!chatInputActive && !menuOpen_ && IsGamepadAvailable(0)) {
        const float stickX = input::applyAxisDeadzone(
            GetGamepadAxisMovement(0, GAMEPAD_AXIS_RIGHT_X));
        const float stickY = input::applyAxisDeadzone(
            GetGamepadAxisMovement(0, GAMEPAD_AXIS_RIGHT_Y));
        constexpr float cameraTurnSpeed = 2.2F;
        constexpr float cameraPitchSpeed = 75.0F;
        cameraYawOffset_ -= stickX * cameraTurnSpeed * deltaSeconds;
        cameraPitchDegrees_ = std::clamp(
            cameraPitchDegrees_ - stickY * cameraPitchSpeed * deltaSeconds,
            8.0F,
            72.0F
        );
    }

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

    const float yaw = static_cast<float>(player.yaw) + cameraYawOffset_;
    const float pitch = cameraPitchDegrees_ * DEG2RAD;
    const float horizontalDistance = cameraDistance_ * std::cos(pitch);
    const Vector3 target{
        static_cast<float>(player.x),
        static_cast<float>(player.y + 1.2),
        static_cast<float>(player.z)
    };
    const Vector3 desiredPosition{
        static_cast<float>(player.x) - std::sin(yaw) * horizontalDistance,
        static_cast<float>(player.y + 1.2) + cameraDistance_ * std::sin(pitch),
        static_cast<float>(player.z) - std::cos(yaw) * horizontalDistance
    };
    // Sweep the camera boom against conservative world-space bounds. Rotated
    // parts use their enclosing AABB so the camera never clips through corners.
    std::vector<camera::Aabb> collisionBoxes;
    collisionBoxes.reserve(map.parts.size());
    for (const MapPart& part : map.parts) {
        const float radians = part.rotationDegrees * DEG2RAD;
        const float cosine = std::abs(std::cos(radians));
        const float sine = std::abs(std::sin(radians));
        const float halfX = (part.width * cosine + part.depth * sine) * 0.5F;
        const float halfZ = (part.depth * cosine + part.width * sine) * 0.5F;
        const float halfY = part.height * 0.5F;
        collisionBoxes.push_back({
            {part.x - halfX, part.y - halfY, part.z - halfZ},
            {part.x + halfX, part.y + halfY, part.z + halfZ}
        });
    }
    const camera::Vec3 safePosition = camera::clampCameraPosition(
        {target.x, target.y, target.z},
        {desiredPosition.x, desiredPosition.y, desiredPosition.z},
        collisionBoxes.data(), collisionBoxes.size(), 0.35F
    );
    const Vector3 collisionAdjustedPosition{
        safePosition.x, safePosition.y, safePosition.z
    };
    const float cameraBlend = std::clamp(deltaSeconds * 8.0F, 0.0F, 1.0F);
    camera_.target = Vector3Lerp(camera_.target, target, cameraBlend);
    // Retract immediately when obstructed; smooth only when the path is clear.
    const bool obstructed = safePosition.x != desiredPosition.x ||
        safePosition.y != desiredPosition.y || safePosition.z != desiredPosition.z;
    camera_.position = obstructed
        ? collisionAdjustedPosition
        : Vector3Lerp(camera_.position, desiredPosition, cameraBlend);

    BeginDrawing();
    ClearBackground(Color{158, 204, 235, 255});
    BeginMode3D(camera_);

    if (map.baseplate) {
        DrawPlane(Vector3{0.0F, -0.08F, 0.0F}, Vector2{128.0F, 128.0F}, parseColor(map.baseColor));
        if (graphicsQuality_ > 0) DrawGrid(128, 1.0F);
    }

    for (const MapPart& part : map.parts) {
        const Vector3 position{part.x, part.y, part.z};
        const Vector3 scale{part.width, part.height, part.depth};
        const Color tint = parseColor(part.color);
        const Vector3 axis{0.0F, 1.0F, 0.0F};
        const Model& model = part.shape == "cyl" ? cylinder_
            : part.shape == "wedge" ? wedge_
            : cube_;
        DrawModelEx(model, position, axis, part.rotationDegrees, scale, tint);
    }

    for (const RemotePlayer& remote : interpolatedRemotePlayers) drawRemoteAvatar(cube_, remote);
    drawAvatar(cube_, player);
    EndMode3D();

    DrawFPS(16, 16);
    const bool controllerConnected = IsGamepadAvailable(0);
    DrawText(controllerConnected
        ? "WASD / Left Stick move | SPACE / A jump | Right Stick camera | Mouse wheel zoom"
        : "WASD move | SPACE jump | Hold right mouse + drag to orbit | Wheel to zoom",
        16, GetScreenHeight() - 30, 16, DARKGRAY);
    if (controllerConnected) {
        DrawText("Controller connected", GetScreenWidth() - 190, 16, 16, DARKGREEN);
    }
    DrawText(TextFormat("Map parts: %i", static_cast<int>(map.parts.size())),
             16, 42, 18, DARKGRAY);
    DrawText(TextFormat("Coins: %i   Deaths: %i   Wins: %i",
                        player.coins, player.deaths, player.wins),
             16, 66, 18, DARKGRAY);
    DrawText(TextFormat("Network: %s   Remote players: %i",
                        networkStatus.c_str(), static_cast<int>(remotePlayers.size())),
             16, 90, 18, DARKGRAY);
    drawChatPanel(chatMessages, chatAvailable, chatInputActive, chatDraft);

    // Compact Blockyard menu launcher, anchored in the upper-right corner.
    const int screenWidth = GetScreenWidth();
    const Rectangle launcher{static_cast<float>(screenWidth - 58), 14.0F, 42.0F, 38.0F};
    DrawRectangleRounded(launcher, 0.18F, 6, Color{190, 35, 42, 255});
    DrawRectangleRoundedLinesEx(launcher, 0.18F, 6, 1.0F, Color{255, 225, 225, 255});
    DrawText("B", screenWidth - 45, 19, 27, RAYWHITE);

    if (menuOpen_) {
        const float panelWidth = 390.0F;
        const float panelHeight = std::min(470.0F, static_cast<float>(GetScreenHeight()) - 36.0F);
        const float panelX = static_cast<float>(screenWidth) - panelWidth - 16.0F;
        const float panelY = 62.0F;
        const Rectangle panel{panelX, panelY, panelWidth, panelHeight};
        DrawRectangleRounded(panel, 0.035F, 8, Color{27, 34, 45, 248});
        DrawRectangleRoundedLinesEx(panel, 0.035F, 8, 1.0F, Color{116, 132, 151, 255});
        DrawText("BLOCKYARD", static_cast<int>(panelX + 16), static_cast<int>(panelY + 12), 20, RAYWHITE);
        DrawText("ESC / B to resume", static_cast<int>(panelX + 222), static_cast<int>(panelY + 16), 12, LIGHTGRAY);

        const char* tabNames[] = {"PLAYERS", "SETTINGS", "CONTROLS"};
        const float tabWidth = (panelWidth - 24.0F) / 3.0F;
        for (int tab = 0; tab < 3; ++tab) {
            const Rectangle tabRect{panelX + 12.0F + tabWidth * static_cast<float>(tab),
                                    panelY + 44.0F, tabWidth - 3.0F, 34.0F};
            DrawRectangleRounded(tabRect, 0.12F, 5,
                activeMenuTab_ == tab ? Color{177, 43, 49, 255} : Color{54, 65, 80, 255});
            DrawText(tabNames[tab], static_cast<int>(tabRect.x + 8.0F),
                     static_cast<int>(tabRect.y + 10.0F), 13, RAYWHITE);
        }
        const int contentY = static_cast<int>(panelY + 94.0F);
        const int contentX = static_cast<int>(panelX + 16.0F);
        const int contentWidth = static_cast<int>(panelWidth - 32.0F);

        if (activeMenuTab_ == 0) {
            DrawText(TextFormat("PLAYERS  (%i)", static_cast<int>(remotePlayers.size() + 1)),
                     contentX, contentY, 16, RAYWHITE);
            DrawText("PLATFORM*", static_cast<int>(panelX + panelWidth - 112.0F),
                     contentY + 24, 10, LIGHTGRAY);
            DrawText("Local: build-target detected | Remote: reported, unverified",
                     contentX, contentY + 26, 9, LIGHTGRAY);
            const int rowTop = contentY + 44;
            const int rowHeight = 34;
            const int visibleRows = std::max(1, static_cast<int>((panelHeight - 166.0F) / 34.0F));
            const int totalRows = static_cast<int>(remotePlayers.size() + 1);
            const int maxScroll = std::max(0, totalRows - visibleRows);
            const int firstRow = std::clamp(static_cast<int>(playerListScroll_), 0, maxScroll);
            for (int row = 0; row < visibleRows && firstRow + row < totalRows; ++row) {
                const int index = firstRow + row;
                const int y = rowTop + row * rowHeight;
                DrawRectangle(contentX, y, contentWidth, rowHeight - 2,
                              (index % 2 == 0) ? Color{42, 52, 66, 255} : Color{34, 43, 56, 255});
                std::string name;
                std::string rawName;
                std::string stableId;
                int roomPlayerId = 0;
                bool localPlayer = index == 0;
                std::string platformName;
                if (localPlayer) {
                    rawName = playerName;
                    stableId = playerIdentityId;
                    platformName = std::string(platform::currentName());
                } else {
                    const RemotePlayer& entry = remotePlayers[static_cast<std::size_t>(index - 1)];
                    rawName = entry.name.empty() ? "Player" : entry.name;
                    stableId = entry.identityStable ? entry.identityId : std::string{};
                    roomPlayerId = entry.id;
                    platformName = entry.platform.empty() ? "UNKNOWN" : entry.platform;
                    std::transform(platformName.begin(), platformName.end(), platformName.begin(),
                        [](unsigned char ch) { return static_cast<char>(std::toupper(ch)); });
                }

                const auto sameName = [](const std::string& left, const std::string& right) {
                    if (left.size() != right.size()) return false;
                    return std::equal(left.begin(), left.end(), right.begin(),
                        [](unsigned char a, unsigned char b) {
                            return std::tolower(a) == std::tolower(b);
                        });
                };
                int matchingNames = sameName(rawName, playerName) ? 1 : 0;
                for (const RemotePlayer& candidate : remotePlayers) {
                    if (sameName(rawName, candidate.name.empty() ? std::string("Player") : candidate.name)) {
                        ++matchingNames;
                    }
                }
                name = identity::displayLabel(rawName, matchingNames > 1,
                    stableId, roomPlayerId, localPlayer);
                if (localPlayer) name += " (You)";
                if (name.size() > 31) name.resize(28), name += "...";
                DrawText(name.c_str(), contentX + 10, y + 8, 14, RAYWHITE);
                const int badgeX = static_cast<int>(panelX + panelWidth - 112.0F);
                DrawRectangleRounded(Rectangle{static_cast<float>(badgeX), static_cast<float>(y + 5),
                                                94.0F, 22.0F}, 0.2F, 5,
                                     Color{68, 82, 101, 255});
                if (platformName.size() > 12) platformName.resize(12);
                DrawText(platformName.c_str(), badgeX + 7, y + 10, 10, SKYBLUE);
            }
            if (totalRows > visibleRows) {
                DrawText("Scroll to see everyone", contentX, static_cast<int>(panelY + panelHeight - 24.0F),
                         11, LIGHTGRAY);
            }
        } else if (activeMenuTab_ == 1) {
            DrawText("CAMERA SENSITIVITY", contentX, contentY + 8, 14, RAYWHITE);
            DrawText(TextFormat("%.2fx", cameraSensitivity_ / 0.22F),
                     contentX + 270, contentY + 8, 14, SKYBLUE);
            const Rectangle sensitivityBar{static_cast<float>(contentX), static_cast<float>(contentY + 42),
                                           static_cast<float>(contentWidth), 12.0F};
            DrawRectangleRounded(sensitivityBar, 0.4F, 6, Color{65, 77, 94, 255});
            DrawRectangleRounded(Rectangle{sensitivityBar.x, sensitivityBar.y,
                sensitivityBar.width * ((cameraSensitivity_ - 0.05F) / 0.95F), 12.0F},
                0.4F, 6, Color{206, 62, 68, 255});
            DrawText("GRAPHICS QUALITY", contentX, contentY + 90, 14, RAYWHITE);
            const char* qualityNames[] = {"LOW", "MEDIUM", "HIGH"};
            DrawText(TextFormat("<   %s   >", qualityNames[graphicsQuality_]),
                     contentX, contentY + 120, 20, SKYBLUE);
            DrawText("Low: reduced grid detail / 30 FPS cap", contentX, contentY + 174, 12, LIGHTGRAY);
            DrawText("Medium: standard detail / 60 FPS cap", contentX, contentY + 194, 12, LIGHTGRAY);
            DrawText("High: full detail / 120 FPS cap", contentX, contentY + 214, 12, LIGHTGRAY);
        } else {
            DrawText("KEYBOARD + MOUSE", contentX, contentY + 8, 15, RAYWHITE);
            DrawText("W A S D     Move", contentX, contentY + 38, 14, LIGHTGRAY);
            DrawText("SPACE       Jump", contentX, contentY + 62, 14, LIGHTGRAY);
            DrawText("Right mouse + drag   Look around", contentX, contentY + 86, 13, LIGHTGRAY);
            DrawText("Mouse wheel           Zoom camera", contentX, contentY + 110, 13, LIGHTGRAY);
            DrawLine(contentX, contentY + 146, contentX + contentWidth, contentY + 146, Fade(WHITE, 0.25F));
            DrawText("XBOX CONTROLLER", contentX, contentY + 164, 15, RAYWHITE);
            DrawText("Left stick       Move", contentX, contentY + 194, 14, LIGHTGRAY);
            DrawText("A                Jump", contentX, contentY + 218, 14, LIGHTGRAY);
            DrawText("Right stick      Look around", contentX, contentY + 242, 14, LIGHTGRAY);
            DrawText("B                Close this panel", contentX, contentY + 266, 14, LIGHTGRAY);
        }
    }
    EndDrawing();
}

} // namespace blockyard
