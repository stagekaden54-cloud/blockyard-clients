#pragma once

#include <stdexcept>
#include <string>
#include <string_view>

#include <nlohmann/json.hpp>

namespace blockyard::network {

enum class ServerMessageType {
    Welcome,
    Players,
    PlayerJoined,
    PlayerLeft,
    BlockSet,
    BlockRemoved,
    Blocks,
    WorldMeta,
    Chat,
    StateAck,
    Error,
    Unknown
};

struct ServerMessage final {
    ServerMessageType type{ServerMessageType::Unknown};
    nlohmann::json payload;
};

class ProtocolError final : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

inline constexpr std::size_t kMaximumServerMessageBytes = 2 * 1024 * 1024;
inline constexpr std::size_t kMaximumChatMessageBytes = 200;

[[nodiscard]] ServerMessage parseServerMessage(std::string_view text);
[[nodiscard]] std::string makeJoinMessage(std::string_view name);
[[nodiscard]] std::string makeStateMessage(
    double x,
    double y,
    double z,
    double rotationY,
    double animation,
    bool flying
);
[[nodiscard]] std::string makeChatMessage(std::string_view text);

} // namespace blockyard::network
