#include "blockyard/session.hpp"

#include <cassert>
#include <deque>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

using namespace blockyard;

namespace {

class FakeTransport final : public network::Transport {
public:
    network::ConnectionState connectionState{network::ConnectionState::Disconnected};
    std::deque<network::NetworkEvent> events;
    std::string joinedName;
    std::string lastChat;
    int stateMessages{0};
    double lastStateX{0.0}, lastStateY{0.0}, lastStateZ{0.0};
    double lastStateAnimation{0.0};
    bool lastStateFlying{false};

    [[nodiscard]] bool sendJoin(const std::string& name) override {
        joinedName = name;
        return true;
    }

    [[nodiscard]] bool sendState(
        double x,
        double y,
        double z,
        double,
        double animation,
        bool flying
    ) override {
        ++stateMessages;
        lastStateX = x;
        lastStateY = y;
        lastStateZ = z;
        lastStateAnimation = animation;
        lastStateFlying = flying;
        return true;
    }

    [[nodiscard]] bool sendChat(const std::string& text) override {
        lastChat = text;
        return true;
    }

    [[nodiscard]] std::vector<network::NetworkEvent> pollEvents(
        std::size_t maximum = 64
    ) override {
        std::vector<network::NetworkEvent> result;
        while (!events.empty() && result.size() < maximum) {
            result.push_back(std::move(events.front()));
            events.pop_front();
        }
        return result;
    }

    [[nodiscard]] network::ConnectionState state() const noexcept override {
        return connectionState;
    }

