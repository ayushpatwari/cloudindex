#pragma once

#include "point2d.hpp"
#include "distance.hpp"

#include <optional>
#include <cstddef>
#include <span>
#include <vector>
#include <stdexcept>
#include <queue>
#include <algorithm>

namespace cloudindex
{
    struct Nearest {
        std::optional<std::size_t> point;
        std::size_t evaluations = 0;
    };

    struct RadiusResult{
        std::vector<std::size_t> points;
        std::size_t evaluations = 0;
    };

    struct KNearestResult {
        std::vector<std::size_t> points;
        std::size_t evaluations = 0;
    };

    inline Nearest nearest_neighbor(
        std::span<const Point2d> points,
        const Point2d& query
    )
    {
        if (points.empty()) return Nearest{std::nullopt};

        std::size_t closestIndex = 0;
        double closestDistance = squared_distance(points[0], query);
        std::size_t evaluations = 1;
        for (std::size_t i = 1; i < points.size(); i++)
        {
            const double distance = squared_distance(points[i], query);
            evaluations++;

            if (distance < closestDistance)
            {
                closestIndex = i;
                closestDistance = distance;
            }
        }

        return Nearest{closestIndex, evaluations};
    }

    inline RadiusResult radius_search(
        std::span<const Point2d> points,
        const Point2d& query,
        double radius
    )
    {
        if (radius < 0 || !std::isfinite(radius))
            throw std::invalid_argument("Radius must be legal");

        const double radiusSquared = radius * radius;
        RadiusResult result;

        for (std::size_t i = 0; i < points.size(); i++)
        {
            const double distance = squared_distance(points[i], query);
            if (distance <= radiusSquared)
                result.points.push_back(i);
        }

        result.evaluations = points.size();
        return result;
    }

    inline KNearestResult k_nearest_neighbors(
        std::span<const Point2d> points,
        const Point2d& query,
        std::size_t k
    )
    {
        KNearestResult result;
        if (points.empty() || k == 0)
            return result;

        const std::size_t limit = std::min(k, points.size());
        struct Candidate
        {
            double distance_squared;
            std::size_t index;
        };

        const auto compare = [](const Candidate& a, const Candidate& b)
        {
            if (a.distance_squared != b.distance_squared)
                return a.distance_squared < b.distance_squared;
            return a.index < b.index;
        };

        // The worst retained candidate is on top: farthest, then largest index.
        std::priority_queue candidates(compare, std::vector<Candidate>{});
        for (std::size_t i = 0; i < points.size(); ++i)
        {
            const Candidate candidate{squared_distance(points[i], query), i};
            ++result.evaluations;
            if (candidates.size() < limit)
                candidates.push(candidate);
            else if (compare(candidate, candidates.top()))
            {
                candidates.pop();
                candidates.push(candidate);
            }
        }

        result.points.reserve(limit);
        while (!candidates.empty())
        {
            result.points.push_back(candidates.top().index);
            candidates.pop();
        }
        std::reverse(result.points.begin(), result.points.end());
        return result;
    }
}
