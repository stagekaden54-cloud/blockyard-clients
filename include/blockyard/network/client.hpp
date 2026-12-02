#pragma once

#include "blockyard/network/protocol.hpp"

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

enum class ConnectionState {
    Disconnected,
    Connecting,
    Connected,
    Closing
};

enum class NetworkEventType {
    Connected,
    Disconnected,
    Message,
    Error
};

struct ConnectOptions final {
    std::string endpoint;
    // Optional value of the website's HttpOnly "session" cookie.
    // Never log this value. It is sent only over a validated secure endpoint.
    std::string sessionCookie;
    // Plain ws:// is permitted only for localhost development when explicitly enabled.
    bool allowInsecureLocalhost{false};
};

struct NetworkEvent final {
    NetworkEventType type{NetworkEventType::Error};
    std::optional<ServerMessage> message;
    std::string detail;
};

class Client final {
public:
    Client() = default;
    ~Client();

    Client(const Client&) = delete;
    Client& operator=(const Client&) = delete;
    Client(Client&&) = delete;
    Client& operator=(Client&&) = delete;

    [[nodiscard]] bool connect(const ConnectOptions& options, std::string* error = nullptr);
    void disconnect();

    [[nodiscard]] bool sendInput(
        std::uint64_t sequence,
        double directionX,
        double directionZ,
        bool jump
    );
    [[nodiscard]] bool sendChat(const std::string& text);
    [[nodiscard]] bool requestReset();

    [[nodiscard]] std::vector<NetworkEvent> pollEvents(std::size_t maximum = 64);
    [[nodiscard]] ConnectionState state() const noexcept;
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
