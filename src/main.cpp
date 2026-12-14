#include "blockyard/input.hpp"
#include "blockyard/gamepad_input.hpp"
#include "blockyard/map.hpp"
#include "blockyard/network/client.hpp"
#include "blockyard/renderer.hpp"
#include "blockyard/session.hpp"

#include <raylib.h>

#include <algorithm>
#include <cstddef>
#include <cctype>
#include <exception>
#include <iostream>
#include <string>
#include <utility>

namespace {

[[nodiscard]] bool appendChatCodepoint(std::string& value, int codepoint) {
    if (codepoint < 0x20 || (codepoint >= 0x7f && codepoint <= 0x9f) ||
        codepoint > 0x10ffff || (codepoint >= 0xd800 && codepoint <= 0xdfff)) {
        return false;
    }

    char encoded[4]{};
    std::size_t length = 0;
    if (codepoint <= 0x7f) {
        encoded[0] = static_cast<char>(codepoint);
        length = 1;
    } else if (codepoint <= 0x7ff) {
        encoded[0] = static_cast<char>(0xc0 | (codepoint >> 6));
        encoded[1] = static_cast<char>(0x80 | (codepoint & 0x3f));
        length = 2;
    } else if (codepoint <= 0xffff) {
        encoded[0] = static_cast<char>(0xe0 | (codepoint >> 12));
        encoded[1] = static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f));
        encoded[2] = static_cast<char>(0x80 | (codepoint & 0x3f));
        length = 3;
    } else {
        encoded[0] = static_cast<char>(0xf0 | (codepoint >> 18));
        encoded[1] = static_cast<char>(0x80 | ((codepoint >> 12) & 0x3f));
        encoded[2] = static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f));
        encoded[3] = static_cast<char>(0x80 | (codepoint & 0x3f));
        length = 4;
    }

    if (value.size() + length > blockyard::network::kMaximumChatMessageBytes) return false;
    value.append(encoded, length);
    return true;
}

void removeLastChatCodepoint(std::string& value) {
    if (value.empty()) return;
    std::size_t start = value.size() - 1;
    while (start > 0 &&
           (static_cast<unsigned char>(value[start]) & 0xc0) == 0x80) {
        --start;
    }
    value.resize(start);
}

[[nodiscard]] std::string trimChatText(std::string value) {
    const auto first = std::find_if_not(value.begin(), value.end(), [](unsigned char character) {
        return std::isspace(character) != 0;
    });
    const auto last = std::find_if_not(value.rbegin(), value.rend(), [](unsigned char character) {
        return std::isspace(character) != 0;
    }).base();
    if (first >= last) return {};
    return std::string(first, last);
}

} // namespace

