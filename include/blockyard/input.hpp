#pragma once

namespace blockyard {

// Platform-neutral controls for one rendered frame. Desktop, touch, and future
// controller adapters translate their native events into this structure.
struct InputState final {
    double directionX{0.0};
    double directionZ{0.0};
    bool jumpPressed{false};
    bool gameplayEnabled{true};
};

} // namespace blockyard
