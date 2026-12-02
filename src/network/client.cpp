#include "blockyard/network/client.hpp"

#include <algorithm>
#include <utility>

namespace blockyard::network {
namespace {

[[nodiscard]] bool hasControlCharacters(const std::string& value) {
    return std::any_of(value.begin(), value.end(), [](unsigned char character) {
        return character < 0x20 || character == 0x7f;
    });
}

[[nodiscard]] bool isAllowedEndpoint(const std::string& endpoint, bool allowInsecureLocalhost) {
    if (endpoint.empty() || endpoint.size() > 2048 || hasControlCharacters(endpoint) ||
        endpoint.find(' ') != std::string::npos || endpoint.find('#') != std::string::npos) {
        return false;
    }

    constexpr const char* securePrefix = "wss://";
    constexpr const char* localPrefix = "ws://";
    const bool secure = endpoint.rfind(securePrefix, 0) == 0;
    const bool localScheme = endpoint.rfind(localPrefix, 0) == 0;
    if (!secure && !(localScheme && allowInsecureLocalhost)) return false;

    const std::size_t authorityStart = secure ? 6 : 5;
    const std::size_t authorityEnd = endpoint.find_first_of("/?", authorityStart);
    const std::string authority = endpoint.substr(
        authorityStart,
        authorityEnd == std::string::npos ? std::string::npos : authorityEnd - authorityStart
    );
    if (authority.empty() || authority.find('@') != std::string::npos) return false;

    if (!secure && authority != "localhost" && authority.rfind("localhost:", 0) != 0 &&
        authority != "127.0.0.1" && authority.rfind("127.0.0.1:", 0) != 0 &&
        authority != "[::1]" && authority.rfind("[::1]:", 0) != 0) {
        return false;
    }

    const std::size_t pathStart = endpoint.find('/', authorityStart);
    if (pathStart == std::string::npos || endpoint.compare(pathStart, 4, "/ws?") != 0) {
        return false;
    }
    const std::string query = endpoint.substr(pathStart + 4);
    return query.rfind("world=", 0) == 0 && query.size() > 6;
}

} // namespace

Client::~Client() {
    disconnect();
}

bool Client::connect(const ConnectOptions& options, std::string* error) {
    const ConnectionState current = state();
    if (current == ConnectionState::Connecting || current == ConnectionState::Connected ||
        current == ConnectionState::Reconnecting || current == ConnectionState::Closing) {
        if (error != nullptr) *error = "A connection is already active.";
        return false;
    }
    if (!isAllowedEndpoint(options.endpoint, options.allowInsecureLocalhost)) {
        if (error != nullptr) {
            *error = "Endpoint must use wss://host/ws?world={worldId}; ws:// is allowed only for explicitly enabled localhost development.";
        }
        return false;
    }

    socket_.setUrl(options.endpoint);
    ix::WebSocketHttpHeaders headers;
    socket_.setExtraHeaders(headers);
    socket_.setHandshakeTimeout(10);
    socket_.setPingInterval(20);
    socket_.enablePong();
    socket_.enableAutomaticReconnection();
    // IXWebSocket expresses these retry waits in milliseconds, not seconds.
    // Use capped exponential backoff rather than retrying every few milliseconds.
    socket_.setMinWaitBetweenReconnectionRetries(kMinimumReconnectWaitMilliseconds);
    socket_.setMaxWaitBetweenReconnectionRetries(kMaximumReconnectWaitMilliseconds);

    ix::SocketTLSOptions tlsOptions;
    tlsOptions.caFile = "SYSTEM";
    tlsOptions.disable_hostname_validation = false;
    socket_.setTLSOptions(tlsOptions);

    socket_.setOnMessageCallback([this](const ix::WebSocketMessagePtr& message) {
        handleSocketMessage(message);
    });

    state_.store(ConnectionState::Connecting);
    socket_.start();
    return true;
}

void Client::disconnect() {
    // Stop even when the last close callback already marked the state disconnected:
    // IXWebSocket may still be waiting to perform an automatic reconnect.
    state_.store(ConnectionState::Closing);
    socket_.disableAutomaticReconnection();
    socket_.stop();
    state_.store(ConnectionState::Disconnected);
}

bool Client::sendJoin(const std::string& name) {
    try {
        return sendText(makeJoinMessage(name));
    } catch (const ProtocolError&) {
        return false;
    }
}

bool Client::sendState(
    double x,
    double y,
    double z,
    double rotationY,
    double animation,
    bool flying
) {
    try {
        return sendText(makeStateMessage(x, y, z, rotationY, animation, flying));
    } catch (const ProtocolError&) {
        return false;
    }
}

bool Client::sendChat(const std::string& text) {
    try {
        return sendText(makeChatMessage(text));
    } catch (const ProtocolError&) {
        return false;
    }
}

std::vector<NetworkEvent> Client::pollEvents(std::size_t maximum) {
    std::vector<NetworkEvent> result;
    std::lock_guard<std::mutex> lock(eventMutex_);
    const std::size_t count = std::min(maximum, events_.size());
    result.reserve(count);
    for (std::size_t index = 0; index < count; ++index) {
        result.push_back(std::move(events_.front()));
        events_.pop_front();
    }
    return result;
}

ConnectionState Client::state() const noexcept {
    return state_.load();
}

std::uint64_t Client::droppedEventCount() const noexcept {
    return droppedEvents_.load();
}

void Client::handleSocketMessage(const ix::WebSocketMessagePtr& message) {
    if (!message) return;

    switch (message->type) {
    case ix::WebSocketMessageType::Open: {
        const ConnectionState previous = state_.exchange(ConnectionState::Connected);
        const std::string detail = previous == ConnectionState::Reconnecting
            ? "Connection restored; rejoining room."
            : "WebSocket connection opened.";
        enqueueEvent({NetworkEventType::Connected, std::nullopt, detail});
        break;
    }
    case ix::WebSocketMessageType::Close:
        if (state() != ConnectionState::Closing) {
            const std::uint16_t code = message->closeInfo.code;
            if (isTerminalServerCloseCode(code)) {
                socket_.disableAutomaticReconnection();
                state_.store(ConnectionState::Disconnected);
                std::string detail = "Server closed the room connection (" +
                    std::to_string(code) + ")";
                if (!message->closeInfo.reason.empty()) {
                    detail += ": " + message->closeInfo.reason;
                }
                enqueueEvent({NetworkEventType::Disconnected, std::nullopt, detail});
            } else {
                const ConnectionState previous = state_.exchange(ConnectionState::Reconnecting);
                if (previous != ConnectionState::Reconnecting) {
                    std::string detail = "Connection lost; retrying automatically.";
                    if (!message->closeInfo.reason.empty()) {
                        detail += " " + message->closeInfo.reason;
                    }
                    enqueueEvent({NetworkEventType::Reconnecting, std::nullopt, detail});
                }
            }
        }
        break;
    case ix::WebSocketMessageType::Error:
        if (state() != ConnectionState::Closing && socket_.isAutomaticReconnectionEnabled()) {
            state_.store(ConnectionState::Reconnecting);
            NetworkEvent event{
                NetworkEventType::Reconnecting,
                std::nullopt,
                message->errorInfo.reason
            };
            event.retryCount = message->errorInfo.retries;
            event.retryWaitMilliseconds = message->errorInfo.wait_time > 0.0
                ? static_cast<std::uint32_t>(message->errorInfo.wait_time)
                : 0;
            enqueueEvent(std::move(event));
        } else {
            enqueueEvent({NetworkEventType::Error, std::nullopt, message->errorInfo.reason});
        }
        break;
    case ix::WebSocketMessageType::Message:
        if (message->binary) {
            enqueueEvent({NetworkEventType::Error, std::nullopt, "Binary server messages are not supported by this protocol."});
            break;
        }
        try {
            enqueueEvent({NetworkEventType::Message, parseServerMessage(message->str), {}});
        } catch (const ProtocolError& error) {
            enqueueEvent({NetworkEventType::Error, std::nullopt, error.what()});
        }
        break;
    case ix::WebSocketMessageType::Ping:
    case ix::WebSocketMessageType::Pong:
    case ix::WebSocketMessageType::Fragment:
        break;
    }
}

void Client::enqueueEvent(NetworkEvent event) {
    std::lock_guard<std::mutex> lock(eventMutex_);
    if (events_.size() >= kEventQueueCapacity) {
        events_.pop_front();
        droppedEvents_.fetch_add(1);
    }
    events_.push_back(std::move(event));
}

bool Client::sendText(const std::string& text) {
    if (state() != ConnectionState::Connected) return false;
    return socket_.sendText(text).success;
}

} // namespace blockyard::network
