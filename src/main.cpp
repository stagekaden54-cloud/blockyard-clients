#include "blockyard/game/physics.hpp"
#include "blockyard/map.hpp"
#include "blockyard/network/client.hpp"
#include "blockyard/renderer.hpp"

#include <raylib.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <deque>
#include <exception>
#include <iostream>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace {

[[nodiscard]] blockyard::game::MapPart toPhysicsPart(const blockyard::MapPart& source) {
    using blockyard::game::MapPart;
    using blockyard::game::PartKind;
    using blockyard::game::PartShape;

    MapPart part;
    if (source.kind == "lava") part.kind = PartKind::Lava;
    else if (source.kind == "spawn") part.kind = PartKind::Spawn;
    else if (source.kind == "checkpoint") part.kind = PartKind::Checkpoint;
    else if (source.kind == "coin") part.kind = PartKind::Coin;
    else if (source.kind == "jump") part.kind = PartKind::Jump;
    else if (source.kind == "teleport") part.kind = PartKind::Teleport;
    else if (source.kind == "finish") part.kind = PartKind::Finish;
    else part.kind = PartKind::Block;

    if (source.shape == "wedge") part.shape = PartShape::Wedge;
    else if (source.shape == "cyl") part.shape = PartShape::Cylinder;
    else part.shape = PartShape::Box;

    part.x = source.x;
    part.y = source.y;
    part.z = source.z;
    part.width = source.width;
    part.height = source.height;
    part.depth = source.depth;
    part.rotationDegrees = source.rotationDegrees;
    return part;
}

[[nodiscard]] bool readRemotePlayer(
    const nlohmann::json& value,
    blockyard::RemotePlayer& result,
    bool requireIdentity
) {
    try {
        if (!value.is_object() || !value.contains("id") || !value.at("id").is_number_integer() ||
            !value.contains("pos") || !value.at("pos").is_object()) return false;
        const auto& position = value.at("pos");
        if (!position.contains("x") || !position.at("x").is_number() ||
            !position.contains("y") || !position.at("y").is_number() ||
            !position.contains("z") || !position.at("z").is_number()) return false;

        result.id = value.at("id").get<int>();
        result.x = position.at("x").get<double>();
        result.y = position.at("y").get<double>();
        result.z = position.at("z").get<double>();
        result.rotationY = value.value("rotY", 0.0);
        result.moving = value.value("anim", 0.0) > 0.0;
        if (requireIdentity) {
            result.name = value.value("name", std::string("Player"));
            result.color = value.value("color", std::string("#3696d2"));
        }
        return true;
    } catch (const nlohmann::json::exception&) {
        return false;
    }
}

[[nodiscard]] std::string sanitizeChatText(const std::string& source) {
    std::string result;
    result.reserve(std::min(source.size(), blockyard::network::kMaximumChatMessageBytes));
    for (const unsigned char character : source) {
        if (character < 0x20 || character == 0x7f) continue;
        if (result.size() >= blockyard::network::kMaximumChatMessageBytes) break;
        result.push_back(static_cast<char>(character));
    }
    return result;
}

[[nodiscard]] bool appendChatCodepoint(std::string& value, int codepoint) {
    if (codepoint < 0x20 || (codepoint >= 0x7f && codepoint <= 0x9f) ||
        codepoint > 0x10ffff || (codepoint >= 0xd800 && codepoint <= 0xdfff)) {
        return false;
    }

    char encoded[4]{};
    std::size_t length = 0;
    if (codepoint <= 0x7f) {
        encoded[0] = static_cast<char>(codepoint);
        length = 1;
    } else if (codepoint <= 0x7ff) {
        encoded[0] = static_cast<char>(0xc0 | (codepoint >> 6));
        encoded[1] = static_cast<char>(0x80 | (codepoint & 0x3f));
        length = 2;
    } else if (codepoint <= 0xffff) {
        encoded[0] = static_cast<char>(0xe0 | (codepoint >> 12));
        encoded[1] = static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f));
        encoded[2] = static_cast<char>(0x80 | (codepoint & 0x3f));
        length = 3;
    } else {
        encoded[0] = static_cast<char>(0xf0 | (codepoint >> 18));
        encoded[1] = static_cast<char>(0x80 | ((codepoint >> 12) & 0x3f));
        encoded[2] = static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f));
        encoded[3] = static_cast<char>(0x80 | (codepoint & 0x3f));
        length = 4;
    }

    if (value.size() + length > blockyard::network::kMaximumChatMessageBytes) return false;
    value.append(encoded, length);
    return true;
}

