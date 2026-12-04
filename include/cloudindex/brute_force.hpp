#pragma once

#include "point.hpp"
#include "search_result.hpp"
#include "box.hpp"

#include <cstddef>
#include <span>
#include <vector>
#include <stdexcept>
#include <queue>
#include <algorithm>

namespace cloudindex
{
    template<std::size_t Dimensions>
    inline SearchResult nearest_neighbor(
        std::span<const Point<Dimensions>> points,
        const Point<Dimensions>& query
    )
    {
        SearchResult result;
        if (points.empty()) return result;

        std::size_t closestIndex = 0;
        double closestDistance = result.stats.evaluate_distance(points[0], query);
        for (std::size_t i = 1; i < points.size(); i++)
        {
            const double distance = result.stats.evaluate_distance(points[i], query);

            if (distance < closestDistance)
            {
                closestIndex = i;
                closestDistance = distance;
            }
        }

        result.points.push_back(closestIndex);
        return result;
    }

    template<std::size_t Dimensions>
    inline SearchResult radius_search(
        std::span<const Point<Dimensions>> points,
        const Point<Dimensions>& query,
        double radius
    )
    {
        if (radius < 0 || !std::isfinite(radius))
            throw std::invalid_argument("Radius must be legal");

        const double radiusSquared = radius * radius;
        SearchResult result;

        for (std::size_t i = 0; i < points.size(); i++)
        {
            const double distance = result.stats.evaluate_distance(points[i], query);
            if (distance <= radiusSquared)
                result.points.push_back(i);
        }

        return result;
    }

    template<std::size_t Dimensions>
    inline SearchResult k_nearest_neighbors(
        std::span<const Point<Dimensions>> points,
        const Point<Dimensions>& query,
        std::size_t k
    )
    {
        SearchResult result;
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
            const Candidate candidate{result.stats.evaluate_distance(points[i], query), i};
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
    template<std::size_t Dimensions>
    inline SearchResult range_search(std::span<const Point<Dimensions>> points, const Box<Dimensions>& bounds)
    {
        validate_box(bounds);
        SearchResult result;
        for (std::size_t i = 0; i < points.size(); ++i)
        {
            ++result.stats.point_checks;
            const auto& point = points[i];
            if (box_contains(bounds, point))
                result.points.push_back(i);
        }
        return result;
    }

    // Compatibility overloads forward to the single dimension-generic implementation.

    inline SearchResult nearest_neighbor(std::span<const Point2d> points, const Point2d& query)
    { return nearest_neighbor<2>(points, query); }
    inline SearchResult radius_search(std::span<const Point2d> points, const Point2d& query, double radius)
    { return radius_search<2>(points, query, radius); }
    inline SearchResult k_nearest_neighbors(std::span<const Point2d> points, const Point2d& query, std::size_t k)
    { return k_nearest_neighbors<2>(points, query, k); }
    inline SearchResult range_search(std::span<const Point2d> points, const Box2d& bounds)
    { return range_search<2>(points, bounds); }

    inline SearchResult nearest_neighbor(std::span<const Point3d> points, const Point3d& query)
    { return nearest_neighbor<3>(points, query); }
    inline SearchResult radius_search(std::span<const Point3d> points, const Point3d& query, double radius)
    { return radius_search<3>(points, query, radius); }
    inline SearchResult k_nearest_neighbors(std::span<const Point3d> points, const Point3d& query, std::size_t k)
    { return k_nearest_neighbors<3>(points, query, k); }
    inline SearchResult range_search(std::span<const Point3d> points, const Box3d& bounds)
    { return range_search<3>(points, bounds); }

}
