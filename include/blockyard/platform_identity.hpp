#pragma once

#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

namespace blockyard::platform {

// This identifies the application build target. It is not device attestation.
enum class Kind {
    Unknown,
    Windows,
    Android,
    IOS,
    MacOS,
    Linux,
    Xbox,
    PlayStation
};

[[nodiscard]] constexpr Kind current() noexcept {
#if defined(_GAMING_XBOX) || defined(_XBOX_ONE)
    return Kind::Xbox;
#elif defined(__PROSPERO__) || defined(__ORBIS__)
    return Kind::PlayStation;
#elif defined(__ANDROID__)
    return Kind::Android;
#elif defined(__APPLE__) && TARGET_OS_IPHONE
    return Kind::IOS;
#elif defined(_WIN32)
    return Kind::Windows;
#elif defined(__APPLE__)
    return Kind::MacOS;
#elif defined(__linux__)
    return Kind::Linux;
#else
    return Kind::Unknown;
#endif
}

[[nodiscard]] constexpr std::string_view name(Kind value) noexcept {
    switch (value) {
    case Kind::Windows: return "Windows";
    case Kind::Android: return "Android";
    case Kind::IOS: return "iOS";
    case Kind::MacOS: return "macOS";
    case Kind::Linux: return "Linux";
    case Kind::Xbox: return "Xbox";
    case Kind::PlayStation: return "PlayStation";
    case Kind::Unknown: return "Unknown";
    }
    return "Unknown";
}

[[nodiscard]] constexpr std::string_view currentName() noexcept {
    return name(current());
}

// Server-provided labels are untrusted metadata. Accept only known display
// names and normalize casing; unknown or arbitrary values become "Unknown".
[[nodiscard]] inline std::string normalizeReported(std::string value) {
    const auto first = std::find_if_not(value.begin(), value.end(),
        [](unsigned char ch) { return std::isspace(ch) != 0; });
    const auto last = std::find_if_not(value.rbegin(), value.rend(),
        [](unsigned char ch) { return std::isspace(ch) != 0; }).base();
    if (first >= last) return "Unknown";

    std::string normalized(first, last);
    std::transform(normalized.begin(), normalized.end(), normalized.begin(),
        [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });

    if (normalized == "windows") return "Windows";
    if (normalized == "android") return "Android";
    if (normalized == "ios") return "iOS";
    if (normalized == "macos" || normalized == "mac os") return "macOS";
    if (normalized == "linux") return "Linux";
    if (normalized == "xbox") return "Xbox";
    if (normalized == "playstation" || normalized == "ps5" || normalized == "ps4") {
        return "PlayStation";
    }
    return "Unknown";
}

} // namespace blockyard::platform
