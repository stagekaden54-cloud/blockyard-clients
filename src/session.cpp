#include "blockyard/session.hpp"
#include "blockyard/platform_identity.hpp"
#include "blockyard/player_identity.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <exception>
#include <utility>

namespace blockyard {
namespace {

[[nodiscard]] game::MapPart toPhysicsPart(const MapPart& source) {
    using game::MapPart;
    using game::PartKind;
    using game::PartShape;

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
    RemotePlayer& result,
    bool requireIdentity
) {
    try {
        if (!value.is_object() || !value.contains("id") ||
            !value.at("id").is_number_integer() ||
            !value.contains("pos") || !value.at("pos").is_object()) {
            return false;
        }

        const auto& position = value.at("pos");
        if (!position.contains("x") || !position.at("x").is_number() ||
            !position.contains("y") || !position.at("y").is_number() ||
            !position.contains("z") || !position.at("z").is_number()) {
            return false;
        }

        result.id = value.at("id").get<int>();
        result.x = position.at("x").get<double>();
        result.y = position.at("y").get<double>();
        result.z = position.at("z").get<double>();
        result.rotationY = value.value("rotY", 0.0);
        result.moving = value.value("anim", 0.0) > 0.0;
        result.platform = value.contains("platform") && value.at("platform").is_string()
            ? platform::normalizeReported(value.at("platform").get<std::string>())
            : "Unknown";
        result.identityId = value.contains("userId") && value.at("userId").is_string()
            ? identity::normalizeStableId(value.at("userId").get<std::string>())
            : std::string{};
        result.identityStable = !result.identityId.empty();

        if (!std::isfinite(result.x) || !std::isfinite(result.y) ||
            !std::isfinite(result.z) || !std::isfinite(result.rotationY)) {
            return false;
        }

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
    result.reserve(std::min(source.size(), network::kMaximumChatMessageBytes));
    for (const unsigned char character : source) {
        if (character < 0x20 || character == 0x7f) continue;
        if (result.size() >= network::kMaximumChatMessageBytes) break;
        result.push_back(static_cast<char>(character));
    }
    return result;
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

} // namespace

GameSession::GameSession(
    BlockyardMap initialMap,
    network::Transport& transport,
    std::string playerName
)
    : map_(std::move(initialMap)),
      transport_(transport),
      playerName_(std::move(playerName)) {
    std::vector<game::MapPart> physicsParts;
    physicsParts.reserve(map_.parts.size());
    for (const auto& part : map_.parts) {
        physicsParts.push_back(toPhysicsPart(part));
    }

    world_ = game::buildWorld(physicsParts, map_.baseplate);
    roomSpawn_ = world_.spawn;
    player_ = game::createPlayer(world_);

    switch (transport_.state()) {
    case network::ConnectionState::Connecting:
        networkStatus_ = "Connecting";
        break;
    case network::ConnectionState::Connected:
        networkStatus_ = "Joining";
        break;
    case network::ConnectionState::Reconnecting:
        networkStatus_ = "Reconnecting";
        break;
    case network::ConnectionState::Disconnected:
    case network::ConnectionState::Closing:
        networkStatus_ = "Offline";
        break;
    }
}

void GameSession::update(double frameDeltaSeconds, const InputState& input) {
    processNetworkEvents();

    if (!std::isfinite(frameDeltaSeconds) || frameDeltaSeconds <= 0.0) {
        frameDeltaSeconds = 0.0;
    } else {
        frameDeltaSeconds = std::min(frameDeltaSeconds, 0.1);
    }

    physicsAccumulator_ += frameDeltaSeconds;
    networkAccumulator_ += frameDeltaSeconds;

    if (!input.gameplayEnabled) {
        jumpPending_ = false;
    } else if (input.jumpPressed) {
        jumpPending_ = true;
    }

    const double directionX = input.gameplayEnabled
        ? std::clamp(input.directionX, -1.0, 1.0) : 0.0;
    const double directionZ = input.gameplayEnabled
        ? std::clamp(input.directionZ, -1.0, 1.0) : 0.0;

    constexpr double fixedStep = 1.0 / 60.0;
    bool respawnedThisFrame = false;
    while (physicsAccumulator_ >= fixedStep) {
        const game::Input stepInput{
            .directionX = respawnedThisFrame ? 0.0 : directionX,
            .directionZ = respawnedThisFrame ? 0.0 : directionZ,
            .jump = !respawnedThisFrame && jumpPending_
        };
        const game::StepEvents events =
            game::stepPlayer(player_, world_, stepInput, fixedStep);
        jumpPending_ = false;
        physicsAccumulator_ -= fixedStep;
        if (events.died) {
            respawnedThisFrame = true;
            physicsAccumulator_ = 0.0;
            addChatLine({"System", "You respawned at your current checkpoint.", true});
            break;
        }
        if (events.checkpoint.has_value()) {
            addChatLine({"System", "Checkpoint activated. You will respawn here.", true});
        }
    }

    const bool canSendState = joinedRoom_ &&
        transport_.state() == network::ConnectionState::Connected;
    if (respawnedThisFrame && canSendState) {
        // Publish the spawn position immediately so the server never receives
        // a delayed pre-respawn position from the normal 15 Hz update path.
        (void)transport_.sendState(
            player_.x, player_.y, player_.z, player_.yaw, 0.0, false
        );
        networkAccumulator_ = 0.0;
    } else if (canSendState &&
        networkAccumulator_ >= 1.0 / 15.0) {
        const double movement = std::hypot(directionX, directionZ);
        (void)transport_.sendState(
            player_.x,
            player_.y,
            player_.z,
            player_.yaw,
            movement > 0.05 ? 1.0 : 0.0,
            false
        );
        networkAccumulator_ = 0.0;
    }

    if (transport_.state() == network::ConnectionState::Connecting) {
        networkStatus_ = "Connecting";
    } else if (transport_.state() == network::ConnectionState::Reconnecting &&
               networkStatus_.rfind("Reconnecting", 0) != 0) {
        networkStatus_ = "Reconnecting";
    }
}

bool GameSession::sendChat(const std::string& text) {
    const std::string outgoing = trimChatText(text);
    if (outgoing.empty()) return true;

    if (!chatAvailable() || !transport_.sendChat(outgoing)) {
        addChatLine({"System", "Message could not be sent.", true});
        return false;
    }
    return true;
}

const BlockyardMap& GameSession::map() const noexcept {
    return map_;
}

const game::Player& GameSession::player() const noexcept {
    return player_;
}

std::vector<RemotePlayer> GameSession::remotePlayers() const {
    std::vector<RemotePlayer> result;
    result.reserve(remotePlayers_.size());
    for (const auto& [id, remote] : remotePlayers_) {
        (void)id;
        result.push_back(remote);
    }
    return result;
}

std::vector<ChatMessageLine> GameSession::chatMessages() const {
    return {chatHistory_.begin(), chatHistory_.end()};
}

bool GameSession::joinedRoom() const noexcept {
    return joinedRoom_;
}

bool GameSession::chatAvailable() const noexcept {
    return joinedRoom_ &&
        transport_.state() == network::ConnectionState::Connected;
}

const std::string& GameSession::networkStatus() const noexcept {
    return networkStatus_;
}

const std::string& GameSession::playerIdentityId() const noexcept {
    return playerIdentityId_;
}

void GameSession::processNetworkEvents() {
    for (const auto& event : transport_.pollEvents()) {
        if (event.type == network::NetworkEventType::Connected) {
            const bool wasReconnecting =
                event.detail.rfind("Connection restored", 0) == 0;
            networkStatus_ = wasReconnecting
                ? "Reconnected; rejoining room" : "Joining";
            joinedRoom_ = false;
            ownPlayerId_ = -1;
            playerIdentityId_.clear();
            remotePlayers_.clear();
            jumpPending_ = false;
            networkAccumulator_ = 0.0;
            if (wasReconnecting) {
                addChatLine({"System", "Connection restored. Rejoining room...", true});
            }
            if (!transport_.sendJoin(playerName_)) {
                networkStatus_ = "Disconnected";
                addChatLine({"System", "Could not send the room join request.", true});
            }
        } else if (event.type == network::NetworkEventType::Reconnecting) {
            const bool wasInRoom = joinedRoom_;
            joinedRoom_ = false;
            ownPlayerId_ = -1;
            playerIdentityId_.clear();
            remotePlayers_.clear();
            jumpPending_ = false;
            networkAccumulator_ = 0.0;
            networkStatus_ = "Reconnecting";

            if (event.retryCount > 0) {
                const std::uint32_t waitSeconds =
                    (event.retryWaitMilliseconds + 999U) / 1000U;
                networkStatus_ += " (attempt " + std::to_string(event.retryCount) +
                    ", next retry in about " + std::to_string(waitSeconds) + "s)";
            }
            if (wasInRoom) {
                addChatLine({"System", "Connection lost. Reconnecting...", true});
            }
        } else if (event.type == network::NetworkEventType::Disconnected) {
            const bool wasInRoom = joinedRoom_;
            networkStatus_ = "Disconnected";
            joinedRoom_ = false;
            ownPlayerId_ = -1;
            playerIdentityId_.clear();
            remotePlayers_.clear();
            jumpPending_ = false;
            networkAccumulator_ = 0.0;
            if (wasInRoom) {
                addChatLine({"System", "Disconnected from the room.", true});
            }
            if (!event.detail.empty()) {
                addChatLine({"System", event.detail, true});
            }
        } else if (event.type == network::NetworkEventType::Error) {
            networkStatus_ = "Network error";
        } else if (event.message.has_value()) {
            const auto& message = *event.message;
            const auto& payload = message.payload;

            switch (message.type) {
            case network::ServerMessageType::Welcome: {
                try {
                    loadServerWorld(map_, payload);
                    rebuildWorld();
                } catch (const std::exception&) {
                    networkStatus_ = "Map sync failed";
                    joinedRoom_ = false;
                    break;
                }

                ownPlayerId_ = payload.value("id", -1);
                playerIdentityId_ = payload.contains("userId") && payload.at("userId").is_string()
                    ? identity::normalizeStableId(payload.at("userId").get<std::string>())
                    : std::string{};
                networkStatus_ = "Connected";
                if (payload.contains("spawn") && payload.at("spawn").is_object()) {
                    const auto& spawn = payload.at("spawn");
                    if (spawn.contains("x") && spawn.contains("y") && spawn.contains("z") &&
                        spawn.at("x").is_number() && spawn.at("y").is_number() &&
                        spawn.at("z").is_number() &&
                        std::isfinite(spawn.at("x").get<double>()) &&
                        std::isfinite(spawn.at("y").get<double>()) &&
                        std::isfinite(spawn.at("z").get<double>())) {
                        player_.x = spawn.at("x").get<double>();
                        player_.y = spawn.at("y").get<double>();
                        player_.z = spawn.at("z").get<double>();
                        player_.respawn = {player_.x, player_.y, player_.z};
                        roomSpawn_ = player_.respawn;
                        world_.spawn = roomSpawn_;
                        player_.verticalVelocity = 0.0;
                        player_.yaw = 0.0;
                        player_.onGround = false;
                        player_.teleportLock = -1;
                    }
                }

                std::map<int, RemotePlayer> welcomePlayers;
                if (payload.contains("players") && payload.at("players").is_array()) {
                    for (const auto& item : payload.at("players")) {
                        RemotePlayer remote;
                        if (!readRemotePlayer(item, remote, true) ||
                            remote.id == ownPlayerId_ ||
                            welcomePlayers.contains(remote.id)) {
                            continue;
                        }
                        welcomePlayers.emplace(remote.id, std::move(remote));
                    }
                }
                remotePlayers_ = std::move(welcomePlayers);
                joinedRoom_ = true;
                break;
            }

            case network::ServerMessageType::Players:
                // A valid periodic list is a complete authoritative room snapshot.
                // Build it separately so malformed or duplicate entries cannot
                // partially erase the last known-good roster.
                if (payload.contains("list") && payload.at("list").is_array()) {
                    std::map<int, RemotePlayer> nextPlayers;
                    bool validSnapshot = true;
                    for (const auto& item : payload.at("list")) {
                        RemotePlayer remote;
                        if (!readRemotePlayer(item, remote, false)) {
                            validSnapshot = false;
                            break;
                        }
                        if (remote.id == ownPlayerId_) continue;
                        if (nextPlayers.contains(remote.id)) {
                            validSnapshot = false;
                            break;
                        }

                        const auto found = remotePlayers_.find(remote.id);
                        if (found != remotePlayers_.end()) {
                            if (remote.name.empty()) remote.name = found->second.name;
                            if (remote.color.empty()) remote.color = found->second.color;
                            if (remote.platform == "Unknown") {
                                remote.platform = found->second.platform;
                            }
                            if (!remote.identityStable && found->second.identityStable) {
                                remote.identityId = found->second.identityId;
                                remote.identityStable = true;
                            }
                        } else {
                            if (remote.name.empty()) remote.name = "Player";
                            if (remote.color.empty()) remote.color = "#3696d2";
                        }
                        nextPlayers.emplace(remote.id, std::move(remote));
                    }
                    if (validSnapshot) remotePlayers_ = std::move(nextPlayers);
                }
                break;

            case network::ServerMessageType::PlayerJoined:
                if (payload.contains("player")) {
                    RemotePlayer remote;
                    if (readRemotePlayer(payload.at("player"), remote, true) &&
                        remote.id != ownPlayerId_) {
                        const auto found = remotePlayers_.find(remote.id);
                        if (found != remotePlayers_.end()) {
                            if (!remote.identityStable && found->second.identityStable) {
                                remote.identityId = found->second.identityId;
                                remote.identityStable = true;
                            }
                            if (remote.platform == "Unknown") {
                                remote.platform = found->second.platform;
                            }
                        }
                        remotePlayers_[remote.id] = std::move(remote);
                    }
                }
                break;

            case network::ServerMessageType::PlayerLeft:
                if (payload.contains("id") && payload.at("id").is_number_integer()) {
                    remotePlayers_.erase(payload.at("id").get<int>());
                }
                break;

            case network::ServerMessageType::Chat:
                if (payload.contains("text") && payload.at("text").is_string()) {
                    ChatMessageLine line;
                    line.text = sanitizeChatText(payload.at("text").get<std::string>());
                    line.system = payload.contains("system") &&
                        payload.at("system").is_boolean() &&
                        payload.at("system").get<bool>();
                    if (!line.system && payload.contains("from") &&
                        payload.at("from").is_string()) {
                        line.sender = sanitizeChatText(
                            payload.at("from").get<std::string>()
                        );
                    }
                    if (!line.system && line.sender.empty()) {
                        line.sender = "Player";
                    }
                    addChatLine(std::move(line));
                }
                break;

            case network::ServerMessageType::StateAck:
                if (payload.contains("accepted") &&
                    payload.at("accepted").is_boolean() &&
                    !payload.at("accepted").get<bool>() &&
                    payload.contains("pos") && payload.at("pos").is_object()) {
                    const auto& authoritative = payload.at("pos");
                    if (authoritative.contains("x") && authoritative.contains("y") &&
                        authoritative.contains("z") && authoritative.at("x").is_number() &&
                        authoritative.at("y").is_number() && authoritative.at("z").is_number()) {
                        const double x = authoritative.at("x").get<double>();
                        const double y = authoritative.at("y").get<double>();
                        const double z = authoritative.at("z").get<double>();
                        if (std::isfinite(x) && std::isfinite(y) && std::isfinite(z)) {
                            player_.x = x;
                            player_.y = y;
                            player_.z = z;
                            if (payload.contains("rotY") && payload.at("rotY").is_number()) {
                                const double rotation = payload.at("rotY").get<double>();
                                if (std::isfinite(rotation)) player_.yaw = rotation;
                            }
                            player_.verticalVelocity = 0.0;
                            player_.onGround = false;
                            jumpPending_ = false;
                            networkStatus_ = "Position corrected by server";
                        }
                    }
                }
                break;

            case network::ServerMessageType::Error:
                networkStatus_ = payload.value(
                    "message", std::string("Server rejected connection")
                );
                break;

            case network::ServerMessageType::BlockSet:
            case network::ServerMessageType::BlockRemoved:
            case network::ServerMessageType::Blocks:
                if (applyServerBlockEvent(map_, payload)) {
                    rebuildWorld();
                } else {
                    networkStatus_ = "Invalid map update";
                }
                break;

            case network::ServerMessageType::WorldMeta:
                if (payload.contains("world") && payload.at("world").is_object()) {
                    const auto& metadata = payload.at("world");
                    if (metadata.contains("baseplate") &&
                        metadata.at("baseplate").is_boolean()) {
                        map_.baseplate = metadata.at("baseplate").get<bool>();
                    }
                    if (metadata.contains("ground")) {
                        if (metadata.at("ground").is_string()) {
                            const auto ground = metadata.at("ground").get<std::string>();
                            if (ground.size() == 7 && ground.front() == '#') {
                                map_.baseColor = ground;
                            }
                        } else if (metadata.at("ground").is_null()) {
                            map_.baseColor = "#5a8f4e";
                        }
                    }
                    if (metadata.contains("spawn") && metadata.at("spawn").is_object()) {
                        const auto& spawn = metadata.at("spawn");
                        if (spawn.contains("x") && spawn.contains("y") &&
                            spawn.contains("z") && spawn.at("x").is_number() &&
                            spawn.at("y").is_number() && spawn.at("z").is_number()) {
                            const double x = spawn.at("x").get<double>();
                            const double y = spawn.at("y").get<double>();
                            const double z = spawn.at("z").get<double>();
                            if (std::isfinite(x) && std::isfinite(y) && std::isfinite(z)) {
                                player_.respawn = {x, y, z};
                                roomSpawn_ = player_.respawn;
                            }
                        }
                    }
                    rebuildWorld();
                }
                break;

            case network::ServerMessageType::Unknown:
                break;
            }
        }
    }
}

void GameSession::rebuildWorld() {
    std::vector<game::MapPart> physicsParts;
    physicsParts.reserve(map_.parts.size());
    for (const auto& part : map_.parts) {
        physicsParts.push_back(toPhysicsPart(part));
    }

    world_ = game::buildWorld(physicsParts, map_.baseplate);
    world_.spawn = roomSpawn_;

    // Live block edits can reorder server-backed map parts. Their vector
    // indices are not stable checkpoint identities, so invalidate checkpoint
    // progress and fall back to the authoritative room spawn after a rebuild.
    player_.activeCheckpoint = -1;
    player_.respawn = roomSpawn_;
}

void GameSession::addChatLine(ChatMessageLine line) {
    if (line.text.empty()) return;
    constexpr std::size_t maximumHistory = 40;
    if (chatHistory_.size() >= maximumHistory) chatHistory_.pop_front();
    chatHistory_.push_back(std::move(line));
}

} // namespace blockyard
