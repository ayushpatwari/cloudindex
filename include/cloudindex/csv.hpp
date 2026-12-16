#pragma once

#include "point.hpp"

#include <filesystem>
#include <vector>

namespace cloudindex
{
// Read a required x,y,z header and one finite XYZ point per row.
std::vector<Point3d> load_point_cloud_csv(const std::filesystem::path& path);
}
