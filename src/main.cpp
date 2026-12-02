#include "blockyard/game/physics.hpp"
#include "blockyard/map.hpp"
#include "blockyard/network/client.hpp"
#include "blockyard/renderer.hpp"

#include <raylib.h>

#include <algorithm>
#include <array>
#include <cmath>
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
        int ownPlayerId = -1;
        std::map<int, blockyard::RemotePlayer> remotePlayers;

        while (!WindowShouldClose()) {
            const float frameTime = std::min(GetFrameTime(), 0.1F);
            accumulator += static_cast<double>(frameTime);
            networkAccumulator += static_cast<double>(frameTime);

            for (const auto& event : network.pollEvents()) {
                if (event.type == blockyard::network::NetworkEventType::Connected) {
                    networkStatus = "Joining";
                    joinedRoom = false;
                    if (!network.sendJoin(playerName)) networkStatus = "Join send failed";
                } else if (event.type == blockyard::network::NetworkEventType::Disconnected) {
                    networkStatus = "Disconnected";
                    joinedRoom = false;
                    ownPlayerId = -1;
                    remotePlayers.clear();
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
                            std::cout << "[chat] " << payload.at("text").get<std::string>() << '\n';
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

            blockyard::game::Input input;
            input.directionX = (IsKeyDown(KEY_D) ? 1.0 : 0.0) -
                               (IsKeyDown(KEY_A) ? 1.0 : 0.0);
            input.directionZ = (IsKeyDown(KEY_W) ? 1.0 : 0.0) -
                               (IsKeyDown(KEY_S) ? 1.0 : 0.0);
            jumpPending = jumpPending || IsKeyPressed(KEY_SPACE);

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

            if (network.state() == blockyard::network::ConnectionState::Connecting) {
                networkStatus = "Connecting";
            }
            renderer.draw(map, player, frameTime, remoteList, networkStatus);
        }
    } catch (const std::exception& error) {
        std::cerr << "Renderer error: " << error.what() << '\n';
        exitCode = 1;
    }

    network.disconnect();
    CloseWindow();
    return exitCode;
}
