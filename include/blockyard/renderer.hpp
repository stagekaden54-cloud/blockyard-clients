#pragma once

#include "blockyard/game/physics.hpp"
#include "blockyard/map.hpp"

#include <raylib.h>

namespace blockyard {

class Renderer final {
public:
    Renderer();
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    void draw(const BlockyardMap& map, const game::Player& player, float deltaSeconds);

private:
    Model cube_{};
    Model cylinder_{};
    Camera3D camera_{};
    float cameraDistance_{18.0F};
};

} // namespace blockyard
