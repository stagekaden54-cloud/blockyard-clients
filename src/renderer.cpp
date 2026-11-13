#include "blockyard/renderer.hpp"

#include <algorithm>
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

} // namespace

Renderer::Renderer() {
    cube_ = LoadModelFromMesh(GenMeshCube(1.0F, 1.0F, 1.0F));
    cylinder_ = LoadModelFromMesh(GenMeshCylinder(0.5F, 1.0F, 24));
    camera_.position = Vector3{24.0F, 22.0F, 28.0F};
    camera_.target = Vector3{0.0F, 2.0F, 8.0F};
    camera_.up = Vector3{0.0F, 1.0F, 0.0F};
    camera_.fovy = 60.0F;
    camera_.projection = CAMERA_PERSPECTIVE;
}

Renderer::~Renderer() {
    if (cube_.meshCount > 0) UnloadModel(cube_);
    if (cylinder_.meshCount > 0) UnloadModel(cylinder_);
}

void Renderer::draw(const BlockyardMap& map, float deltaSeconds) {
    (void)deltaSeconds;
    UpdateCamera(&camera_, CAMERA_ORBITAL);

    BeginDrawing();
    ClearBackground(Color{158, 204, 235, 255});
    BeginMode3D(camera_);

    DrawPlane(Vector3{0.0F, -0.08F, 0.0F}, Vector2{2048.0F, 2048.0F}, parseColor(map.baseColor));
    DrawGrid(40, 4.0F);

    for (const MapPart& part : map.parts) {
        const Vector3 position{part.x, part.y, part.z};
        const Vector3 scale{part.width, part.height, part.depth};
        const Color tint = parseColor(part.color);
        const Vector3 axis{0.0F, 1.0F, 0.0F};

        // The first renderer milestone draws boxes and cylinders. Wedges are
        // intentionally shown as bounding boxes until their sloped mesh is added.
        const Model& model = part.shape == "cyl" ? cylinder_ : cube_;
        DrawModelEx(model, position, axis, part.rotationDegrees, scale, tint);
    }

    EndMode3D();
    DrawFPS(16, 16);
    DrawText("Blockyard native renderer | Right-drag/orbit controls | Mouse wheel zoom",
             16, GetScreenHeight() - 30, 16, DARKGRAY);
    DrawText(TextFormat("Map parts: %i", static_cast<int>(map.parts.size())),
             16, 42, 18, DARKGRAY);
    EndDrawing();
}

} // namespace blockyard
