#pragma once

#include <array>
#include <optional>
#include <unordered_set>
#include <vector>

namespace blockyard::game {

enum class PartKind { Block, Lava, Spawn, Checkpoint, Coin, Jump, Teleport, Finish, Ground };
enum class PartShape { Box, Wedge, Cylinder };

struct MapPart {
    PartKind kind{PartKind::Block};
    PartShape shape{PartShape::Box};
    double x{0.0}, y{0.0}, z{0.0};
    double width{4.0}, height{4.0}, depth{4.0};
    double rotationDegrees{0.0};
    int link{1};
    bool off{false};
    bool passThrough{false};
};

struct WorldPart {
    int index{-1};
    PartKind kind{PartKind::Block};
    PartShape shape{PartShape::Box};
    double x{0.0}, y{0.0}, z{0.0};
    double halfWidth{2.0}, halfHeight{2.0}, halfDepth{2.0};
    double cosine{1.0}, sine{0.0};
    double reach{0.0};
    int link{1};
    bool off{false};
    bool passThrough{false};
};

struct World {
    std::vector<WorldPart> parts;
    std::vector<int> solids, coins, lava, checkpoints, jumps, teleports, finishes;
    std::array<double, 3> spawn{0.0, 0.1, 0.0};
};

struct Player {
    double x{0.0}, y{0.1}, z{0.0};
    double verticalVelocity{0.0};
    double yaw{0.0};
    bool onGround{false};
    int coins{0};
    int deaths{0};
    std::array<double, 3> respawn{0.0, 0.1, 0.0};
    int activeCheckpoint{-1};
    std::unordered_set<int> takenCoins;
    double runTime{0.0};
    double bestTime{0.0};
    int wins{0};
    int teleportLock{-1};
};

struct Input {
    double directionX{0.0};
    double directionZ{0.0};
    bool jump{false};
};

struct StepEvents {
    std::vector<int> coins;
    bool died{false};
    std::optional<int> checkpoint;
    bool bounce{false};
    bool teleport{false};
    std::optional<double> finish;
};

[[nodiscard]] World buildWorld(const std::vector<MapPart>& mapParts, bool baseplate = true);
[[nodiscard]] Player createPlayer(const World& world);
[[nodiscard]] bool touching(const Player& player, const WorldPart& part, double grow = 0.0);
[[nodiscard]] StepEvents stepPlayer(Player& player, const World& world, const Input& input, double deltaSeconds);

} // namespace blockyard::game
