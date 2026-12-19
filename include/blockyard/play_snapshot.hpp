#pragma once

#include "blockyard/game/physics.hpp"
#include "blockyard/presentation.hpp"

#include <cmath>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

namespace blockyard {

// Android play-HUD wire format. One line, seven tab-separated fields:
// coins, deaths, checkpoint (-1 if none), wins, best time seconds (%.6f),
// joined (0 or 1), network status. Tabs and newlines in the status are
// replaced with spaces so the field count stays fixed.
[[nodiscard]] inline std::string encodePlayHud(
    const game::Player& player,
    bool joined,
    std::string_view status
) {
    char bestTime[32];
    const double time = std::isfinite(player.bestTime) ? player.bestTime : 0.0;
    std::snprintf(bestTime, sizeof(bestTime), "%.6f", time);

    std::string safeStatus;
    safeStatus.reserve(status.size());
    for (const char character : status) {
        if (character == '\t' || character == '\n' || character == '\r') {
            safeStatus.push_back(' ');
        } else {
            safeStatus.push_back(character);
        }
    }

    std::string payload;
    payload.reserve(64 + safeStatus.size());
    payload += std::to_string(player.coins);
    payload.push_back('\t');
    payload += std::to_string(player.deaths);
    payload.push_back('\t');
    payload += std::to_string(player.activeCheckpoint);
    payload.push_back('\t');
    payload += std::to_string(player.wins);
    payload.push_back('\t');
    payload += bestTime;
    payload.push_back('\t');
    payload += joined ? "1" : "0";
    payload.push_back('\t');
    payload += safeStatus;
    return payload;
}

// Chat wire format. Messages are separated by '\n'. Each message is a
// system flag ('0' or '1'), a unit separator, the sender, a unit separator,
// and the text. Newlines and unit separators are stripped from fields.
[[nodiscard]] inline std::string encodeChatLog(const std::vector<ChatMessageLine>& lines) {
    constexpr char separator = '\x1f';
    std::string payload;
    for (const ChatMessageLine& line : lines) {
        if (!payload.empty()) payload.push_back('\n');
        payload.push_back(line.system ? '1' : '0');
        payload.push_back(separator);
        const auto appendField = [&](const std::string& field) {
            for (const unsigned char character : field) {
                if (character == '\n' || character == '\r' || character == separator) continue;
                payload.push_back(static_cast<char>(character));
            }
        };
        appendField(line.sender);
        payload.push_back(separator);
        appendField(line.text);
    }
    return payload;
}

} // namespace blockyard
