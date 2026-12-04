#pragma once

#include "distance.hpp"

#include <cstddef>
#include <vector>

namespace cloudindex
{
    // Per-query work: one evaluation per point-to-query squared distance.
    // Excludes split-plane checks, heap comparisons, sorting, and construction.
    struct SearchStats
    {
        std::size_t distance_evaluations = 0;
        // One rectangle-containment check per visited point.
        std::size_t point_checks = 0;

        template<std::size_t Dimensions>
        double evaluate_distance(const Point<Dimensions>& point, const Point<Dimensions>& query)
        {
            ++distance_evaluations;
            return squared_distance(point, query);
        }
    };

    // Original input indices. Nearest returns zero or one; k-nearest is
    // ordered by distance then index. Radius/range results need not be sorted.
    struct SearchResult
    {
        std::vector<std::size_t> points;
        SearchStats stats;
    };
}
