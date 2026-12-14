#include "blockyard/player_identity.hpp"

#include <cassert>
#include <iostream>
#include <string>

int main() {
    using blockyard::identity::displayLabel;
    using blockyard::identity::normalizeStableId;

    assert(normalizeStableId("user-123") == "user-123");
    assert(normalizeStableId("bad id").empty());
    assert(normalizeStableId("mail@example.com").empty());
    assert(normalizeStableId(std::string(65, 'a')).empty());

    const std::string first = displayLabel("Builder", true, "alpha-a1", 12);
    const std::string second = displayLabel("Builder", true, "bravo-b2", 13);
    assert(first == "Builder (#alpha-a1)");
    assert(second == "Builder (#bravo-b2)");
    assert(displayLabel("Builder", true, "", 12) == "Builder (#room-12)");
    assert(displayLabel("Builder", false, "alpha-a1", 12) == "Builder");

    std::cout << "Player identity tests passed.\n";
}
