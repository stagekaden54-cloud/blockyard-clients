#pragma once

#include <algorithm>
#include <cstddef>
#include <cmath>

namespace blockyard::camera {

struct Vec3 final { float x{}, y{}, z{}; };
struct Aabb final { Vec3 minimum; Vec3 maximum; };

// Returns the first intersection fraction along [start, end], or 1 when clear.
// The box is expanded by clearance so the camera keeps a small gap from walls.
[[nodiscard]] inline float firstHitFraction(
    Vec3 start, Vec3 end, Aabb box, float clearance = 0.3F
) noexcept {
    if (!std::isfinite(clearance) || clearance < 0.0F) return 1.0F;
    box.minimum.x -= clearance; box.minimum.y -= clearance; box.minimum.z -= clearance;
    box.maximum.x += clearance; box.maximum.y += clearance; box.maximum.z += clearance;
    const float origin[3]{start.x, start.y, start.z};
    const float delta[3]{end.x - start.x, end.y - start.y, end.z - start.z};
    const float low[3]{box.minimum.x, box.minimum.y, box.minimum.z};
    const float high[3]{box.maximum.x, box.maximum.y, box.maximum.z};
    float enter = 0.0F;
    float leave = 1.0F;
    for (int axis = 0; axis < 3; ++axis) {
        if (std::abs(delta[axis]) < 1.0e-7F) {
            if (origin[axis] < low[axis] || origin[axis] > high[axis]) return 1.0F;
            continue;
        }
        float a = (low[axis] - origin[axis]) / delta[axis];
        float b = (high[axis] - origin[axis]) / delta[axis];
        if (a > b) std::swap(a, b);
        enter = std::max(enter, a);
        leave = std::min(leave, b);
        if (enter > leave) return 1.0F;
    }
    return (leave < 0.0F || enter > 1.0F) ? 1.0F : std::clamp(enter, 0.0F, 1.0F);
}

[[nodiscard]] inline Vec3 clampCameraPosition(
    Vec3 target, Vec3 desired, const Aabb* boxes, std::size_t count,
    float clearance = 0.3F
) noexcept {
    float nearest = 1.0F;
    for (std::size_t i = 0; i < count; ++i) {
        nearest = std::min(nearest, firstHitFraction(target, desired, boxes[i], clearance));
    }
    // Preserve the exact desired position when no obstacle intersects the boom.
    if (nearest >= 1.0F) return desired;
    const float fraction = std::max(0.0F, nearest - 0.015F);
    return {
        target.x + (desired.x - target.x) * fraction,
        target.y + (desired.y - target.y) * fraction,
        target.z + (desired.z - target.z) * fraction
    };
}

} // namespace blockyard::camera
