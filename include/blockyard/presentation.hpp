#pragma once

#include <string>

namespace blockyard {

// Renderer-facing snapshots. Kept free of raylib types so shared runtime code
// and platform-specific renderers can exchange presentation data.
struct RemotePlayer final {
    int id{0};
    std::string name;
    std::string color;
    double x{0.0};
    double y{0.0};
    double z{0.0};
    double rotationY{0.0};
    bool moving{false};
    std::string platform{"Unknown"};
    std::string identityId;
    bool identityStable{false};
};

struct ChatMessageLine final {
    std::string sender;
    std::string text;
    bool system{false};
};

} // namespace blockyard
