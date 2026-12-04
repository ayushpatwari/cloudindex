#pragma once

#include <algorithm>
#include <cmath>

namespace cloudindex::viewer
{
struct OrbitCamera
{
    double yaw = -35.0;
    double pitch = 22.0;
    double distance = 440.0;

    void orbit(double horizontal_degrees, double vertical_degrees)
    {
        if (!std::isfinite(horizontal_degrees) || !std::isfinite(vertical_degrees)) return;
        yaw = std::remainder(yaw + horizontal_degrees, 360.0);
        pitch = std::clamp(pitch + vertical_degrees, -85.0, 85.0);
    }

    void zoom(double wheel_steps)
    {
        if (!std::isfinite(wheel_steps)) return;
        distance = std::clamp(distance * std::exp(-wheel_steps * 0.12), 140.0, 1500.0);
    }

    void reset() { *this = OrbitCamera{}; }
};
} // namespace cloudindex::viewer
