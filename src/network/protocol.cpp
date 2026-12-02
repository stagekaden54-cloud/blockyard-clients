#include "blockyard/network/protocol.hpp"

#include <cmath>
#include <string>

namespace blockyard::network {
namespace {

[[nodiscard]] ServerMessageType messageTypeFromString(const std::string& type) {
    if (type == "welcome") return ServerMessageType::Welcome;
    if (type == "players") return ServerMessageType::Players;
    if (type == "playerJoined") return ServerMessageType::PlayerJoined;
    if (type == "playerLeft") return ServerMessageType::PlayerLeft;
    if (type == "blockSet") return ServerMessageType::BlockSet;
    if (type == "blockRemoved") return ServerMessageType::BlockRemoved;
    if (type == "blocks") return ServerMessageType::Blocks;
    if (type == "worldMeta") return ServerMessageType::WorldMeta;
    if (type == "chat") return ServerMessageType::Chat;
    if (type == "stateAck") return ServerMessageType::StateAck;
    if (type == "error") return ServerMessageType::Error;
    return ServerMessageType::Unknown;
}

void requireFinite(double value, const char* field) {
    if (!std::isfinite(value)) {
        throw ProtocolError(std::string(field) + " must be a finite number.");
    }
}

} // namespace

ServerMessage parseServerMessage(std::string_view text) {
    if (text.empty()) {
        throw ProtocolError("Server sent an empty message.");
    }
    if (text.size() > kMaximumServerMessageBytes) {
        throw ProtocolError("Server message exceeds the 2 MiB limit.");
    }

    nlohmann::json payload;
    try {
        payload = nlohmann::json::parse(text);
    } catch (const nlohmann::json::exception&) {
        throw ProtocolError("Server sent invalid JSON.");
    }

    if (!payload.is_object() || !payload.contains("type") || !payload.at("type").is_string()) {
        throw ProtocolError("Server message must be an object with a text 'type' field.");
    }

    return {messageTypeFromString(payload.at("type").get<std::string>()), std::move(payload)};
}

std::string makeJoinMessage(std::string_view name) {
    if (name.empty() || name.size() > 16) {
        throw ProtocolError("Player name must contain between 1 and 16 bytes.");
    }
    for (const unsigned char character : name) {
        const bool allowed = (character >= 'a' && character <= 'z') ||
                             (character >= 'A' && character <= 'Z') ||
                             (character >= '0' && character <= '9') ||
                             character == ' ' || character == '_' || character == '-';
        if (!allowed) throw ProtocolError("Player name contains unsupported characters.");
    }
    const nlohmann::json payload{{"type", "join"}, {"name", name}};
    return payload.dump();
}

std::string makeStateMessage(
    double x,
    double y,
    double z,
    double rotationY,
    double animation,
    bool flying
) {
    requireFinite(x, "x");
    requireFinite(y, "y");
    requireFinite(z, "z");
    requireFinite(rotationY, "rotationY");
    requireFinite(animation, "animation");

    const nlohmann::json payload{
        {"type", "state"},
        {"pos", {{"x", x}, {"y", y}, {"z", z}}},
        {"rotY", rotationY},
        {"anim", animation},
        {"fly", flying ? 1 : 0}
    };
    return payload.dump();
}

std::string makeChatMessage(std::string_view text) {
    if (text.empty() || text.size() > kMaximumChatMessageBytes) {
        throw ProtocolError("Chat message must contain between 1 and 200 bytes.");
    }
    for (const unsigned char character : text) {
        if (character < 0x20 || character == 0x7f) {
            throw ProtocolError("Chat messages must be a single line without control characters.");
        }
    }
    const nlohmann::json payload{{"type", "chat"}, {"text", text}};
    return payload.dump();
}

} // namespace blockyard::network
