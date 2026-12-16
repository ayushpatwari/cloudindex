#pragma once
#include "point.hpp"

#include <algorithm>
#include <cmath>
#include <span>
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


    // Pick a center uniformly, then add independent Gaussian noise on each axis.
    template<std::size_t Dimensions>
    std::vector<Point<Dimensions>> generate_clustered_points(
        std::size_t count, std::span<const Point<Dimensions>> centers,
        double deviation, unsigned int seed)
    {
        if (centers.empty() || !std::isfinite(deviation) || deviation <= 0)
            throw std::invalid_argument("Cluster centers and positive finite deviation required");
        for (const auto& center : centers)
            for (std::size_t axis = 0; axis < Dimensions; ++axis)
                if (!std::isfinite(center[axis]))
                    throw std::invalid_argument("Cluster centers must be finite");

        std::mt19937 engine(seed);
        std::uniform_int_distribution<std::size_t> choose(0, centers.size() - 1);
        std::normal_distribution<double> noise(0, deviation);
        std::vector<Point<Dimensions>> points;
        points.reserve(count);
        for (std::size_t i = 0; i < count; ++i)
        {
            auto point = centers[choose(engine)];
            for (std::size_t axis = 0; axis < Dimensions; ++axis)
            {
                point[axis] += noise(engine);
                if (!std::isfinite(point[axis]))
                    throw std::overflow_error("Cluster sample is outside the finite coordinate range");
            }
            points.push_back(point);
        }
        return points;
    }
}
