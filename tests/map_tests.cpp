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

    const blockyard::BlockyardMap shapes =
        blockyard::loadMapFromJson("assets/maps/shapes.json");
    assert(shapes.parts.size() == 2);
    assert(shapes.parts[0].shape == "wedge");
    assert(std::abs(shapes.parts[0].rotationDegrees - 90.0F) < 0.001F);
    assert(shapes.parts[1].shape == "cyl");
    assert(std::abs(shapes.parts[1].depth - 5.0F) < 0.001F);

    const blockyard::BlockyardMap fallback = blockyard::makeStarterMap();
    assert(fallback.parts.size() == 4);
    assert(fallback.parts.back().kind == "coin");

    blockyard::BlockyardMap serverMap;
    const nlohmann::json welcome = {
        {"type", "welcome"},
        {"world", {{"baseplate", false}, {"ground", "#123456"}}},
        {"blocks", nlohmann::json::array({
            {{"x", 2}, {"y", 0}, {"z", -1}, {"color", "#e74c3c"}},
            {{"x", 3}, {"y", 1}, {"z", -1}, {"color", "spawn"}},
            {{"x", 4}, {"y", 1}, {"z", -1}, {"color", "kill"}},
            {{"x", 5}, {"y", 1}, {"z", -1}, {"color", "checkpoint"}}
        })}
    };
    blockyard::loadServerWorld(serverMap, welcome);
    assert(serverMap.version == 2);
    assert(!serverMap.baseplate);
    assert(serverMap.baseColor == "#123456");
    assert(serverMap.parts.size() == 4);
    assert(serverMap.parts[0].kind == "block");
    assert(std::abs(serverMap.parts[0].x - 2.5F) < 0.001F);
    assert(serverMap.parts[1].kind == "spawn");
    assert(serverMap.parts[2].kind == "lava");
    assert(serverMap.parts[3].kind == "checkpoint");

    const nlohmann::json setBlock = {
        {"type", "blockSet"}, {"x", 6}, {"y", 2}, {"z", 0}, {"color", "#3498db"}
    };
    assert(blockyard::applyServerBlockEvent(serverMap, setBlock));
    assert(serverMap.parts.size() == 5);
    const nlohmann::json batch = {
        {"type", "blocks"},
        {"changes", nlohmann::json::array({
            {{"x", 6}, {"y", 2}, {"z", 0}, {"b", "#2ecc71"}},
            {{"x", 3}, {"y", 1}, {"z", -1}, {"b", nullptr}}
        })}
    };
    assert(blockyard::applyServerBlockEvent(serverMap, batch));
    assert(serverMap.parts.size() == 4);
    const nlohmann::json removeBlock = {
        {"type", "blockRemoved"}, {"x", 2}, {"y", 0}, {"z", -1}
    };
    assert(blockyard::applyServerBlockEvent(serverMap, removeBlock));
    assert(serverMap.parts.size() == 3);

    // A reconnect welcome must replace the previous snapshot, not append to it.
    const nlohmann::json reconnectWelcome = {
        {"type", "welcome"},
        {"world", {{"baseplate", true}, {"ground", "#abcdef"}}},
        {"blocks", nlohmann::json::array({
            {{"x", -4}, {"y", 2}, {"z", 7}, {"color", "#abcdef"}}
        })}
    };
    blockyard::loadServerWorld(serverMap, reconnectWelcome);
    assert(serverMap.parts.size() == 1);
    assert(serverMap.parts.front().gridX == -4);
    assert(serverMap.parts.front().gridZ == 7);
    assert(serverMap.baseplate);
    assert(serverMap.baseColor == "#abcdef");

    std::cout << "Blockyard map loader and server synchronization tests passed.\n";
    return 0;
}
