#include "blockyard/game/physics.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <vector>

namespace blockyard::game {
namespace {

constexpr double kPi = std::numbers::pi_v<double>;
constexpr double kDegreesToRadians = kPi / 180.0;
constexpr double kPlayerRadius = 0.3;
constexpr double kPlayerHeight = 1.9;
constexpr double kWalkSpeed = 6.0;
constexpr double kJumpSpeed = 8.6;
constexpr double kJumpPadSpeed = 95.0;
constexpr double kGravity = 26.0;
constexpr double kMaxFallSpeed = 50.0;
constexpr double kKillY = -80.0;
constexpr double kSubstep = 1.0 / 120.0;
constexpr double kWorldLimit = 64.0;

[[nodiscard]] double clamp(double value, double low, double high) {
    return std::min(high, std::max(low, value));
}

[[nodiscard]] std::array<double, 2> toLocalXZ(double dx, double dz, double cosine, double sine) {
    return {dx * cosine - dz * sine, dx * sine + dz * cosine};
}

[[nodiscard]] std::array<double, 2> toWorldXZ(double x, double z, double cosine, double sine) {
    return {x * cosine + z * sine, -x * sine + z * cosine};
}

[[nodiscard]] bool collide(Player& player, const WorldPart& part) {
    if (part.off || part.passThrough) return false;

    const double dx = player.x - part.x;
    const double dz = player.z - part.z;
    if (std::isfinite(part.reach) && dx * dx + dz * dz > part.reach * part.reach) return false;

    const auto local = toLocalXZ(dx, dz, part.cosine, part.sine);
    const double feet = player.y - part.y;
    const double top = feet + kPlayerHeight;

    double horizontalMove = 0.0;
    double horizontalMoveX = 0.0;
    double horizontalMoveZ = 0.0;

    if (part.shape == PartShape::Cylinder) {
        const double nx = local[0] / (part.halfWidth + kPlayerRadius);
        const double nz = local[1] / (part.halfDepth + kPlayerRadius);
        const double radius = std::hypot(nx, nz);
        if (radius >= 1.0) return false;
        if (radius < 1e-6) {
            horizontalMoveX = part.halfWidth + kPlayerRadius;
            horizontalMove = horizontalMoveX;
        } else {
            horizontalMoveX = local[0] / radius - local[0];
            horizontalMoveZ = local[1] / radius - local[1];
            horizontalMove = std::hypot(horizontalMoveX, horizontalMoveZ);
        }
    } else {
        const double overlapX = part.halfWidth + kPlayerRadius - std::abs(local[0]);
        const double overlapZ = part.halfDepth + kPlayerRadius - std::abs(local[1]);
        if (overlapX <= 0.0 || overlapZ <= 0.0) return false;
        if (overlapX <= overlapZ) {
            horizontalMove = overlapX;
            horizontalMoveX = (local[0] >= 0.0 ? 1.0 : -1.0) * overlapX;
        } else {
            horizontalMove = overlapZ;
            horizontalMoveZ = (local[1] >= 0.0 ? 1.0 : -1.0) * overlapZ;
        }
    }

    double surface = part.halfHeight;
    if (part.shape == PartShape::Wedge) {
        const double t = (clamp(local[1] + kPlayerRadius, -part.halfDepth, part.halfDepth) +
                          part.halfDepth) / (2.0 * part.halfDepth);
        surface = -part.halfHeight + t * 2.0 * part.halfHeight;
    }

    const double up = surface - feet;
    const double down = top + part.halfHeight;
    if (up <= 0.0 || down <= 0.0) return false;

    const double upCost = player.verticalVelocity <= 0.0 ? up * 0.6 : up;
    const double minimumMove = std::min({horizontalMove, upCost, down});
    if (minimumMove == upCost) {
        player.y += up;
        if (player.verticalVelocity < 0.0) player.verticalVelocity = 0.0;
        player.onGround = true;
    } else if (minimumMove == down) {
        player.y -= down;
        if (player.verticalVelocity > 0.0) player.verticalVelocity = 0.0;
    } else {
        const auto worldMove = toWorldXZ(horizontalMoveX, horizontalMoveZ, part.cosine, part.sine);
        player.x += worldMove[0];
        player.z += worldMove[1];
    }
    return true;
}

void respawn(Player& player) {
    player.x = player.respawn[0];
    player.y = player.respawn[1];
    player.z = player.respawn[2];
    player.verticalVelocity = 0.0;
    player.yaw = 0.0;
    player.onGround = false;
    player.teleportLock = -1;
    ++player.deaths;
}

void substep(Player& player, const World& world, const Input& input, double dt, StepEvents& events) {
    double mx = input.directionX;
    double mz = input.directionZ;
    const double inputLength = std::hypot(mx, mz);
    if (inputLength > 1.0) {
        mx /= inputLength;
        mz /= inputLength;
    }
    if (inputLength > 0.05) player.yaw = std::atan2(mx, mz);

    player.runTime += dt;
    player.x += mx * kWalkSpeed * dt;
    player.z += mz * kWalkSpeed * dt;
    if (input.jump && player.onGround) player.verticalVelocity = kJumpSpeed;

    player.verticalVelocity = std::max(player.verticalVelocity - kGravity * dt, -kMaxFallSpeed);
    player.y += player.verticalVelocity * dt;
    player.onGround = false;

    for (int pass = 0; pass < 3; ++pass) {
        bool hit = false;
        for (const int index : world.solids) {
            if (collide(player, world.parts[static_cast<std::size_t>(index)])) hit = true;
        }
        if (!hit) break;
    }

    player.x = clamp(player.x, -kWorldLimit, kWorldLimit);
    player.z = clamp(player.z, -kWorldLimit, kWorldLimit);

    const bool inLava = std::any_of(world.lava.begin(), world.lava.end(), [&](int index) {
        return touching(player, world.parts[static_cast<std::size_t>(index)], 0.15);
    });
    if (player.y < kKillY || inLava) {
        respawn(player);
        events.died = true;
        return;
    }

    for (const int index : world.jumps) {
        const auto& part = world.parts[static_cast<std::size_t>(index)];
        if (player.verticalVelocity <= 12.0 && touching(player, part, 0.15)) {
            player.verticalVelocity = kJumpPadSpeed;
            events.bounce = true;
        }
    }

    if (!world.teleports.empty()) {
        const WorldPart* activePad = nullptr;
        for (const int index : world.teleports) {
            const auto& part = world.parts[static_cast<std::size_t>(index)];
            if (touching(player, part, 0.2)) {
                activePad = &part;
                break;
            }
        }

        if (activePad == nullptr) {
            player.teleportLock = -1;
        } else if (player.teleportLock != activePad->index) {
            std::vector<const WorldPart*> group;
            for (const int index : world.teleports) {
                const auto& part = world.parts[static_cast<std::size_t>(index)];
                if (part.link == activePad->link) group.push_back(&part);
            }
            const auto found = std::find(group.begin(), group.end(), activePad);
            if (!group.empty() && found != group.end()) {
                const auto current = static_cast<std::size_t>(found - group.begin());
                const WorldPart* destination = group[(current + 1) % group.size()];
                player.teleportLock = destination->index;
                if (destination != activePad) {
                    player.x = destination->x;
                    player.y = destination->y + destination->halfHeight + 0.05;
                    player.z = destination->z;
                    player.verticalVelocity = 0.0;
                    events.teleport = true;
                }
            }
        }
    }

    for (const int index : world.finishes) {
        const auto& part = world.parts[static_cast<std::size_t>(index)];
        if (!touching(player, part, 0.2)) continue;
        const double finishTime = player.runTime;
        ++player.wins;
        player.bestTime = player.bestTime > 0.0 ? std::min(player.bestTime, finishTime) : finishTime;
        player.runTime = 0.0;
        player.respawn = world.spawn;
        player.activeCheckpoint = -1;
        // A finish takes precedence over checkpoint feedback accumulated in
        // earlier physics substeps of this same simulation frame.
        events.checkpoint.reset();
        player.x = world.spawn[0];
        player.y = world.spawn[1];
        player.z = world.spawn[2];
        player.verticalVelocity = 0.0;
        player.teleportLock = -1;
        events.finish = finishTime;
        return;
    }

    int touchedCheckpoint = -1;
    double nearestCheckpointDistance = std::numeric_limits<double>::infinity();
    for (const int index : world.checkpoints) {
        const auto& part = world.parts[static_cast<std::size_t>(index)];
        if (!touching(player, part, 0.3)) continue;

        const double dx = player.x - part.x;
        const double dz = player.z - part.z;
        const double distance = dx * dx + dz * dz;
        if (distance < nearestCheckpointDistance ||
            (distance == nearestCheckpointDistance &&
             (touchedCheckpoint < 0 || part.index < touchedCheckpoint))) {
            nearestCheckpointDistance = distance;
            touchedCheckpoint = part.index;
        }
    }
    if (touchedCheckpoint >= 0 && player.activeCheckpoint != touchedCheckpoint) {
        const auto& part = world.parts[static_cast<std::size_t>(touchedCheckpoint)];
        player.activeCheckpoint = touchedCheckpoint;
        player.respawn = {part.x, part.y + part.halfHeight + 0.05, part.z};
        events.checkpoint = touchedCheckpoint;
    }

    for (const int index : world.coins) {
        const auto& coin = world.parts[static_cast<std::size_t>(index)];
        if (coin.off || player.takenCoins.contains(coin.index)) continue;
        const double dx = player.x - coin.x;
        const double dz = player.z - coin.z;
        if (dx * dx + dz * dz < std::pow(kPlayerRadius + 1.3, 2.0) &&
            coin.y > player.y - 1.0 && coin.y < player.y + kPlayerHeight + 1.0) {
            player.takenCoins.insert(coin.index);
            ++player.coins;
            events.coins.push_back(coin.index);
        }
    }
}

} // namespace

World buildWorld(const std::vector<MapPart>& mapParts, bool baseplate) {
    World world;
    bool haveSpawn = false;
    world.parts.reserve(mapParts.size() + (baseplate ? 1U : 0U));

    for (std::size_t i = 0; i < mapParts.size(); ++i) {
        const auto& source = mapParts[i];
        const double angle = source.rotationDegrees * kDegreesToRadians;
        WorldPart part;
        part.index = static_cast<int>(i);
        part.kind = source.kind;
        part.shape = source.shape;
        part.x = source.x;
        part.y = source.y;
        part.z = source.z;
        part.halfWidth = source.width / 2.0;
        part.halfHeight = source.height / 2.0;
        part.halfDepth = source.depth / 2.0;
        part.cosine = std::cos(angle);
        part.sine = std::sin(angle);
        part.reach = std::hypot(part.halfWidth, part.halfDepth) + kPlayerRadius + 0.5;
        part.link = source.link == 0 ? 1 : source.link;
        part.off = source.off;
        part.passThrough = source.passThrough;
        world.parts.push_back(part);

        const int index = static_cast<int>(i);
        if (source.kind == PartKind::Coin) {
            world.coins.push_back(index);
            continue;
        }

        world.solids.push_back(index);
        switch (source.kind) {
        case PartKind::Lava: world.lava.push_back(index); break;
        case PartKind::Checkpoint: world.checkpoints.push_back(index); break;
        case PartKind::Jump: world.jumps.push_back(index); break;
        case PartKind::Teleport: world.teleports.push_back(index); break;
        case PartKind::Finish: world.finishes.push_back(index); break;
        case PartKind::Spawn:
            if (!haveSpawn) {
                haveSpawn = true;
                world.spawn = {source.x, source.y + source.height / 2.0 + 0.05, source.z};
            }
            break;
        default: break;
        }
    }

    if (baseplate) {
        WorldPart ground;
        ground.index = static_cast<int>(world.parts.size());
        ground.kind = PartKind::Ground;
        ground.y = -0.5;
        ground.halfWidth = kWorldLimit;
        ground.halfHeight = 0.5;
        ground.halfDepth = kWorldLimit;
        ground.reach = std::numeric_limits<double>::infinity();
        world.parts.push_back(ground);
        world.solids.push_back(ground.index);
    }
    return world;
}

Player createPlayer(const World& world) {
    Player player;
    player.x = world.spawn[0];
    player.y = world.spawn[1];
    player.z = world.spawn[2];
    player.respawn = world.spawn;
    return player;
}

bool touching(const Player& player, const WorldPart& part, double grow) {
    if (part.off) return false;
    const double dx = player.x - part.x;
    const double dz = player.z - part.z;
    const double reach = part.reach + grow;
    if (dx * dx + dz * dz > reach * reach) return false;
    const auto local = toLocalXZ(dx, dz, part.cosine, part.sine);
    const double feet = player.y - part.y;
    return std::abs(local[0]) < part.halfWidth + kPlayerRadius + grow &&
           std::abs(local[1]) < part.halfDepth + kPlayerRadius + grow &&
           feet < part.halfHeight + grow &&
           feet + kPlayerHeight > -part.halfHeight - grow;
}

StepEvents stepPlayer(Player& player, const World& world, const Input& input, double deltaSeconds) {
    StepEvents events;
    double remaining = clamp(deltaSeconds, 0.0, 0.1);
    while (remaining > 1e-6) {
        const double dt = std::min(remaining, kSubstep);
        remaining -= dt;
        substep(player, world, input, dt, events);
        // A death ends this simulation step. Do not apply the same frame's
        // remaining movement input to the freshly respawned character.
        if (events.died) break;
    }
    return events;
}

} // namespace blockyard::game
