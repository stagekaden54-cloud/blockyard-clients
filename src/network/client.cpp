#include "blockyard/network/client.hpp"

#include <algorithm>
#include <cctype>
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
    if (pathStart == std::string::npos || endpoint.compare(pathStart, 8, "/ws/map/") != 0) {
        return false;
    }
    return endpoint.size() > pathStart + 8;
}

[[nodiscard]] bool isValidSessionCookie(const std::string& cookie) {
    if (cookie.size() > 2048 || hasControlCharacters(cookie) ||
        cookie.find(';') != std::string::npos || cookie.find(' ') != std::string::npos) {
        return false;
    }
    return true;
}

} // namespace

Client::~Client() {
    disconnect();
}

bool Client::connect(const ConnectOptions& options, std::string* error) {
    const ConnectionState current = state();
    if (current == ConnectionState::Connecting || current == ConnectionState::Connected) {
        if (error != nullptr) *error = "A connection is already active.";
        return false;
    }
    if (!isAllowedEndpoint(options.endpoint, options.allowInsecureLocalhost)) {
        if (error != nullptr) {
            *error = "Endpoint must use wss:// and /ws/map/{gameId}; ws:// is allowed only for explicitly enabled localhost development.";
        }
        return false;
    }
    if (!isValidSessionCookie(options.sessionCookie)) {
        if (error != nullptr) *error = "Session cookie contains invalid characters or exceeds 2048 bytes.";
        return false;
    }

    ix::WebSocketHttpHeaders headers;
    if (!options.sessionCookie.empty()) {
        headers["Cookie"] = "session=" + options.sessionCookie;
    }

    socket_.setUrl(options.endpoint);
    socket_.setExtraHeaders(headers);
    socket_.setHandshakeTimeout(10);
    socket_.setPingInterval(20);
    socket_.enablePong();
    socket_.enableAutomaticReconnection();
    socket_.setMinWaitBetweenReconnectionRetries(1);
    socket_.setMaxWaitBetweenReconnectionRetries(15);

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
    const ConnectionState current = state();
    if (current == ConnectionState::Disconnected) return;

    state_.store(ConnectionState::Closing);
    socket_.disableAutomaticReconnection();
    socket_.stop();
    state_.store(ConnectionState::Disconnected);
}

bool Client::sendInput(
    std::uint64_t sequence,
    double directionX,
    double directionZ,
    bool jump
) {
    try {
        return sendText(makeInputMessage(sequence, directionX, directionZ, jump));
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

bool Client::requestReset() {
    return sendText(makeResetMessage());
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
    case ix::WebSocketMessageType::Open:
        state_.store(ConnectionState::Connected);
        enqueueEvent({NetworkEventType::Connected, std::nullopt, "WebSocket connection opened."});
        break;
    case ix::WebSocketMessageType::Close:
        if (state() != ConnectionState::Closing) {
            state_.store(ConnectionState::Disconnected);
        }
        enqueueEvent({NetworkEventType::Disconnected, std::nullopt, message->closeInfo.reason});
        break;
    case ix::WebSocketMessageType::Error:
        enqueueEvent({NetworkEventType::Error, std::nullopt, message->errorInfo.reason});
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
