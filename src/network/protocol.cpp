#include "blockyard/network/protocol.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace blockyard::network {
namespace {

[[nodiscard]] ServerMessageType messageTypeFromString(const std::string& type) {
    if (type == "welcome") return ServerMessageType::Welcome;
    if (type == "roster") return ServerMessageType::Roster;
    if (type == "state") return ServerMessageType::State;
    if (type == "event") return ServerMessageType::Event;
    if (type == "parts") return ServerMessageType::Parts;
    if (type == "chat") return ServerMessageType::Chat;
    if (type == "notice") return ServerMessageType::Notice;
    if (type == "error") return ServerMessageType::Error;
    return ServerMessageType::Unknown;
}

[[nodiscard]] double clampDirection(double value) {
    if (!std::isfinite(value)) {
        throw ProtocolError("Movement direction must be a finite number.");
    }
    return std::clamp(value, -1.0, 1.0);
}

} // namespace

ServerMessage parseServerMessage(std::string_view text) {
    if (text.empty()) {
        throw ProtocolError("Server sent an empty message.");
    }
    if (text.size() > kMaximumServerMessageBytes) {
        throw ProtocolError("Server message exceeds the 64 KiB limit.");
    }

    nlohmann::json payload;
    try {
        payload = nlohmann::json::parse(text);
    } catch (const nlohmann::json::exception&) {
        throw ProtocolError("Server sent invalid JSON.");
    }

    if (!payload.is_object() || !payload.contains("t") || !payload.at("t").is_string()) {
        throw ProtocolError("Server message must be an object with a text 't' field.");
    }

    return {messageTypeFromString(payload.at("t").get<std::string>()), std::move(payload)};
}

std::string makeInputMessage(
    std::uint64_t sequence,
    double directionX,
    double directionZ,
    bool jump
) {
    const nlohmann::json payload{
        {"t", "input"},
        {"seq", sequence},
        {"dx", clampDirection(directionX)},
        {"dz", clampDirection(directionZ)},
        {"jump", jump}
    };
    return payload.dump();
}

std::string makeChatMessage(std::string_view text) {
    if (text.empty() || text.size() > kMaximumChatMessageBytes) {
        throw ProtocolError("Chat message must contain between 1 and 512 bytes.");
    }
    const nlohmann::json payload{{"t", "chat"}, {"text", text}};
    return payload.dump();
}

std::string makeResetMessage() {
    return nlohmann::json{{"t", "reset"}}.dump();
}

} // namespace blockyard::network
