#pragma once

#include "blockyard/game/physics.hpp"
#include "blockyard/input.hpp"
#include "blockyard/map.hpp"
#include "blockyard/network/transport.hpp"
#include "blockyard/presentation.hpp"

#include <array>
#include <deque>
#include <map>
#include <string>
#include <vector>

namespace blockyard {

// Owns platform-independent gameplay and room state. Platform applications
// provide input, a transport adapter, and a renderer around this session.
class GameSession final {
public:
    GameSession(
        BlockyardMap initialMap,
        network::Transport& transport,
        std::string playerName = "Builder"
    );

    GameSession(const GameSession&) = delete;
    GameSession& operator=(const GameSession&) = delete;

    void update(double frameDeltaSeconds, const InputState& input);
    [[nodiscard]] bool sendChat(const std::string& text);

    [[nodiscard]] const BlockyardMap& map() const noexcept;
    [[nodiscard]] const game::Player& player() const noexcept;
    [[nodiscard]] std::vector<RemotePlayer> remotePlayers() const;
    [[nodiscard]] std::vector<ChatMessageLine> chatMessages() const;
    [[nodiscard]] bool joinedRoom() const noexcept;
    [[nodiscard]] bool chatAvailable() const noexcept;
    [[nodiscard]] const std::string& networkStatus() const noexcept;
    [[nodiscard]] const std::string& playerIdentityId() const noexcept;

private:
    void processNetworkEvents();
    void rebuildWorld();
    void addChatLine(ChatMessageLine line);

    BlockyardMap map_;
    game::World world_;
    game::Player player_;
    network::Transport& transport_;
    std::string playerName_;
    std::string playerIdentityId_;
    std::string networkStatus_{"Offline"};
    std::array<double, 3> roomSpawn_{0.0, 0.1, 0.0};
    std::map<int, RemotePlayer> remotePlayers_;
    std::deque<ChatMessageLine> chatHistory_;
    int ownPlayerId_{-1};
    bool joinedRoom_{false};
    bool jumpPending_{false};
    double physicsAccumulator_{0.0};
    double networkAccumulator_{0.0};
};

} // namespace blockyard
