#pragma once

#include "blockyard/network/protocol.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace blockyard::network {

enum class ConnectionState {
    Disconnected,
    Connecting,
    Connected,
    Reconnecting,
    Closing
};

enum class NetworkEventType {
    Connected,
    Disconnected,
    Reconnecting,
    Message,
    Error
};

struct NetworkEvent final {
    NetworkEventType type{NetworkEventType::Error};
    std::optional<ServerMessage> message;
    std::string detail;
    std::uint32_t retryCount{0};
    std::uint32_t retryWaitMilliseconds{0};
};

// The shared game runtime depends on this contract rather than a concrete
// socket library. Each platform supplies an adapter for its native networking
// facilities while preserving the Blockyard message protocol.
class Transport {
public:
    virtual ~Transport() = default;

    [[nodiscard]] virtual bool sendJoin(const std::string& name) = 0;
    [[nodiscard]] virtual bool sendState(
        double x,
        double y,
        double z,
        double rotationY,
        double animation,
        bool flying
    ) = 0;
    [[nodiscard]] virtual bool sendChat(const std::string& text) = 0;

    [[nodiscard]] virtual std::vector<NetworkEvent> pollEvents(
        std::size_t maximum = 64
    ) = 0;
    [[nodiscard]] virtual ConnectionState state() const noexcept = 0;
};

} // namespace blockyard::network
