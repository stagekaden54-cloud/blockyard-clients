#include "blockyard/map.hpp"

#include <cassert>
#include <cmath>
#include <iostream>
#include <nlohmann/json.hpp>

int main() {
    const blockyard::BlockyardMap map =
        blockyard::loadMapFromJson("assets/maps/starter.json");

    assert(map.version == 1);
    assert(map.baseColor == "#5a8f4e");
    assert(map.parts.size() == 4);
    assert(map.parts.front().kind == "spawn");
    assert(std::abs(map.parts[1].width - 8.0F) < 0.001F);

    const blockyard::BlockyardMap fallback = blockyard::makeStarterMap();
    assert(fallback.parts.size() == 4);
    assert(fallback.parts.back().kind == "coin");

    std::cout << "Blockyard map loader tests passed.\n";
    return 0;
}
