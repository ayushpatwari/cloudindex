#pragma once
#include "point.hpp"
#include <filesystem>
#include <vector>

namespace cloudindex
{
struct LidarPoint
{
    Point3d position;
    float intensity;
};

std::vector<LidarPoint> load_kitti_scan(const std::filesystem::path& path);
}
