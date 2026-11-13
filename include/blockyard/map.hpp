#pragma once

#include <string>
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
};

struct BlockyardMap final {
    int version{1};
    std::string baseColor{"#5a8f4e"};
    std::vector<MapPart> parts;
};

[[nodiscard]] BlockyardMap loadMapFromJson(const std::string& path);
[[nodiscard]] BlockyardMap makeStarterMap();

} // namespace blockyard
