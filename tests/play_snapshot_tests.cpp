#include "blockyard/play_snapshot.hpp"

#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>
#include <string>

int main() {
    blockyard::game::Player player;
    player.coins = 3;
    player.deaths = 1;
    player.activeCheckpoint = 2;
    player.wins = 1;
    player.bestTime = 12.5;

    const std::string hud = blockyard::encodePlayHud(player, true, "Connected");
    assert(hud == "3\t1\t2\t1\t12.500000\t1\tConnected");

    const std::string offline = blockyard::encodePlayHud(
        blockyard::game::Player{}, false, "Map\nsync\tfailed"
    );
    assert(offline == "0\t0\t-1\t0\t0.000000\t0\tMap sync failed");

    blockyard::game::Player broken;
    broken.bestTime = std::numeric_limits<double>::quiet_NaN();
    const std::string safeTime = blockyard::encodePlayHud(broken, false, "Offline");
    assert(safeTime == "0\t0\t-1\t0\t0.000000\t0\tOffline");

    const std::string separator(1, '\x1f');
    const std::string chat = blockyard::encodeChatLog({
        {"System", "You respawned.", true},
        {"Ada", "hello\nthere", false}
    });
    assert(chat == "1" + separator + "System" + separator + "You respawned.\n0" + separator + "Ada" + separator + "hellothere");
    assert(blockyard::encodeChatLog({}).empty());

    std::cout << "Play snapshot tests passed.\n";
}
