#pragma once

#include "point.hpp"
#include <cmath>
#include <stdexcept>

namespace cloudindex
{
template<std::size_t Dimensions>
struct Box
{
    Point<Dimensions> min;
    Point<Dimensions> max;
};
using Box2d = Box<2>;
using Box3d = Box<3>;

template<std::size_t Dimensions>
inline void validate_box(const Box<Dimensions>& bounds)
{
    for (std::size_t axis = 0; axis < Dimensions; ++axis)
        if (!std::isfinite(bounds.min[axis]) || !std::isfinite(bounds.max[axis])
            || bounds.min[axis] > bounds.max[axis])
            throw std::invalid_argument("Box bounds must be finite and ordered");
}

template<std::size_t Dimensions>
inline bool box_contains(const Box<Dimensions>& bounds, const Point<Dimensions>& point)
{
    for (std::size_t axis = 0; axis < Dimensions; ++axis)
        if (!(bounds.min[axis] <= point[axis] && point[axis] <= bounds.max[axis]))
            return false;
    return true;
}
} // namespace cloudindex
