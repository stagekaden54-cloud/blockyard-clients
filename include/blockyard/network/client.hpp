#pragma once

#include "blockyard/network/transport.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include <ixwebsocket/IXWebSocket.h>

namespace blockyard::network {

inline constexpr std::uint32_t kMinimumReconnectWaitMilliseconds = 1000;
inline constexpr std::uint32_t kMaximumReconnectWaitMilliseconds = 15000;

// Blockyard uses application close codes in the 4000-4999 range for room
// rejection. Retrying those codes indefinitely cannot repair the request.
[[nodiscard]] constexpr bool isTerminalServerCloseCode(std::uint16_t code) noexcept {
    return code >= 4000 && code <= 4999;
}

struct ConnectOptions final {
    // Full endpoint, for example wss://host.example/ws?world=starter-yard.
    std::string endpoint;
    // Plain ws:// is permitted only for localhost development when explicitly enabled.
    bool allowInsecureLocalhost{false};
};

class Client final : public Transport {
public:
    Client() = default;
    ~Client() override;

    Client(const Client&) = delete;
    Client& operator=(const Client&) = delete;
    Client(Client&&) = delete;
    Client& operator=(Client&&) = delete;

    [[nodiscard]] bool connect(const ConnectOptions& options, std::string* error = nullptr);
    void disconnect();

    [[nodiscard]] bool sendJoin(const std::string& name) override;
    [[nodiscard]] bool sendState(
        double x,
        double y,
        double z,
        double rotationY,
        double animation,
        bool flying
    ) override;
    [[nodiscard]] bool sendChat(const std::string& text) override;

    [[nodiscard]] std::vector<NetworkEvent> pollEvents(
        std::size_t maximum = 64
    ) override;
    [[nodiscard]] ConnectionState state() const noexcept override;
    [[nodiscard]] std::uint64_t droppedEventCount() const noexcept;

private:
    static constexpr std::size_t kEventQueueCapacity = 256;

    void handleSocketMessage(const ix::WebSocketMessagePtr& message);
    void enqueueEvent(NetworkEvent event);
    [[nodiscard]] bool sendText(const std::string& text);

    ix::WebSocket socket_;
    std::atomic<ConnectionState> state_{ConnectionState::Disconnected};
    mutable std::mutex eventMutex_;
    std::deque<NetworkEvent> events_;
    std::atomic<std::uint64_t> droppedEvents_{0};
};

} // namespace blockyard::network
