#pragma once

#include "point.hpp"
#include <cmath>

namespace cloudindex
{
template<std::size_t Dimensions>
inline double squared_distance(const Point<Dimensions>& a, const Point<Dimensions>& b)
{
    double result = 0.0;
    for (std::size_t axis = 0; axis < Dimensions; ++axis)
    {
        const double delta = a[axis] - b[axis];
        result += delta * delta;
    }
    return result;
}

template<std::size_t Dimensions>
inline double distance(const Point<Dimensions>& a, const Point<Dimensions>& b)
{
    return std::sqrt(squared_distance(a, b));
}
} // namespace cloudindex
