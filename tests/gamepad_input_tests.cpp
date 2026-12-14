#include "blockyard/gamepad_input.hpp"

#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>

int main() {
    using blockyard::input::applyAxisDeadzone;
    using blockyard::input::combineAxis;

    assert(applyAxisDeadzone(0.0F) == 0.0F);
    assert(applyAxisDeadzone(0.1F) == 0.0F);
    assert(applyAxisDeadzone(-0.18F) == 0.0F);
    assert(std::abs(applyAxisDeadzone(1.0F) - 1.0F) < 0.001F);
    assert(std::abs(applyAxisDeadzone(-1.0F) + 1.0F) < 0.001F);
    assert(std::abs(applyAxisDeadzone(0.59F) - 0.5F) < 0.001F);
    assert(applyAxisDeadzone(std::numeric_limits<float>::quiet_NaN()) == 0.0F);
    assert(combineAxis(true, false, 0.0F) == 1.0);
    assert(combineAxis(false, true, 0.0F) == -1.0);
    assert(combineAxis(false, false, 1.0F) == 1.0);
    assert(combineAxis(true, false, -1.0F) == 0.0);
    std::cout << "Gamepad input tests passed.\n";
}
