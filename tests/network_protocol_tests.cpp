#include "blockyard/network/protocol.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <string>

namespace {

int failures = 0;

void expect(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        ++failures;
    }
}

template <typename Function>
void expectThrows(Function&& function, const char* message) {
    try {
        function();
        expect(false, message);
    } catch (const blockyard::network::ProtocolError&) {
    }
}

} // namespace

int main() {
    using namespace blockyard::network;

    const auto welcome = parseServerMessage(R"({"t":"welcome","playerId":"p1"})");
    expect(welcome.type == ServerMessageType::Welcome, "welcome message type is recognized");
    expect(welcome.payload.at("playerId") == "p1", "server payload is preserved");

    const auto unknown = parseServerMessage(R"({"t":"future-type","value":1})");
    expect(unknown.type == ServerMessageType::Unknown, "unknown message types remain forward-compatible");

    expectThrows([] { (void)parseServerMessage(""); }, "empty messages are rejected");
    expectThrows([] { (void)parseServerMessage("{broken"); }, "invalid JSON is rejected");
    expectThrows([] { (void)parseServerMessage(R"({"value":1})"); }, "missing type is rejected");
    expectThrows([] { (void)parseServerMessage(R"({"t":4})"); }, "non-text type is rejected");
    expectThrows([] {
        (void)parseServerMessage(std::string(kMaximumServerMessageBytes + 1, 'x'));
    }, "oversized server messages are rejected");

    const auto input = nlohmann::json::parse(makeInputMessage(42, 2.5, -3.0, true));
    expect(input.at("t") == "input", "input message has the expected discriminator");
    expect(input.at("seq") == 42, "input sequence number is preserved");
    expect(std::abs(input.at("dx").get<double>() - 1.0) < 0.0001, "input direction is clamped");
    expect(std::abs(input.at("dz").get<double>() + 1.0) < 0.0001, "negative input direction is clamped");
    expect(input.at("jump") == true, "jump state is preserved");

    expectThrows([] {
        (void)makeInputMessage(1, std::numeric_limits<double>::quiet_NaN(), 0.0, false);
    }, "non-finite movement values are rejected");
    expectThrows([] { (void)makeChatMessage(""); }, "empty chat messages are rejected");
    expectThrows([] {
        (void)makeChatMessage(std::string(kMaximumChatMessageBytes + 1, 'a'));
    }, "oversized chat messages are rejected");

    const auto chat = nlohmann::json::parse(makeChatMessage("Hello Blockyard"));
    expect(chat.at("t") == "chat" && chat.at("text") == "Hello Blockyard", "chat message is encoded");
    const auto reset = nlohmann::json::parse(makeResetMessage());
    expect(reset.at("t") == "reset", "reset message is encoded");

    if (failures != 0) {
        std::cerr << failures << " networking protocol test(s) failed.\n";
        return EXIT_FAILURE;
    }
    std::cout << "All networking protocol tests passed.\n";
    return EXIT_SUCCESS;
}
