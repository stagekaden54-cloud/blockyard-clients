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
        const std::string& chatDraft = {},
        const std::string& playerName = "Builder",
        const std::string& playerIdentityId = {}
    );

    // Process menu input before gameplay input so an open panel pauses movement.
    void updateUi(bool chatInputActive = false);
    [[nodiscard]] bool menuOpen() const noexcept { return menuOpen_; }

private:
    struct RemotePlayerVisual final {
        RemotePlayer player;
        bool initialized{false};
    };

    Model cube_{};
    Model cylinder_{};
    Model wedge_{};
    Camera3D camera_{};
    float cameraDistance_{18.0F};
    float cameraYawOffset_{0.0F};
    float cameraPitchDegrees_{18.0F};
    float cameraSensitivity_{0.22F};
    int graphicsQuality_{1}; // 0 = Low, 1 = Medium, 2 = High
    bool menuOpen_{false};
    int activeMenuTab_{0}; // Players, Settings, Controls
    int selectedMenuItem_{0};
    float playerListScroll_{0.0F};
    std::map<int, RemotePlayerVisual> remotePlayerVisuals_;
};

} // namespace blockyard
