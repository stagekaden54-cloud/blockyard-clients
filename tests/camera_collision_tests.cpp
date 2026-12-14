#include "blockyard/camera_collision.hpp"

#include <cassert>
#include <cmath>
#include <iostream>

int main() {
    using namespace blockyard::camera;
    const Aabb wall{{4.0F, -2.0F, -2.0F}, {5.0F, 4.0F, 2.0F}};
    const float hit = firstHitFraction({0, 1, 0}, {10, 1, 0}, wall, 0.25F);
    assert(hit > 0.0F && hit < 0.5F);
    assert(firstHitFraction({0, 1, 5}, {10, 1, 5}, wall) == 1.0F);
    assert(firstHitFraction({0, 1, 0}, {0, 1, 10}, wall) == 1.0F);
    const Vec3 clipped = clampCameraPosition(
        {0, 1, 0}, {10, 1, 0}, &wall, 1, 0.25F);
    assert(clipped.x < 4.0F && clipped.x > 0.0F);
    const Aabb clear{{20, 20, 20}, {22, 22, 22}};
    const Vec3 unchanged = clampCameraPosition(
        {0, 1, 0}, {0, 5, -10}, &clear, 1);
    assert(std::abs(unchanged.y - 5.0F) < 0.001F);
    std::cout << "Camera collision tests passed.\n";
}
