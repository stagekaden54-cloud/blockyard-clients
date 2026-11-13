#include "blockyard/map.hpp"

#include <nlohmann/json.hpp>

#include <cmath>
#include <fstream>
#include <stdexcept>
#include <string>
#include <utility>

namespace blockyard {
namespace {

using Json = nlohmann::json;

[[nodiscard]] float readNumber(const Json& value, const char* key, float minimum, float maximum) {
    if (!value.contains(key) || !value.at(key).is_number()) {
        throw std::runtime_error(std::string("Map part is missing numeric field: ") + key);
    }
    const float number = value.at(key).get<float>();
    if (!std::isfinite(number) || number < minimum || number > maximum) {
        throw std::runtime_error(std::string("Map field is outside its allowed range: ") + key);
    }
    return number;
}

[[nodiscard]] std::string readString(const Json& value, const char* key, const std::string& fallback = {}) {
    if (!value.contains(key)) return fallback;
    if (!value.at(key).is_string()) {
        throw std::runtime_error(std::string("Map field must be text: ") + key);
    }
    return value.at(key).get<std::string>();
}

[[nodiscard]] bool isHexColor(const std::string& color) {
    if (color.size() != 7 || color.front() != '#') return false;
    for (std::size_t index = 1; index < color.size(); ++index) {
        const char c = color[index];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) {
            return false;
        }
    }
    return true;
}

} // namespace

BlockyardMap loadMapFromJson(const std::string& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) throw std::runtime_error("Could not open map file: " + path);
    input.seekg(0, std::ios::end);
    const std::streamoff byteCount = input.tellg();
    if (byteCount < 0 || byteCount > 120 * 1024) {
        throw std::runtime_error("Map file exceeds the 120 KiB size limit.");
    }
    input.seekg(0, std::ios::beg);

    Json root;
    input >> root;
    if (!root.is_object() || root.value("v", 0) != 1) {
        throw std::runtime_error("Unsupported Blockyard map format; expected version 1.");
    }
    if (!root.contains("parts") || !root.at("parts").is_array()) {
        throw std::runtime_error("Map must contain a parts array.");
    }
    if (root.at("parts").size() > 500) {
        throw std::runtime_error("Map exceeds the 500-part limit.");
    }

    BlockyardMap map;
    map.version = 1;
    map.baseColor = readString(root, "baseColor", "#5a8f4e");
    if (!isHexColor(map.baseColor)) throw std::runtime_error("Map baseColor must be a #RRGGBB value.");

    for (const Json& source : root.at("parts")) {
        if (!source.is_object()) throw std::runtime_error("Every map part must be an object.");

        MapPart part;
        part.kind = readString(source, "k");
        part.color = readString(source, "c");
        part.shape = readString(source, "s", "box");
        if (part.kind != "block" && part.kind != "lava" && part.kind != "spawn" &&
            part.kind != "checkpoint" && part.kind != "coin" && part.kind != "jump" &&
            part.kind != "teleport" && part.kind != "finish") {
            throw std::runtime_error("Map contains an unknown part kind: " + part.kind);
        }
        if (!isHexColor(part.color)) throw std::runtime_error("Map part color must be a #RRGGBB value.");
        if (part.shape != "box" && part.shape != "wedge" && part.shape != "cyl") {
            throw std::runtime_error("Map contains an unsupported part shape: " + part.shape);
        }
        if (part.shape != "box" && part.kind != "block") {
            throw std::runtime_error("Only block parts may use wedge or cylinder shapes.");
        }

        part.x = readNumber(source, "x", -1024.0F, 1024.0F);
        part.y = readNumber(source, "y", -64.0F, 512.0F);
        part.z = readNumber(source, "z", -1024.0F, 1024.0F);
        part.width = readNumber(source, "w", 0.5F, 256.0F);
        part.height = readNumber(source, "h", 0.5F, 256.0F);
        part.depth = readNumber(source, "d", 0.5F, 256.0F);
        const float rawRotation = readNumber(source, "r", -3.0e38F, 3.0e38F);
        part.rotationDegrees = std::fmod(std::round(rawRotation), 360.0F);
        if (part.rotationDegrees < 0.0F) part.rotationDegrees += 360.0F;
        map.parts.push_back(std::move(part));
    }

    return map;
}

BlockyardMap makeStarterMap() {
    BlockyardMap map;
    map.parts = {
        {"spawn", "#3fa34d", "box", 0.0F, 0.5F, 0.0F, 6.0F, 1.0F, 6.0F, 0.0F},
        {"block", "#d9822b", "box", 0.0F, 1.5F, 10.0F, 8.0F, 3.0F, 6.0F, 0.0F},
        {"block", "#4a7fd1", "box", 0.0F, 3.5F, 18.0F, 8.0F, 3.0F, 6.0F, 0.0F},
        {"coin", "#f2c21a", "box", 0.0F, 7.0F, 18.0F, 2.0F, 2.0F, 2.0F, 0.0F},
    };
    return map;
}

} // namespace blockyard
