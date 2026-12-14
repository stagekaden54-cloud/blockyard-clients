#include "blockyard/platform_identity.hpp"

#include <cassert>
#include <iostream>
#include <string_view>

int main() {
    using blockyard::platform::normalizeReported;

    assert(blockyard::platform::currentName() != std::string_view{});
    assert(normalizeReported("windows") == "Windows");
    assert(normalizeReported(" Android ") == "Android");
    assert(normalizeReported("IOS") == "iOS");
    assert(normalizeReported("xBoX") == "Xbox");
    assert(normalizeReported("ps5") == "PlayStation");
    assert(normalizeReported("macOS") == "macOS");
    assert(normalizeReported("") == "Unknown");
    assert(normalizeReported("pretend-console") == "Unknown");
    assert(normalizeReported("Windows<script>") == "Unknown");

    std::cout << "Platform identity tests passed.\n";
}
