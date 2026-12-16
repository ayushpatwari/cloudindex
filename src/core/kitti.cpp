#include "cloudindex/kitti.hpp"

#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <string>

namespace cloudindex
{
std::vector<LidarPoint> load_kitti_scan(const std::filesystem::path& path)
{
    static_assert(sizeof(float) == 4 && std::numeric_limits<float>::is_iec559);
    std::ifstream input(path, std::ios::binary);
    if (!input) throw std::runtime_error("Cannot open KITTI scan: " + path.string());
    std::vector<LidarPoint> points;
    std::array<unsigned char, 16> bytes{};
    while (input.read(reinterpret_cast<char*>(bytes.data()), bytes.size()))
    {
        std::array<float, 4> values{};
        for (std::size_t field = 0; field < values.size(); ++field)
        {
            std::uint32_t bits = 0;
            for (unsigned byte = 0; byte < 4; ++byte)
                bits |= std::uint32_t{bytes[4 * field + byte]} << (8 * byte);
            values[field] = std::bit_cast<float>(bits);
            if (!std::isfinite(values[field]))
                throw std::runtime_error(path.string() + ": nonfinite field in KITTI record "
                                         + std::to_string(points.size() + 1));
        }
        points.push_back({{values[0], values[1], values[2]}, values[3]});
    }
    if (input.bad() || !input.eof() || input.gcount() != 0)
        throw std::runtime_error(path.string() + ": incomplete or unreadable KITTI record "
                                 + std::to_string(points.size() + 1));
    return points;
}
}
