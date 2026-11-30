#pragma once
#include "point2d.hpp"

#include <cmath>
#include <cstddef>
#include <random>
#include <stdexcept>
#include <vector>

namespace cloudindex
{
    inline std::vector<Point2d> generate_uniform_points(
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
        std::vector<Point2d> points;
        points.reserve(count);

        for (std::size_t i = 0; i < count; i++)
        {
            points.push_back(Point2d{distribution(engine), distribution(engine)});
        }

        return points;
    }
}
