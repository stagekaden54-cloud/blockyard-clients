#pragma once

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
    return normalized.substr(normalized.size() > maximum ? normalized.size() - maximum : 0);
}

[[nodiscard]] inline std::string displayLabel(
    std::string_view name,
    bool duplicated,
    std::string_view stableId,
    int roomPlayerId,
    bool localPlayer = false
) {
    std::string result(name.empty() ? "Player" : name);
    if (!duplicated) return result;

    const std::string shortId = shortLabel(stableId);
    if (!shortId.empty()) return result + " (#" + shortId + ")";
    if (localPlayer) return result + " (#local)";
    return result + " (#room-" + std::to_string(roomPlayerId) + ")";
}

} // namespace blockyard::identity
