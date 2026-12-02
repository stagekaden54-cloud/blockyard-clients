#include "blockyard/network/protocol.hpp"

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

    const auto welcome = parseServerMessage(R"({"type":"welcome","id":7,"name":"Builder"})");
    expect(welcome.type == ServerMessageType::Welcome, "welcome message type is recognized");
    expect(welcome.payload.at("id") == 7, "server payload is preserved");

    const auto snapshot = parseServerMessage(R"({"type":"players","list":[{"id":7}]})");
    expect(snapshot.type == ServerMessageType::Players, "players snapshot is recognized");

    const auto joined = parseServerMessage(R"({"type":"playerJoined","player":{"id":8}})");
    expect(joined.type == ServerMessageType::PlayerJoined, "playerJoined event is recognized");

    const auto chatEvent = parseServerMessage(
        R"({"type":"chat","from":"Builder","color":"#3696d2","text":"Hello room"})"
    );
    expect(chatEvent.type == ServerMessageType::Chat, "server chat broadcasts are recognized");
    expect(chatEvent.payload.at("from") == "Builder", "chat sender is preserved");
    expect(chatEvent.payload.at("text") == "Hello room", "chat text is preserved");

    const auto systemChat = parseServerMessage(
        R"({"type":"chat","system":true,"text":"Builder joined"})"
    );
    expect(systemChat.type == ServerMessageType::Chat, "system chat notices use the chat message type");
    expect(systemChat.payload.at("system") == true, "system chat flag is preserved");

    const auto stateAck = parseServerMessage(
        R"({"type":"stateAck","accepted":false,"reason":"speed_limit","pos":{"x":1,"y":2,"z":3}})"
    );
    expect(stateAck.type == ServerMessageType::StateAck, "server movement acknowledgements are recognized");
    expect(stateAck.payload.at("accepted") == false, "movement acknowledgement acceptance is preserved");
    expect(stateAck.payload.at("pos").at("x") == 1, "authoritative correction position is preserved");

    const auto unknown = parseServerMessage(R"({"type":"future-type","value":1})");
    expect(unknown.type == ServerMessageType::Unknown, "unknown message types remain forward-compatible");

    expectThrows([] { (void)parseServerMessage(""); }, "empty messages are rejected");
    expectThrows([] { (void)parseServerMessage("{broken"); }, "invalid JSON is rejected");
    expectThrows([] { (void)parseServerMessage(R"({"value":1})"); }, "missing type is rejected");
    expectThrows([] { (void)parseServerMessage(R"({"type":4})"); }, "non-text type is rejected");
    expectThrows([] {
        (void)parseServerMessage(std::string(kMaximumServerMessageBytes + 1, 'x'));
    }, "oversized server messages are rejected");

    const auto join = nlohmann::json::parse(makeJoinMessage("Kaden_1"));
    expect(join.at("type") == "join", "join uses the backend discriminator");
    expect(join.at("name") == "Kaden_1", "join includes the player name");

    const auto state = nlohmann::json::parse(makeStateMessage(1.0, 2.0, 3.0, 0.5, 1.0, false));
    expect(state.at("type") == "state", "movement uses the backend state message");
    expect(state.at("pos").at("x") == 1.0, "state includes position");
    expect(state.at("rotY") == 0.5, "state includes rotation");
    expect(state.at("anim") == 1.0, "state includes animation state");
    expect(state.at("fly") == 0, "state includes fly state");

    expectThrows([] { (void)makeJoinMessage(""); }, "empty player names are rejected");
    expectThrows([] { (void)makeJoinMessage("invalid/name"); }, "unsupported name characters are rejected");
    expectThrows([] {
        (void)makeStateMessage(std::numeric_limits<double>::quiet_NaN(), 0.0, 0.0, 0.0, 0.0, false);
    }, "non-finite player positions are rejected");
    expectThrows([] { (void)makeChatMessage(""); }, "empty chat messages are rejected");
    expectThrows([] {
        (void)makeChatMessage(std::string(kMaximumChatMessageBytes + 1, 'a'));
    }, "oversized chat messages are rejected");
    expectThrows([] { (void)makeChatMessage("first line\nsecond line"); },
                 "chat messages containing control characters are rejected");

    const auto chat = nlohmann::json::parse(makeChatMessage("Hello Blockyard"));
    expect(chat.at("type") == "chat" && chat.at("text") == "Hello Blockyard",
           "chat message matches backend format");

    if (failures != 0) {
        std::cerr << failures << " networking protocol test(s) failed.\n";
        return EXIT_FAILURE;
    }
    std::cout << "All networking protocol tests passed.\n";
    return EXIT_SUCCESS;
}
