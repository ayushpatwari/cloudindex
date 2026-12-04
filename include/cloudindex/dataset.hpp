#pragma once
#include "point.hpp"

#include <cmath>
#include <cstddef>
#include <random>
#include <stdexcept>
#include <vector>

namespace cloudindex
{
    template<std::size_t Dimensions>
    inline std::vector<Point<Dimensions>> generate_uniform_points(
        std::size_t count,
        double min_coordinate,
        double max_coordinate,
        unsigned int seed
    )
    {
        if (min_coordinate >= max_coordinate
            || !std::isfinite(min_coordinate)
            || !std::isfinite(max_coordinate)
        ) throw std::invalid_argument("Min and max must be valid and min must be less than max");

        std::mt19937 engine(seed);
        std::uniform_real_distribution<double> distribution(min_coordinate, max_coordinate);
        std::vector<Point<Dimensions>> points;
        points.reserve(count);

        for (std::size_t i = 0; i < count; i++)
        {
            Point<Dimensions> point;
            for (std::size_t axis = 0; axis < Dimensions; ++axis)
                point[axis] = distribution(engine);
            points.push_back(point);
        }

        return points;
    }
    inline std::vector<Point2d> generate_uniform_points(
        std::size_t count, double min_coordinate, double max_coordinate, unsigned int seed)
    {
        return generate_uniform_points<2>(count, min_coordinate, max_coordinate, seed);
    }

}
