#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>

#include <nlohmann/json.hpp>

namespace blockyard::network {

enum class ServerMessageType {
    Welcome,
    Roster,
    State,
    Event,
    Parts,
    Chat,
    Notice,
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

inline constexpr std::size_t kMaximumServerMessageBytes = 64 * 1024;
inline constexpr std::size_t kMaximumChatMessageBytes = 512;

[[nodiscard]] ServerMessage parseServerMessage(std::string_view text);
[[nodiscard]] std::string makeInputMessage(
    std::uint64_t sequence,
    double directionX,
    double directionZ,
    bool jump
);
[[nodiscard]] std::string makeChatMessage(std::string_view text);
[[nodiscard]] std::string makeResetMessage();

} // namespace blockyard::network
