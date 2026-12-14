#pragma once

#include <algorithm>
#include <cmath>

namespace blockyard::input {

// Rescale an analog stick after applying a radial-axis dead zone.
[[nodiscard]] inline float applyAxisDeadzone(float value, float deadzone = 0.18F) noexcept {
    if (!std::isfinite(value) || !std::isfinite(deadzone)) return 0.0F;
    deadzone = std::clamp(deadzone, 0.0F, 0.95F);
    value = std::clamp(value, -1.0F, 1.0F);
    const float magnitude = std::abs(value);
    if (magnitude <= deadzone) return 0.0F;
    const float scaled = (magnitude - deadzone) / (1.0F - deadzone);
    return std::copysign(std::clamp(scaled, 0.0F, 1.0F), value);
}

[[nodiscard]] inline double combineAxis(
    bool positiveKey, bool negativeKey, float stickValue
) noexcept {
    const double keyboard = (positiveKey ? 1.0 : 0.0) - (negativeKey ? 1.0 : 0.0);
    const double analog = static_cast<double>(applyAxisDeadzone(stickValue));
    return std::clamp(keyboard + analog, -1.0, 1.0);
}

} // namespace blockyard::input
