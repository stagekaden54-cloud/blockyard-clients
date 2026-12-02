#pragma once

#include "blockyard/game/physics.hpp"
#include "blockyard/map.hpp"

#include <raylib.h>

#include <string>
#include <vector>

namespace blockyard {

struct RemotePlayer final {
    int id{0};
    std::string name;
    std::string color;
    double x{0.0};
    double y{0.0};
    double z{0.0};
    double rotationY{0.0};
    bool moving{false};
};

class Renderer final {
public:
    Renderer();
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    void draw(
        const BlockyardMap& map,
        const game::Player& player,
        float deltaSeconds,
        const std::vector<RemotePlayer>& remotePlayers = {},
        const std::string& networkStatus = "Offline"
    );

private:
    Model cube_{};
    Model cylinder_{};
    Camera3D camera_{};
    float cameraDistance_{18.0F};
};

} // namespace blockyard