int main(int argc, char** argv) {
    std::string mapPath = "assets/maps/starter.json";
    std::string endpoint;
    std::string playerName = "Builder";
    bool allowInsecureLocalhost = false;

    for (int index = 1; index < argc; ++index) {
        const std::string argument = argv[index] != nullptr ? argv[index] : "";
        if (argument == "--map" && index + 1 < argc) mapPath = argv[++index];
        else if (argument == "--endpoint" && index + 1 < argc) endpoint = argv[++index];
        else if (argument == "--name" && index + 1 < argc) playerName = argv[++index];
        else if (argument == "--allow-insecure-localhost") allowInsecureLocalhost = true;
        else if (argument == "--help") {
            std::cout << "Blockyard client options:\n"
                      << "  --map <path>       Local map JSON file\n"
                      << "  --endpoint <url>   WebSocket URL, e.g. wss://host/ws?world=starter-yard\n"
                      << "  --name <name>      Multiplayer display name (1-16 safe characters)\n"
                      << "  --allow-insecure-localhost  Permit ws:// only for localhost development\n";
            return 0;
        } else {
            std::cerr << "Unknown or incomplete option: " << argument << '\n';
            return 2;
        }
    }

    blockyard::BlockyardMap map;
    try {
        map = blockyard::loadMapFromJson(mapPath);
    } catch (const std::exception& error) {
        std::cerr << "Map load warning: " << error.what()
                  << "\nFalling back to the built-in starter map.\n";
        map = blockyard::makeStarterMap();
    }

    blockyard::network::Client network;
    if (!endpoint.empty()) {
        blockyard::network::ConnectOptions options;
        options.endpoint = endpoint;
        options.allowInsecureLocalhost = allowInsecureLocalhost;
        std::string error;
        if (!network.connect(options, &error)) {
            std::cerr << "Networking disabled: " << error << '\n';
        }
    }

    blockyard::GameSession session(std::move(map), network, playerName);

    SetConfigFlags(FLAG_VSYNC_HINT | FLAG_MSAA_4X_HINT);
    InitWindow(1280, 800, "Blockyard Windows - Native C++ Client");
    if (!IsWindowReady()) {
        std::cerr << "Could not initialize the Blockyard window.\n";
        network.disconnect();
        return 1;
    }
    SetTargetFPS(60);
    SetExitKey(KEY_NULL);

    int exitCode = 0;
    try {
        blockyard::Renderer renderer;
        bool chatInputActive = false;
        std::string chatDraft;

        while (!WindowShouldClose()) {
            const float frameTime = std::min(GetFrameTime(), 0.1F);
            renderer.updateUi(chatInputActive);
            const bool chatAvailable = session.chatAvailable();
            bool blockGameplayInput = chatInputActive || renderer.menuOpen();

            if (!chatInputActive && !renderer.menuOpen() && chatAvailable && IsKeyPressed(KEY_ENTER)) {
                chatInputActive = true;
                blockGameplayInput = true;
                chatDraft.clear();
            } else if (chatInputActive) {
                blockGameplayInput = true;
                if (IsKeyPressed(KEY_ESCAPE)) {
                    chatInputActive = false;
                    chatDraft.clear();
                } else if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) {
                    const std::string outgoing = trimChatText(chatDraft);
                    if (!outgoing.empty()) (void)session.sendChat(outgoing);
                    chatInputActive = false;
                    chatDraft.clear();
                } else {
                    if (IsKeyPressed(KEY_BACKSPACE)) removeLastChatCodepoint(chatDraft);
                    int character = GetCharPressed();
                    while (character > 0) {
                        (void)appendChatCodepoint(chatDraft, character);
                        character = GetCharPressed();
                    }
                }
            }

            blockyard::InputState input;
            if (!blockGameplayInput) {
                const bool controllerConnected = IsGamepadAvailable(0);
                const float stickX = controllerConnected
                    ? GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_X) : 0.0F;
                const float stickY = controllerConnected
                    ? GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_Y) : 0.0F;
                input.directionX = blockyard::input::combineAxis(
                    IsKeyDown(KEY_D), IsKeyDown(KEY_A), stickX);
                input.directionZ = blockyard::input::combineAxis(
                    IsKeyDown(KEY_W), IsKeyDown(KEY_S), -stickY);
                input.jumpPressed = IsKeyPressed(KEY_SPACE) ||
                    (controllerConnected &&
                     IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN));
            } else {
                input.gameplayEnabled = false;
            }

            session.update(frameTime, input);

            // A reconnect or terminal disconnect invalidates any open chat draft.
            if (!session.chatAvailable() && chatInputActive) {
                chatInputActive = false;
                chatDraft.clear();
            }

            const auto remotePlayers = session.remotePlayers();
            const auto chatMessages = session.chatMessages();
            renderer.draw(
                session.map(),
                session.player(),
                frameTime,
                remotePlayers,
                session.networkStatus(),
                chatMessages,
                session.chatAvailable(),
                chatInputActive,
                chatDraft,
                playerName,
                session.playerIdentityId()
            );
        }
    } catch (const std::exception& error) {
        std::cerr << "Renderer error: " << error.what() << '\n';
        exitCode = 1;
    }

    network.disconnect();
    CloseWindow();
    return exitCode;
}