    void push(network::NetworkEvent event) {
        events.push_back(std::move(event));
    }
};

[[nodiscard]] network::ServerMessage makeMessage(
    network::ServerMessageType type,
    nlohmann::json payload
) {
    return network::ServerMessage{type, std::move(payload)};
}

void testPlatformNeutralMovementAndInputBlocking() {
    FakeTransport transport;
    GameSession session(makeStarterMap(), transport);

    for (int frame = 0; frame < 60; ++frame) {
        session.update(1.0 / 60.0, InputState{});
    }

    const double startingX = session.player().x;
    for (int frame = 0; frame < 10; ++frame) {
        session.update(
            1.0 / 60.0,
            InputState{.directionX = 1.0, .directionZ = 0.0, .jumpPressed = false}
        );
    }
    assert(session.player().x > startingX + 0.5);

    const double beforeBlockedInput = session.player().x;
    session.update(
        1.0 / 60.0,
        InputState{.directionX = 1.0, .gameplayEnabled = false}
    );
    assert(session.player().x == beforeBlockedInput);
}

void testConnectionWelcomePlayersAndCorrection() {
    FakeTransport transport;
    transport.connectionState = network::ConnectionState::Connected;
    GameSession session(makeStarterMap(), transport, "MobileBuilder");

    transport.push({
        network::NetworkEventType::Connected,
        std::nullopt,
        "WebSocket connection opened."
    });
    session.update(0.0, InputState{});
    assert(transport.joinedName == "MobileBuilder");

    const nlohmann::json welcome{
        {"id", 42},
        {"userId", "account-kaden-opaque"},
        {"world", {{"baseplate", true}, {"ground", "#5a8f4e"}}},
        {"blocks", nlohmann::json::array()},
        {"spawn", {{"x", 5.0}, {"y", 2.0}, {"z", 6.0}}},
        {"players", nlohmann::json::array({
            nlohmann::json{
                {"id", 77},
                {"name", "MobileBuilder"},
                {"userId", "user-remote-77"},
                {"color", "#3696d2"},
                {"pos", {{"x", 8.0}, {"y", 2.0}, {"z", 6.0}}}
            }
        })}
    };
    transport.push({
        network::NetworkEventType::Message,
        makeMessage(network::ServerMessageType::Welcome, welcome),
        {}
    });
    session.update(0.0, InputState{});

    assert(session.joinedRoom());
    assert(session.chatAvailable());
    assert(session.player().x == 5.0);
    assert(session.player().y == 2.0);
    assert(session.player().z == 6.0);
    assert(session.playerIdentityId() == "account-kaden-opaque");
    assert(session.remotePlayers().size() == 1);
    assert(session.remotePlayers().front().name == "MobileBuilder");
    assert(session.remotePlayers().front().identityStable);
    assert(session.remotePlayers().front().identityId == "user-remote-77");

    const nlohmann::json rejected{
        {"accepted", false},
        {"pos", {{"x", 1.0}, {"y", 3.0}, {"z", 4.0}}},
        {"rotY", 0.5}
    };
    transport.push({
        network::NetworkEventType::Message,
        makeMessage(network::ServerMessageType::StateAck, rejected),
        {}
    });
    session.update(0.0, InputState{});
    assert(session.player().x == 1.0);
    assert(session.player().y == 3.0);
    assert(session.player().z == 4.0);
    assert(session.player().yaw == 0.5);
    assert(session.networkStatus() == "Position corrected by server");
}

void testStableIdentitySurvivesReconnectWhenServerReissuesIt() {
    FakeTransport transport;
    transport.connectionState = network::ConnectionState::Connected;
    GameSession session(makeStarterMap(), transport, "Builder");

    const auto welcome = [] {
        return nlohmann::json{
            {"id", 9},
            {"userId", "stable-account-9"},
            {"world", {{"baseplate", true}}},
            {"blocks", nlohmann::json::array()},
            {"players", nlohmann::json::array()}
        };
    };

    transport.push({network::NetworkEventType::Connected, std::nullopt, "Connected"});
    session.update(0.0, InputState{});
    transport.push({
        network::NetworkEventType::Message,
        makeMessage(network::ServerMessageType::Welcome, welcome()),
        {}
    });
    session.update(0.0, InputState{});
    assert(session.playerIdentityId() == "stable-account-9");

    transport.push({network::NetworkEventType::Reconnecting, std::nullopt, "Retry"});
    session.update(0.0, InputState{});
    assert(session.playerIdentityId().empty());

    transport.push({
        network::NetworkEventType::Connected,
        std::nullopt,
        "Connection restored"
    });
    session.update(0.0, InputState{});
    transport.push({
        network::NetworkEventType::Message,
        makeMessage(network::ServerMessageType::Welcome, welcome()),
        {}
    });
    session.update(0.0, InputState{});
    assert(session.playerIdentityId() == "stable-account-9");
}

void testChatAndMapEventsStayInSharedRuntime() {
    FakeTransport transport;
    transport.connectionState = network::ConnectionState::Connected;
    GameSession session(makeStarterMap(), transport);

    transport.push({
        network::NetworkEventType::Connected,
        std::nullopt,
        "WebSocket connection opened."
    });
    session.update(0.0, InputState{});

    const nlohmann::json welcome{
        {"id", 1},
        {"world", {{"baseplate", true}}},
        {"blocks", nlohmann::json::array()},
        {"spawn", {{"x", 0.0}, {"y", 1.0}, {"z", 0.0}}},
        {"players", nlohmann::json::array()}
    };
    transport.push({
        network::NetworkEventType::Message,
        makeMessage(network::ServerMessageType::Welcome, welcome),
        {}
    });
    session.update(0.0, InputState{});

    assert(session.sendChat("  hello room  "));
    assert(transport.lastChat == "hello room");

    transport.push({
        network::NetworkEventType::Message,
        makeMessage(
            network::ServerMessageType::Chat,
            nlohmann::json{{"from", "Builder"}, {"text", "Hello back!"}}
        ),
        {}
    });
    transport.push({
        network::NetworkEventType::Message,
        makeMessage(
            network::ServerMessageType::BlockSet,
            nlohmann::json{
                {"type", "blockSet"},
                {"x", 2},
                {"y", 0},
                {"z", 2},
                {"color", "#ff0000"}
            }
        ),
        {}
    });
    session.update(0.0, InputState{});

    assert(!session.chatMessages().empty());
    assert(session.chatMessages().back().text == "Hello back!");
    assert(session.map().parts.size() == 1);
}


void testAuthoritativeRosterSnapshotsAndMembershipEvents() {
    FakeTransport transport;
    transport.connectionState = network::ConnectionState::Connected;
    GameSession session(makeStarterMap(), transport, "Local");

    transport.push({network::NetworkEventType::Connected, std::nullopt, "Connected"});
    session.update(0.0, InputState{});
    const nlohmann::json welcome{
        {"id", 1},
        {"world", {{"baseplate", true}}},
        {"blocks", nlohmann::json::array()},
        {"players", nlohmann::json::array({
            nlohmann::json{{"id", 2}, {"name", "Alex"}, {"userId", "stable-alex"},
                {"platform", "WINDOWS"}, {"pos", {{"x", 1.0}, {"y", 2.0}, {"z", 3.0}}}},
            nlohmann::json{{"id", 3}, {"name", "Casey"},
                {"pos", {{"x", 4.0}, {"y", 2.0}, {"z", 3.0}}}}
        })}
    };
    transport.push({network::NetworkEventType::Message,
        makeMessage(network::ServerMessageType::Welcome, welcome), {}});
    session.update(0.0, InputState{});
    assert(session.remotePlayers().size() == 2);

    transport.push({network::NetworkEventType::Message,
        makeMessage(network::ServerMessageType::Players, nlohmann::json{
            {"list", nlohmann::json::array({
                nlohmann::json{{"id", 2}, {"pos", {{"x", 8.0}, {"y", 2.0}, {"z", 3.0}}}}
            })}
        }), {}});
    session.update(0.0, InputState{});
    auto players = session.remotePlayers();
    assert(players.size() == 1);
    assert(players.front().id == 2);
    assert(players.front().name == "Alex");
    assert(players.front().identityStable);
    assert(players.front().identityId == "stable-alex");
    assert(players.front().platform == "Windows");

    transport.push({network::NetworkEventType::Message,
        makeMessage(network::ServerMessageType::Players, nlohmann::json{
            {"list", nlohmann::json::array({
                nlohmann::json{{"id", 4}, {"pos", {{"x", 0.0}, {"y", 0.0}, {"z", 0.0}}}},
                nlohmann::json{{"id", 4}, {"pos", {{"x", 1.0}, {"y", 0.0}, {"z", 0.0}}}}
            })}
        }), {}});
    session.update(0.0, InputState{});
    assert(session.remotePlayers().size() == 1);
    assert(session.remotePlayers().front().id == 2);

    transport.push({network::NetworkEventType::Message,
        makeMessage(network::ServerMessageType::PlayerJoined, nlohmann::json{
            {"player", nlohmann::json{{"id", 5}, {"name", "Jordan"},
                {"userId", "stable-jordan"}, {"pos", {{"x", 2.0}, {"y", 1.0}, {"z", 0.0}}}}}
        }), {}});
    session.update(0.0, InputState{});
    assert(session.remotePlayers().size() == 2);

    transport.push({network::NetworkEventType::Message,
        makeMessage(network::ServerMessageType::PlayerLeft, nlohmann::json{{"id", 5}}), {}});
    session.update(0.0, InputState{});
    assert(session.remotePlayers().size() == 1);
    assert(session.remotePlayers().front().id == 2);

    transport.push({network::NetworkEventType::Message,
        makeMessage(network::ServerMessageType::PlayerLeft, nlohmann::json{{"id", "bad"}}), {}});
    session.update(0.0, InputState{});
    assert(session.remotePlayers().size() == 1);
}


void testReconnectStatusAndWelcomeRosterDeduplication() {
    FakeTransport transport;
    transport.connectionState = network::ConnectionState::Connected;
    GameSession session(makeStarterMap(), transport, "Builder");

    transport.push({network::NetworkEventType::Connected, std::nullopt, "Connected"});
    session.update(0.0, InputState{});
    assert(session.networkStatus() == "Joining");
    assert(transport.joinedName == "Builder");

    const auto welcome = [] {
        return nlohmann::json{
            {"id", 10},
            {"userId", "stable-local"},
            {"world", {{"baseplate", true}}},
            {"blocks", nlohmann::json::array()},
            {"players", nlohmann::json::array({
                nlohmann::json{{"id", 10}, {"name", "Builder"},
                    {"pos", {{"x", 0.0}, {"y", 1.0}, {"z", 0.0}}}},
                nlohmann::json{{"id", 11}, {"name", "Alex"},
                    {"pos", {{"x", 1.0}, {"y", 1.0}, {"z", 0.0}}}},
                nlohmann::json{{"id", 11}, {"name", "Duplicate Alex"},
                    {"pos", {{"x", 2.0}, {"y", 1.0}, {"z", 0.0}}}}
            })}
        };
    };

    transport.push({network::NetworkEventType::Message,
        makeMessage(network::ServerMessageType::Welcome, welcome()), {}});
    session.update(0.0, InputState{});
    assert(session.joinedRoom());
    assert(session.networkStatus() == "Connected");
    assert(session.remotePlayers().size() == 1);
    assert(session.remotePlayers().front().id == 11);
    assert(session.remotePlayers().front().name == "Alex");

    transport.connectionState = network::ConnectionState::Reconnecting;
    transport.push({network::NetworkEventType::Reconnecting, std::nullopt,
        "Temporary network loss", 2, 2000});
    session.update(0.0, InputState{});
    assert(!session.joinedRoom());
    assert(!session.chatAvailable());
    assert(session.remotePlayers().empty());
    assert(session.networkStatus().find("Reconnecting (attempt 2") == 0);

    transport.connectionState = network::ConnectionState::Connected;
    transport.push({network::NetworkEventType::Connected, std::nullopt,
        "Connection restored; rejoining room."});
    session.update(0.0, InputState{});
    assert(transport.joinedName == "Builder");
    assert(session.networkStatus() == "Reconnected; rejoining room");

    transport.push({network::NetworkEventType::Message,
        makeMessage(network::ServerMessageType::Welcome, welcome()), {}});
    session.update(0.0, InputState{});
    assert(session.joinedRoom());
    assert(session.networkStatus() == "Connected");
    assert(session.remotePlayers().size() == 1);

    transport.connectionState = network::ConnectionState::Disconnected;
    transport.push({network::NetworkEventType::Disconnected, std::nullopt,
        "Server closed the room connection (4004)", 0, 0});
    session.update(0.0, InputState{});
    assert(!session.joinedRoom());
    assert(!session.chatAvailable());
    assert(session.remotePlayers().empty());
    assert(session.networkStatus() == "Disconnected");
}


void testCheckpointActivationNotifiesPlayerAndUpdatesRespawnPoint() {
    FakeTransport transport;
    BlockyardMap map;
    MapPart spawn;
    spawn.kind = "spawn";
    spawn.x = 10.0F;
    spawn.y = 0.5F;
    spawn.z = 0.0F;
    spawn.width = 4.0F;
    spawn.height = 1.0F;
    spawn.depth = 4.0F;
    MapPart checkpoint;
    checkpoint.kind = "checkpoint";
    checkpoint.x = 0.0F;
    checkpoint.y = 0.5F;
    checkpoint.z = 0.0F;
    checkpoint.width = 4.0F;
    checkpoint.height = 1.0F;
    checkpoint.depth = 4.0F;
    map.parts = {spawn, checkpoint};

    GameSession session(map, transport, "CheckpointTester");
    for (int frame = 0; frame < 90; ++frame) {
        session.update(1.0 / 60.0, InputState{.directionX = -1.0});
    }

    assert(std::abs(session.player().respawn[0]) < 1e-6);
    assert(std::abs(session.player().respawn[1] - 1.05) < 1e-6);
    assert(std::abs(session.player().respawn[2]) < 1e-6);

    const auto messages = session.chatMessages();
    int activationMessages = 0;
    for (const auto& message : messages) {
        if (message.text == "Checkpoint activated. You will respawn here.") {
            ++activationMessages;
            assert(message.system);
        }
    }
    assert(activationMessages == 1);
}

void testFallRespawnUsesServerSpawnAndPublishesImmediately() {
    FakeTransport transport;
    transport.connectionState = network::ConnectionState::Connected;
    BlockyardMap emptyWorld;
    emptyWorld.baseplate = false;
    GameSession session(emptyWorld, transport, "Faller");

    transport.push({network::NetworkEventType::Connected, std::nullopt,
        "WebSocket connection opened."});
    session.update(0.0, InputState{});

    const nlohmann::json welcome{
        {"id", 7},
        {"world", {{"baseplate", false}}},
        {"blocks", nlohmann::json::array()},
        {"spawn", {{"x", 5.0}, {"y", 3.0}, {"z", 6.0}}},
        {"players", nlohmann::json::array()}
    };
    transport.push({network::NetworkEventType::Message,
        makeMessage(network::ServerMessageType::Welcome, welcome), {}});
    session.update(0.0, InputState{});
    assert(session.joinedRoom());
    assert(session.player().x == 5.0);
    assert(session.player().y == 3.0);
    assert(session.player().z == 6.0);

    const int sendsBeforeFall = transport.stateMessages;
    for (int frame = 0; frame < 240 && session.player().deaths == 0; ++frame) {
        session.update(1.0 / 60.0, InputState{});
    }

    assert(session.player().deaths == 1);
    assert(std::abs(session.player().x - 5.0) < 1e-9);
    assert(std::abs(session.player().y - 3.0) < 1e-9);
    assert(std::abs(session.player().z - 6.0) < 1e-9);
    assert(transport.stateMessages > sendsBeforeFall);
    assert(std::abs(transport.lastStateX - 5.0) < 1e-9);
    assert(std::abs(transport.lastStateY - 3.0) < 1e-9);
    assert(std::abs(transport.lastStateZ - 6.0) < 1e-9);
    assert(transport.lastStateAnimation == 0.0);
    assert(!transport.lastStateFlying);
    assert(!session.chatMessages().empty());
    assert(session.chatMessages().back().text ==
        "You respawned at your current checkpoint.");
}

} // namespace

int main() {
    testPlatformNeutralMovementAndInputBlocking();
    testConnectionWelcomePlayersAndCorrection();
    testStableIdentitySurvivesReconnectWhenServerReissuesIt();
    testAuthoritativeRosterSnapshotsAndMembershipEvents();
    testReconnectStatusAndWelcomeRosterDeduplication();
    testCheckpointActivationNotifiesPlayerAndUpdatesRespawnPoint();
    testFallRespawnUsesServerSpawnAndPublishesImmediately();
    testChatAndMapEventsStayInSharedRuntime();
    std::cout << "All Blockyard shared runtime tests passed.\n";
    return 0;
}