void removeLastChatCodepoint(std::string& value) {
    if (value.empty()) return;
    std::size_t start = value.size() - 1;
    while (start > 0 &&
           (static_cast<unsigned char>(value[start]) & 0xc0) == 0x80) {
        --start;
    }
    value.resize(start);
}

[[nodiscard]] std::string trimChatText(std::string value) {
    const auto first = std::find_if_not(value.begin(), value.end(), [](unsigned char character) {
        return std::isspace(character) != 0;
    });
    const auto last = std::find_if_not(value.rbegin(), value.rend(), [](unsigned char character) {
        return std::isspace(character) != 0;
    }).base();
    if (first >= last) return {};
    return std::string(first, last);
}

void addChatLine(std::deque<blockyard::ChatMessageLine>& messages, blockyard::ChatMessageLine line) {
    if (line.text.empty()) return;
    constexpr std::size_t maximumHistory = 40;
    if (messages.size() >= maximumHistory) messages.pop_front();
    messages.push_back(std::move(line));
}

} // namespace

int main(int argc, char** argv) {
    std::string mapPath = "assets/maps/starter.json";
    std::string endpoint;
    std::string playerName = "Builder";
    bool allowInsecureLocalhost = false;

    for (int index = 1; index < argc; ++index) {
        const std::string argument = argv[index] != nullptr ? argv[index] : "";
        if (argument == "--map" && index + 1 < argc) mapPath = argv[++index];
        else if (argument == "--endpoint" && index + 1 < argc) endpoint = argv[++index];
        else if (argument == "--name" && index + 1 < argc) playerName = argv[++index];
        else if (argument == "--allow-insecure-localhost") allowInsecureLocalhost = true;
        else if (argument == "--help") {
            std::cout << "Blockyard client options:\n"
                      << "  --map <path>       Local map JSON file\n"
                      << "  --endpoint <url>   WebSocket URL, e.g. wss://host/ws?world=starter-yard\n"
                      << "  --name <name>      Multiplayer display name (1-16 safe characters)\n"
                      << "  --allow-insecure-localhost  Permit ws:// only for localhost development\n";
            return 0;
        } else {
            std::cerr << "Unknown or incomplete option: " << argument << '\n';
            return 2;
        }
    }

    blockyard::BlockyardMap map;
    try {
        map = blockyard::loadMapFromJson(mapPath);
    } catch (const std::exception& error) {
        std::cerr << "Map load warning: " << error.what()
                  << "\nFalling back to the built-in starter map.\n";
        map = blockyard::makeStarterMap();
    }

    std::vector<blockyard::game::MapPart> physicsParts;
    physicsParts.reserve(map.parts.size());
    for (const auto& part : map.parts) physicsParts.push_back(toPhysicsPart(part));

    blockyard::game::World world = blockyard::game::buildWorld(physicsParts, map.baseplate);
    blockyard::game::Player player = blockyard::game::createPlayer(world);
    std::array<double, 3> roomSpawn = world.spawn;

    blockyard::network::Client network;
    std::string networkStatus = "Offline";
    if (!endpoint.empty()) {
        blockyard::network::ConnectOptions options;
        options.endpoint = endpoint;
        options.allowInsecureLocalhost = allowInsecureLocalhost;
        std::string error;
        if (!network.connect(options, &error)) {
            std::cerr << "Networking disabled: " << error << '\n';
            networkStatus = "Invalid endpoint";
        } else {
            networkStatus = "Connecting";
        }
    }

    SetConfigFlags(FLAG_VSYNC_HINT | FLAG_MSAA_4X_HINT);
    InitWindow(1280, 800, "Blockyard Windows - Native C++ Client");
    if (!IsWindowReady()) {
        std::cerr << "Could not initialize the Blockyard window.\n";
        network.disconnect();
        return 1;
    }
    SetTargetFPS(60);
    SetExitKey(KEY_NULL);

    int exitCode = 0;
    try {
        blockyard::Renderer renderer;
        constexpr double fixedStep = 1.0 / 60.0;
        constexpr double networkStep = 1.0 / 15.0;
        double accumulator = 0.0;
        double networkAccumulator = 0.0;
        bool jumpPending = false;
        bool joinedRoom = false;
        bool chatInputActive = false;
        std::string chatDraft;
        int ownPlayerId = -1;
        std::map<int, blockyard::RemotePlayer> remotePlayers;
        std::deque<blockyard::ChatMessageLine> chatHistory;

        while (!WindowShouldClose()) {
            const float frameTime = std::min(GetFrameTime(), 0.1F);
            accumulator += static_cast<double>(frameTime);
            networkAccumulator += static_cast<double>(frameTime);

            for (const auto& event : network.pollEvents()) {
                if (event.type == blockyard::network::NetworkEventType::Connected) {
                    const bool wasReconnecting = event.detail.rfind("Connection restored", 0) == 0;
                    networkStatus = wasReconnecting ? "Reconnected; rejoining room" : "Joining";
                    joinedRoom = false;
                    ownPlayerId = -1;
                    remotePlayers.clear();
                    chatInputActive = false;
                    chatDraft.clear();
                    networkAccumulator = 0.0;
                    if (wasReconnecting) {
                        addChatLine(chatHistory, {"System", "Connection restored. Rejoining room...", true});
                    }
                    if (!network.sendJoin(playerName)) networkStatus = "Join send failed";
                } else if (event.type == blockyard::network::NetworkEventType::Reconnecting) {
                    const bool wasInRoom = joinedRoom;
                    joinedRoom = false;
                    ownPlayerId = -1;
                    remotePlayers.clear();
                    chatInputActive = false;
                    chatDraft.clear();
                    jumpPending = false;
                    networkAccumulator = 0.0;
                    networkStatus = "Reconnecting";
                    if (event.retryCount > 0) {
                        const std::uint32_t waitSeconds =
                            (event.retryWaitMilliseconds + 999U) / 1000U;
                        networkStatus += " (attempt " + std::to_string(event.retryCount) +
                            ", next retry in about " + std::to_string(waitSeconds) + "s)";
                    }
                    if (wasInRoom) {
                        addChatLine(chatHistory, {"System", "Connection lost. Reconnecting...", true});
                    }
                    if (!event.detail.empty()) {
                        std::cerr << "Network reconnect: " << event.detail << '\n';
                    }
                } else if (event.type == blockyard::network::NetworkEventType::Disconnected) {
                    const bool wasInRoom = joinedRoom;
                    networkStatus = event.detail.empty() ? "Disconnected" : event.detail;
                    joinedRoom = false;
                    chatInputActive = false;
                    chatDraft.clear();
                    ownPlayerId = -1;
                    remotePlayers.clear();
                    jumpPending = false;
                    if (wasInRoom) {
                        addChatLine(chatHistory, {"System", "Disconnected from the room.", true});
                    }
                } else if (event.type == blockyard::network::NetworkEventType::Error) {
                    networkStatus = "Network error";
                    std::cerr << "Network error: " << event.detail << '\n';
                } else if (event.message.has_value()) {
                    const auto& message = *event.message;
                    const auto& payload = message.payload;
                    switch (message.type) {
                    case blockyard::network::ServerMessageType::Welcome: {
                        try {
                            blockyard::loadServerWorld(map, payload);
                            physicsParts.clear();
                            physicsParts.reserve(map.parts.size());
                            for (const auto& part : map.parts) physicsParts.push_back(toPhysicsPart(part));
                            world = blockyard::game::buildWorld(physicsParts, map.baseplate);
                        } catch (const std::exception& error) {
                            networkStatus = "Map sync failed";
                            std::cerr << "Could not load server world: " << error.what() << '\n';
                            joinedRoom = false;
                            break;
                        }
                        ownPlayerId = payload.value("id", -1);
                        networkStatus = "Connected";
                        if (payload.contains("spawn") && payload.at("spawn").is_object()) {
                            const auto& spawn = payload.at("spawn");
                            if (spawn.contains("x") && spawn.contains("y") && spawn.contains("z") &&
                                spawn.at("x").is_number() && spawn.at("y").is_number() && spawn.at("z").is_number()) {
                                player.x = spawn.at("x").get<double>();
                                player.y = spawn.at("y").get<double>();
                                player.z = spawn.at("z").get<double>();
                                player.respawn = {player.x, player.y, player.z};
                                roomSpawn = player.respawn;
                                world.spawn = roomSpawn;
                                player.verticalVelocity = 0.0;
                            }
                        }
                        remotePlayers.clear();
                        if (payload.contains("players") && payload.at("players").is_array()) {
                            for (const auto& item : payload.at("players")) {
                                blockyard::RemotePlayer remote;
                                if (readRemotePlayer(item, remote, true)) remotePlayers[remote.id] = std::move(remote);
                            }
                        }
                        joinedRoom = true;
                        break;
                    }
                    case blockyard::network::ServerMessageType::Players:
                        if (payload.contains("list") && payload.at("list").is_array()) {
                            for (const auto& item : payload.at("list")) {
                                blockyard::RemotePlayer remote;
                                if (!readRemotePlayer(item, remote, false) || remote.id == ownPlayerId) continue;
                                const auto found = remotePlayers.find(remote.id);
                                if (found != remotePlayers.end()) {
                                    remote.name = found->second.name;
                                    remote.color = found->second.color;
                                } else {
                                    remote.name = "Player";
                                    remote.color = "#3696d2";
                                }
                                remotePlayers[remote.id] = std::move(remote);
                            }
                        }
                        break;
                    case blockyard::network::ServerMessageType::PlayerJoined:
                        if (payload.contains("player")) {
                            blockyard::RemotePlayer remote;
                            if (readRemotePlayer(payload.at("player"), remote, true) && remote.id != ownPlayerId) {
                                remotePlayers[remote.id] = std::move(remote);
                            }
                        }
                        break;
                    case blockyard::network::ServerMessageType::PlayerLeft:
                        remotePlayers.erase(payload.value("id", -1));
                        break;
                    case blockyard::network::ServerMessageType::Chat:
                        if (payload.contains("text") && payload.at("text").is_string()) {
                            blockyard::ChatMessageLine line;
                            line.text = sanitizeChatText(payload.at("text").get<std::string>());
                            line.system = payload.contains("system") && payload.at("system").is_boolean() &&
                                          payload.at("system").get<bool>();
                            if (!line.system && payload.contains("from") && payload.at("from").is_string()) {
                                line.sender = sanitizeChatText(payload.at("from").get<std::string>());
                            }
                            if (!line.system && line.sender.empty()) line.sender = "Player";
                            addChatLine(chatHistory, std::move(line));
                        }
                        break;
                    case blockyard::network::ServerMessageType::StateAck:
                        if (payload.contains("accepted") && payload.at("accepted").is_boolean() &&
                            !payload.at("accepted").get<bool>() &&
                            payload.contains("pos") && payload.at("pos").is_object()) {
                            const auto& authoritative = payload.at("pos");
                            if (authoritative.contains("x") && authoritative.contains("y") &&
                                authoritative.contains("z") && authoritative.at("x").is_number() &&
                                authoritative.at("y").is_number() && authoritative.at("z").is_number()) {
                                player.x = authoritative.at("x").get<double>();
                                player.y = authoritative.at("y").get<double>();
                                player.z = authoritative.at("z").get<double>();
                                if (payload.contains("rotY") && payload.at("rotY").is_number()) {
                                    player.yaw = payload.at("rotY").get<double>();
                                }
                                player.verticalVelocity = 0.0;
                                player.onGround = false;
                                jumpPending = false;
                                networkStatus = "Position corrected by server";
                            }
                        }
                        break;
                    case blockyard::network::ServerMessageType::Error:
                        networkStatus = payload.value("message", std::string("Server rejected connection"));
                        std::cerr << "Server message: " << networkStatus << '\n';
                        break;
                    case blockyard::network::ServerMessageType::BlockSet:
                    case blockyard::network::ServerMessageType::BlockRemoved:
                    case blockyard::network::ServerMessageType::Blocks:
                        if (blockyard::applyServerBlockEvent(map, payload)) {
                            physicsParts.clear();
                            physicsParts.reserve(map.parts.size());
                            for (const auto& part : map.parts) physicsParts.push_back(toPhysicsPart(part));
                            world = blockyard::game::buildWorld(physicsParts, map.baseplate);
                            world.spawn = roomSpawn;
                        } else {
                            networkStatus = "Invalid map update";
                            std::cerr << "Ignored an invalid server block update.\n";
                        }
                        break;
                    case blockyard::network::ServerMessageType::WorldMeta:
                        if (payload.contains("world") && payload.at("world").is_object()) {
                            const auto& metadata = payload.at("world");
                            if (metadata.contains("baseplate") && metadata.at("baseplate").is_boolean()) {
                                map.baseplate = metadata.at("baseplate").get<bool>();
                            }
                            if (metadata.contains("ground")) {
                                if (metadata.at("ground").is_string()) {
                                    const auto ground = metadata.at("ground").get<std::string>();
                                    if (ground.size() == 7 && ground.front() == '#') map.baseColor = ground;
                                } else if (metadata.at("ground").is_null()) {
                                    map.baseColor = "#5a8f4e";
                                }
                            }
                            if (metadata.contains("spawn") && metadata.at("spawn").is_object()) {
                                const auto& spawn = metadata.at("spawn");
                                if (spawn.contains("x") && spawn.contains("y") && spawn.contains("z") &&
                                    spawn.at("x").is_number() && spawn.at("y").is_number() && spawn.at("z").is_number()) {
                                    player.respawn = {spawn.at("x").get<double>(), spawn.at("y").get<double>(),
                                                      spawn.at("z").get<double>()};
                                    roomSpawn = player.respawn;
                                }
                            }
                            physicsParts.clear();
                            physicsParts.reserve(map.parts.size());
                            for (const auto& part : map.parts) physicsParts.push_back(toPhysicsPart(part));
                            world = blockyard::game::buildWorld(physicsParts, map.baseplate);
                            world.spawn = roomSpawn;
                        }
                        break;
                    case blockyard::network::ServerMessageType::Unknown:
                        break;
                    }
                }
            }

            const bool chatAvailable = joinedRoom &&
                network.state() == blockyard::network::ConnectionState::Connected;
            bool blockGameplayInput = chatInputActive;
            if (!chatInputActive && chatAvailable && IsKeyPressed(KEY_ENTER)) {
                chatInputActive = true;
                blockGameplayInput = true;
                chatDraft.clear();
            } else if (chatInputActive) {
                blockGameplayInput = true;
                if (IsKeyPressed(KEY_ESCAPE)) {
                    chatInputActive = false;
                    chatDraft.clear();
                } else if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) {
                    const std::string outgoing = trimChatText(chatDraft);
                    if (!outgoing.empty() && !network.sendChat(outgoing)) {
                        addChatLine(chatHistory, {"System", "Message could not be sent.", true});
                    }
                    chatInputActive = false;
                    chatDraft.clear();
                } else {
                    if (IsKeyPressed(KEY_BACKSPACE)) removeLastChatCodepoint(chatDraft);
                    int character = GetCharPressed();
                    while (character > 0) {
                        (void)appendChatCodepoint(chatDraft, character);
                        character = GetCharPressed();
                    }
                }
            }

            blockyard::game::Input input;
            if (!blockGameplayInput) {
                input.directionX = (IsKeyDown(KEY_D) ? 1.0 : 0.0) -
                                   (IsKeyDown(KEY_A) ? 1.0 : 0.0);
                input.directionZ = (IsKeyDown(KEY_W) ? 1.0 : 0.0) -
                                   (IsKeyDown(KEY_S) ? 1.0 : 0.0);
                jumpPending = jumpPending || IsKeyPressed(KEY_SPACE);
            } else {
                jumpPending = false;
            }
            while (accumulator >= fixedStep) {
                input.jump = jumpPending;
                (void)blockyard::game::stepPlayer(player, world, input, fixedStep);
                jumpPending = false;
                accumulator -= fixedStep;
            }

            if (joinedRoom && network.state() == blockyard::network::ConnectionState::Connected &&
                networkAccumulator >= networkStep) {
                const double movement = std::hypot(input.directionX, input.directionZ);
                (void)network.sendState(
                    player.x, player.y, player.z, player.yaw,
                    movement > 0.05 ? 1.0 : 0.0, false
                );
                networkAccumulator = 0.0;
            }

            std::vector<blockyard::RemotePlayer> remoteList;
            remoteList.reserve(remotePlayers.size());
            for (const auto& [id, remote] : remotePlayers) {
                (void)id;
                remoteList.push_back(remote);
            }

            const std::vector<blockyard::ChatMessageLine> chatList(chatHistory.begin(), chatHistory.end());
            if (network.state() == blockyard::network::ConnectionState::Connecting) {
                networkStatus = "Connecting";
            } else if (network.state() == blockyard::network::ConnectionState::Reconnecting &&
                       networkStatus.rfind("Reconnecting", 0) != 0) {
                networkStatus = "Reconnecting";
            }
            renderer.draw(map, player, frameTime, remoteList, networkStatus,
                          chatList, chatAvailable, chatInputActive, chatDraft);
        }
    } catch (const std::exception& error) {
        std::cerr << "Renderer error: " << error.what() << '\n';
        exitCode = 1;
    }

    network.disconnect();
    CloseWindow();
    return exitCode;
}
