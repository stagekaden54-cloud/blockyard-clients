#include "blockyard/network/client.hpp"

#include <cstdlib>
#include <iostream>

namespace {

int failures = 0;

void expect(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        ++failures;
    }
}

} // namespace

int main() {
    using namespace blockyard::network;

    expect(kMinimumReconnectWaitMilliseconds == 1000,
           "reconnect backoff starts at one second");
    expect(kMaximumReconnectWaitMilliseconds == 15000,
           "reconnect backoff is capped at fifteen seconds");

    expect(!isTerminalServerCloseCode(1000),
           "standard WebSocket close codes remain eligible for recovery");
    expect(!isTerminalServerCloseCode(1012),
           "service restart close code remains eligible for recovery");
    expect(isTerminalServerCloseCode(4003),
           "room-full close code is terminal");
    expect(isTerminalServerCloseCode(4004),
           "world-not-found close code is terminal");
    expect(isTerminalServerCloseCode(4005),
           "unpublished-world close code is terminal");
    expect(isTerminalServerCloseCode(4999),
           "other application close codes are treated as terminal");

    if (failures != 0) {
        std::cerr << failures << " network client test(s) failed.\n";
        return EXIT_FAILURE;
    }

    std::cout << "All network client recovery policy tests passed.\n";
    return EXIT_SUCCESS;
}
