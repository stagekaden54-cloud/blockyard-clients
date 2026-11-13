#include "blockyard/map.hpp"

#include <cassert>
#include <cmath>
#include <iostream>

int main() {
    const blockyard::BlockyardMap map =
        blockyard::loadMapFromJson("assets/maps/starter.json");

    assert(map.version == 1);
    assert(map.baseColor == "#3b8f45");
    assert(map.parts.size() == 1);
    assert(map.parts.front().kind == "spawn");
    assert(std::abs(map.parts.front().width - 6.0F) < 0.001F);

    const blockyard::BlockyardMap fallback = blockyard::makeStarterMap();
    assert(fallback.parts.size() == 1);
    assert(fallback.parts.front().kind == "spawn");
    assert(fallback.baseColor == "#3b8f45");

    std::cout << "Blockyard classic starter map tests passed.\n";
    return 0;
}
