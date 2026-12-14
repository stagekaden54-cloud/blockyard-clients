#pragma once

#include "blockyard/game/physics.hpp"
#include "blockyard/map.hpp"
#include "blockyard/presentation.hpp"

#include <raylib.h>

#include <map>
#include <string>
#include <vector>

namespace blockyard {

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
        const std::string& networkStatus = "Offline",
        const std::vector<ChatMessageLine>& chatMessages = {},
        bool chatAvailable = false,
        bool chatInputActive = false,
        const std::string& chatDraft = {}
    );

private:
    struct RemotePlayerVisual final {
        RemotePlayer player;
        bool initialized{false};
    };

    Model cube_{};
    Model cylinder_{};
    Camera3D camera_{};
    float cameraDistance_{18.0F};
    float cameraYawOffset_{0.0F};
    float cameraPitchDegrees_{18.0F};
    std::map<int, RemotePlayerVisual> remotePlayerVisuals_;
};

} // namespace blockyard
