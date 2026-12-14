#pragma once

#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>

namespace blockyard::identity {

// Stable identity values must be opaque server-issued identifiers, never
// display names, email addresses, or other personal information.
[[nodiscard]] inline std::string normalizeStableId(std::string_view value) {
    if (value.empty() || value.size() > 64) return {};

    for (const unsigned char character : value) {
        const bool allowed =
            (character >= 'a' && character <= 'z') ||
            (character >= 'A' && character <= 'Z') ||
            (character >= '0' && character <= '9') ||
            character == '-' || character == '_' || character == '.' ||
            character == ':';
        if (!allowed) return {};
    }
    return std::string(value);
}

[[nodiscard]] inline std::string shortLabel(std::string_view stableId) {
    const std::string normalized = normalizeStableId(stableId);
    if (normalized.empty()) return {};
    constexpr std::size_t maximum = 8;
    return normalized.substr(0, maximum);
}

[[nodiscard]] inline std::string normalizeDisplayName(std::string value) {
    std::string clean;
    clean.reserve(std::min<std::size_t>(value.size(), 16));
    for (const unsigned char character : value) {
        if (character < 0x20 || character == 0x7f) continue;
        if (clean.size() >= 16) break;
        clean.push_back(static_cast<char>(character));
    }

    const auto first = std::find_if_not(clean.begin(), clean.end(),
        [](unsigned char character) { return std::isspace(character) != 0; });
    const auto last = std::find_if_not(clean.rbegin(), clean.rend(),
        [](unsigned char character) { return std::isspace(character) != 0; }).base();
    if (first >= last) return "Player";
    return std::string(first, last);
}

} // namespace blockyard::identity
