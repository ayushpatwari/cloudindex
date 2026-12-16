#include "cloudindex/csv.hpp"

#include <array>
#include <charconv>
#include <cmath>
#include <fstream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace cloudindex
{
namespace
{
std::string_view trim(std::string_view field)
{
    constexpr std::string_view whitespace = " \t\r\n\v\f";
    const auto first = field.find_first_not_of(whitespace);
    if (first == std::string_view::npos) return {};
    return field.substr(first, field.find_last_not_of(whitespace) - first + 1);
}

bool split_xyz(std::string_view row, std::array<std::string_view, 3>& fields)
{
    for (std::size_t axis = 0; axis < fields.size(); ++axis)
    {
        const auto comma = row.find(',');
        const bool last = axis + 1 == fields.size();
        if (last != (comma == std::string_view::npos)) return false;
        fields[axis] = trim(row.substr(0, comma));
        if (!last) row.remove_prefix(comma + 1);
    }
    return true;
}

bool parse_coordinate(std::string_view field, double& value)
{
    if (!field.empty() && field.front() == '+')
    {
        field.remove_prefix(1);
        if (!field.empty() && field.front() == '-') return false;
    }
    if (field.empty()) return false;
    const auto end = field.data() + field.size();
    const auto parsed = std::from_chars(field.data(), end, value);
    return parsed.ec == std::errc{} && parsed.ptr == end && std::isfinite(value);
}
}

std::vector<Point3d> load_point_cloud_csv(const std::filesystem::path& path)
{
    std::ifstream input(path, std::ios::binary);
    if (!input) throw std::runtime_error("Cannot open CSV: " + path.string());

    const auto invalid = [&path](std::size_t line, const char* reason)
    {
        return std::runtime_error(path.string() + ": line " + std::to_string(line) + ": " + reason);
    };
    std::string row;
    std::array<std::string_view, 3> fields;
    if (!std::getline(input, row)) throw invalid(1, "expected x,y,z header");
    std::string_view header(row);
    if (header.starts_with("\xEF\xBB\xBF")) header.remove_prefix(3);
    if (!split_xyz(header, fields) || fields != std::array<std::string_view, 3>{"x", "y", "z"})
        throw invalid(1, "expected x,y,z header");

    std::vector<Point3d> points;
    std::size_t line = 1;
    while (std::getline(input, row))
    {
        ++line;
        Point3d point;
        if (!split_xyz(row, fields)) throw invalid(line, "expected exactly three fields");
        for (std::size_t axis = 0; axis < fields.size(); ++axis)
            if (!parse_coordinate(fields[axis], point[axis]))
                throw invalid(line, "expected three finite coordinates");
        points.push_back(point);
    }
    if (input.bad() || !input.eof()) throw invalid(line + 1, "could not read CSV");
    return points;
}
}
