#include "blockyard/game/physics.hpp"

#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>

using namespace blockyard::game;

namespace {

void testSpawnAndGround() {
    const std::vector<MapPart> map{
        MapPart{.kind = PartKind::Spawn, .x = 0.0, .y = 0.5, .z = 0.0,
                .width = 6.0, .height = 1.0, .depth = 6.0}
    };
    const World world = buildWorld(map);
    Player player = createPlayer(world);
    assert(std::abs(player.y - 1.05) < 1e-9);

    for (int i = 0; i < 120; ++i) {
        (void)stepPlayer(player, world, Input{}, 1.0 / 30.0);
    }
    assert(player.onGround);
    assert(std::abs(player.y - 1.0) < 1e-6);
}

void testHorizontalMovement() {
    const World world = buildWorld({});
    Player player = createPlayer(world);
    for (int i = 0; i < 120; ++i) {
        (void)stepPlayer(player, world, Input{}, 1.0 / 30.0);
    }
    const double startX = player.x;
    for (int i = 0; i < 30; ++i) {
        (void)stepPlayer(player, world, Input{.directionX = 1.0}, 1.0 / 30.0);
    }
    assert(player.x > startX + 5.0);
    assert(player.x < startX + 7.0);
}

void testCoinCollection() {
    const std::vector<MapPart> map{
        MapPart{.kind = PartKind::Coin, .x = 0.0, .y = 2.0, .z = 0.0,
                .width = 2.0, .height = 2.0, .depth = 2.0}
    };
    const World world = buildWorld(map);
    Player player = createPlayer(world);
    const StepEvents events = stepPlayer(player, world, Input{}, 1.0 / 30.0);
    assert(player.coins == 1);
    assert(events.coins.size() == 1);
    assert(events.coins.front() == 0);
}

void testLavaRespawn() {
    const std::vector<MapPart> map{
        MapPart{.kind = PartKind::Spawn, .x = 10.0, .y = 0.5, .z = 10.0,
                .width = 6.0, .height = 1.0, .depth = 6.0},
        MapPart{.kind = PartKind::Lava, .x = 0.0, .y = 0.5, .z = 0.0,
                .width = 8.0, .height = 1.0, .depth = 8.0}
    };
    const World world = buildWorld(map);
    Player player = createPlayer(world);
    player.x = 0.0;
    player.y = 0.0;
    player.z = 0.0;
    const StepEvents events = stepPlayer(player, world, Input{}, 1.0 / 30.0);
    assert(events.died);
    assert(player.deaths == 1);
    assert(std::abs(player.x - 10.0) < 1e-9);
    assert(std::abs(player.z - 10.0) < 1e-9);
}


void testJump() {
    const World world = buildWorld({});
    Player player = createPlayer(world);
    for (int i = 0; i < 120; ++i) {
        (void)stepPlayer(player, world, Input{}, 1.0 / 30.0);
    }
    assert(player.onGround);
    (void)stepPlayer(player, world, Input{.jump = true}, 1.0 / 30.0);
    assert(player.verticalVelocity > 0.0);
    assert(player.y > 0.2);
}

void testCheckpoint() {
    const std::vector<MapPart> map{
        MapPart{.kind = PartKind::Spawn, .x = 10.0, .y = 0.5, .z = 10.0,
                .width = 6.0, .height = 1.0, .depth = 6.0},
        MapPart{.kind = PartKind::Checkpoint, .x = 0.0, .y = 0.5, .z = 0.0,
                .width = 6.0, .height = 1.0, .depth = 6.0}
    };
    const World world = buildWorld(map);
    Player player = createPlayer(world);
    player.x = 0.0;
    player.y = 0.0;
    player.z = 0.0;
    const StepEvents events = stepPlayer(player, world, Input{}, 1.0 / 30.0);
    assert(events.checkpoint.has_value());
    assert(*events.checkpoint == 1);
    assert(std::abs(player.respawn[0]) < 1e-9);
}

void testTeleport() {
    const std::vector<MapPart> map{
        MapPart{.kind = PartKind::Teleport, .x = 0.0, .y = 0.5, .z = 0.0,
                .width = 4.0, .height = 1.0, .depth = 4.0, .link = 3},
        MapPart{.kind = PartKind::Teleport, .x = 20.0, .y = 0.5, .z = 0.0,
                .width = 4.0, .height = 1.0, .depth = 4.0, .link = 3}
    };
    const World world = buildWorld(map);
    Player player = createPlayer(world);
    player.x = 0.0;
    player.y = 0.0;
    player.z = 0.0;
    const StepEvents events = stepPlayer(player, world, Input{}, 1.0 / 30.0);
    assert(events.teleport);
    assert(std::abs(player.x - 20.0) < 1e-9);
}

void testWorldWithoutBaseplate() {
    const World world = buildWorld({}, false);
    assert(world.parts.empty());
    assert(world.solids.empty());
}

void testFinish() {
    const std::vector<MapPart> map{
        MapPart{.kind = PartKind::Spawn, .x = 10.0, .y = 0.5, .z = 10.0,
                .width = 6.0, .height = 1.0, .depth = 6.0},
        MapPart{.kind = PartKind::Finish, .x = 0.0, .y = 0.5, .z = 0.0,
                .width = 8.0, .height = 1.0, .depth = 8.0}
    };
    const World world = buildWorld(map);
    Player player = createPlayer(world);
    player.x = 0.0;
    player.y = 0.0;
    player.z = 0.0;
    const StepEvents events = stepPlayer(player, world, Input{}, 1.0 / 30.0);
    assert(events.finish.has_value());
    assert(player.wins == 1);
    assert(std::abs(player.x - 10.0) < 1e-9);
}


void testFallBelowWorldRespawnsAndResetsMovementState() {
    const World world = buildWorld({}, false);
    Player player = createPlayer(world);
    player.x = 12.0;
    player.y = -81.0;
    player.z = -7.0;
    player.verticalVelocity = -20.0;
    player.yaw = 1.25;
    player.onGround = true;
    player.teleportLock = 42;

    const StepEvents events = stepPlayer(
        player, world, Input{.directionX = 1.0, .directionZ = 0.0}, 1.0 / 30.0
    );
    assert(events.died);
    assert(player.deaths == 1);
    assert(std::abs(player.x - world.spawn[0]) < 1e-9);
    assert(std::abs(player.y - world.spawn[1]) < 1e-9);
    assert(std::abs(player.z - world.spawn[2]) < 1e-9);
    assert(player.verticalVelocity == 0.0);
    assert(player.yaw == 0.0);
    assert(!player.onGround);
    assert(player.teleportLock == -1);
}


void testCheckpointIdentitySwitchingAndDuplicateSuppression() {
    const std::vector<MapPart> map{
        MapPart{.kind = PartKind::Spawn, .x = 10.0, .y = 0.5, .z = 10.0,
                .width = 6.0, .height = 1.0, .depth = 6.0},
        MapPart{.kind = PartKind::Checkpoint, .x = 0.0, .y = 0.5, .z = 0.0,
                .width = 4.0, .height = 1.0, .depth = 4.0},
        MapPart{.kind = PartKind::Checkpoint, .x = 0.0, .y = 0.5, .z = 0.0,
                .width = 4.0, .height = 1.0, .depth = 4.0},
        MapPart{.kind = PartKind::Checkpoint, .x = 20.0, .y = 0.5, .z = 0.0,
                .width = 4.0, .height = 1.0, .depth = 4.0}
    };
    const World world = buildWorld(map);
    Player player = createPlayer(world);

    player.x = 0.0;
    player.y = 0.0;
    player.z = 0.0;
    const StepEvents first = stepPlayer(player, world, Input{}, 1.0 / 60.0);
    assert(first.checkpoint == 1);
    assert(player.activeCheckpoint == 1);
    assert(std::abs(player.respawn[0]) < 1e-9);

    const StepEvents repeated = stepPlayer(player, world, Input{}, 1.0 / 60.0);
    assert(!repeated.checkpoint.has_value());
    assert(player.activeCheckpoint == 1);

    player.x = 20.0;
    const StepEvents second = stepPlayer(player, world, Input{}, 1.0 / 60.0);
    assert(second.checkpoint == 3);
    assert(player.activeCheckpoint == 3);
    assert(std::abs(player.respawn[0] - 20.0) < 1e-9);
}


void testFinishClearsEarlierCheckpointEventInSameStep() {
    const std::vector<MapPart> map{
        MapPart{.kind = PartKind::Checkpoint, .x = -0.3, .y = 0.5, .z = 0.0,
                .width = 1.0, .height = 1.0, .depth = 1.0},
        MapPart{.kind = PartKind::Finish, .x = 0.5, .y = 0.5, .z = 0.0,
                .width = 0.5, .height = 1.0, .depth = 0.5}
    };
    const World world = buildWorld(map);
    Player player = createPlayer(world);
    player.x = -0.4;
    player.y = 0.0;
    player.z = 0.0;

    const StepEvents events = stepPlayer(
        player, world, Input{.directionX = 1.0}, 1.0 / 30.0
    );
    assert(events.finish.has_value());
    assert(!events.checkpoint.has_value());
    assert(player.activeCheckpoint == -1);
    assert(std::abs(player.respawn[0] - world.spawn[0]) < 1e-9);
}

} // namespace

int main() {
    testSpawnAndGround();
    testHorizontalMovement();
    testCoinCollection();
    testLavaRespawn();
    testFallBelowWorldRespawnsAndResetsMovementState();
    testJump();
    testCheckpoint();
    testCheckpointIdentitySwitchingAndDuplicateSuppression();
    testFinishClearsEarlierCheckpointEventInSameStep();
    testTeleport();
    testWorldWithoutBaseplate();
    testFinish();
    std::cout << "All Blockyard physics tests passed.\n";
    return 0;
}
