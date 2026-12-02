#pragma once

#include <string>
#include <nlohmann/json.hpp>
#include <vector>

namespace blockyard {

struct MapPart final {
    std::string kind;
    std::string color;
    std::string shape;
    float x{};
    float y{};
    float z{};
    float width{};
    float height{};
    float depth{};
    float rotationDegrees{};
    bool serverBlock{false};
    int gridX{};
    int gridY{};
    int gridZ{};
};

struct BlockyardMap final {
    int version{1};
    std::string baseColor{"#5a8f4e"};
    bool baseplate{true};
    std::vector<MapPart> parts;
};

[[nodiscard]] BlockyardMap loadMapFromJson(const std::string& path);
[[nodiscard]] BlockyardMap makeStarterMap();
void loadServerWorld(BlockyardMap& map, const nlohmann::json& welcome);
[[nodiscard]] bool applyServerBlockEvent(BlockyardMap& map, const nlohmann::json& message);

} // namespace blockyard
