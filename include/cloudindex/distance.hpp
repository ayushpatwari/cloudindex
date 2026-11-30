#pragma once
#include "point2d.hpp"

#include <cmath>

namespace cloudindex
{
    inline double squared_distance(const Point2d& a, const Point2d& b)
    {
        const double dx = a.x - b.x;
        const double dy = a.y - b.y;
        return dx * dx + dy * dy;
    }

    inline double distance(const Point2d& a, const Point2d& b)
    {
        return std::sqrt(squared_distance(a, b));
    }
}
