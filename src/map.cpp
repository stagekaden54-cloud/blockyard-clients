#include "blockyard/map.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <optional>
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

[[nodiscard]] bool validServerBlock(const Json& source, int& x, int& y, int& z, std::string& color) {
    if (!source.is_object() || !source.contains("x") || !source.contains("y") ||
        !source.contains("z") || !source.at("x").is_number_integer() ||
        !source.at("y").is_number_integer() || !source.at("z").is_number_integer()) return false;
    const double rawX = source.at("x").get<double>();
    const double rawY = source.at("y").get<double>();
    const double rawZ = source.at("z").get<double>();
    if (!std::isfinite(rawX) || !std::isfinite(rawY) || !std::isfinite(rawZ) ||
        std::floor(rawX) != rawX || std::floor(rawY) != rawY || std::floor(rawZ) != rawZ ||
        rawX < -64 || rawX > 64 || rawZ < -64 || rawZ > 64 || rawY < 0 || rawY >= 64) return false;
    x = static_cast<int>(rawX);
    y = static_cast<int>(rawY);
    z = static_cast<int>(rawZ);
    if (!source.contains("color") || !source.at("color").is_string()) return false;
    color = source.at("color").get<std::string>();
    return isHexColor(color) || color == "spawn" || color == "kill" || color == "checkpoint";
}

[[nodiscard]] MapPart makeServerPart(int x, int y, int z, const std::string& color) {
    MapPart part;
    part.kind = color == "spawn" ? "spawn" : color == "kill" ? "lava" :
                color == "checkpoint" ? "checkpoint" : "block";
    part.color = color == "spawn" ? "#2ecc71" : color == "kill" ? "#e74c3c" :
                 color == "checkpoint" ? "#3498db" : color;
    part.shape = "box";
    part.x = static_cast<float>(x) + 0.5F;
    part.y = static_cast<float>(y) + 0.5F;
    part.z = static_cast<float>(z) + 0.5F;
    part.width = part.height = part.depth = 1.0F;
    part.serverBlock = true;
    part.gridX = x; part.gridY = y; part.gridZ = z;
    return part;
}

[[nodiscard]] bool applyOneServerBlock(BlockyardMap& map, int x, int y, int z,
                                       const std::optional<std::string>& color) {
    if (x < -64 || x > 64 || z < -64 || z > 64 || y < 0 || y >= 64) return false;
    const auto found = std::find_if(map.parts.begin(), map.parts.end(), [&](const MapPart& part) {
        return part.serverBlock && part.gridX == x && part.gridY == y && part.gridZ == z;
    });
    if (!color.has_value()) {
        if (found != map.parts.end()) map.parts.erase(found);
        return true;
    }
    if (!(isHexColor(*color) || *color == "spawn" || *color == "kill" || *color == "checkpoint")) return false;
    MapPart part = makeServerPart(x, y, z, *color);
    if (found == map.parts.end()) {
        if (map.parts.size() >= 20000) return false;
        map.parts.push_back(std::move(part));
    } else {
        *found = std::move(part);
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


void loadServerWorld(BlockyardMap& map, const nlohmann::json& welcome) {
    if (!welcome.is_object() || !welcome.contains("world") || !welcome.at("world").is_object() ||
        !welcome.contains("blocks") || !welcome.at("blocks").is_array()) {
        throw std::runtime_error("Server welcome message is missing world metadata or blocks.");
    }
    const Json& metadata = welcome.at("world");
    const Json& blocks = welcome.at("blocks");
    if (blocks.size() > 20000) throw std::runtime_error("Server world exceeds the 20,000-block limit.");

    BlockyardMap next;
    next.version = 2;
    next.baseplate = metadata.value("baseplate", true);
    next.baseColor = "#5a8f4e";
    if (metadata.contains("ground") && metadata.at("ground").is_string()) {
        const std::string ground = metadata.at("ground").get<std::string>();
        if (isHexColor(ground)) next.baseColor = ground;
    }
    next.parts.reserve(blocks.size());
    for (const Json& block : blocks) {
        int x = 0, y = 0, z = 0;
        std::string color;
        if (!validServerBlock(block, x, y, z, color) ||
            !applyOneServerBlock(next, x, y, z, color)) {
            throw std::runtime_error("Server world contains an invalid block record.");
        }
    }
    map = std::move(next);
}

bool applyServerBlockEvent(BlockyardMap& map, const nlohmann::json& message) {
    if (!message.is_object() || !message.contains("type") || !message.at("type").is_string()) return false;
    const std::string type = message.at("type").get<std::string>();
    if (type == "blockSet") {
        int x = 0, y = 0, z = 0;
        std::string color;
        if (!validServerBlock(message, x, y, z, color)) return false;
        return applyOneServerBlock(map, x, y, z, color);
    }
    if (type == "blockRemoved") {
        if (!message.contains("x") || !message.contains("y") || !message.contains("z") ||
            !message.at("x").is_number_integer() || !message.at("y").is_number_integer() ||
            !message.at("z").is_number_integer()) return false;
        return applyOneServerBlock(map, message.at("x").get<int>(), message.at("y").get<int>(),
                                   message.at("z").get<int>(), std::nullopt);
    }
    if (type == "blocks") {
        if (!message.contains("changes") || !message.at("changes").is_array() ||
            message.at("changes").size() > 4096) return false;
        BlockyardMap next = map;
        for (const Json& change : message.at("changes")) {
            if (!change.is_object() || !change.contains("x") || !change.contains("y") ||
                !change.contains("z") || !change.at("x").is_number_integer() ||
                !change.at("y").is_number_integer() || !change.at("z").is_number_integer()) return false;
            const int x = change.at("x").get<int>();
            const int y = change.at("y").get<int>();
            const int z = change.at("z").get<int>();
            if (!change.contains("b")) return false;
            if (change.at("b").is_null()) {
                if (!applyOneServerBlock(next, x, y, z, std::nullopt)) return false;
            } else if (change.at("b").is_string()) {
                if (!applyOneServerBlock(next, x, y, z, change.at("b").get<std::string>())) return false;
            } else return false;
        }
        map = std::move(next);
        return true;
    }
    return false;
}

} // namespace blockyard
