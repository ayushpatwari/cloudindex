#include "cloudindex/brute_force.hpp"
#include "cloudindex/kdtree.hpp"

#include <gtest/gtest.h>

#include <random>
#include <limits>
#include <vector>

namespace
{
using namespace cloudindex;

TEST(SearchCounters, EmptyInputsPerformNoDistanceEvaluations)
{
    KDTree tree;
    const std::vector<Point2d> points;
    const Point2d query{0, 0};
    const auto brute = nearest_neighbor(points, query);
    const auto indexed = tree.nearest_neighbor(query);
    EXPECT_TRUE(brute.points.empty());
    EXPECT_TRUE(indexed.points.empty());
    EXPECT_EQ(brute.stats.distance_evaluations, 0u);
    EXPECT_EQ(indexed.stats.distance_evaluations, 0u);
    const auto radius = radius_search(points, query, 1);
    const auto k = k_nearest_neighbors(points, query, 5);
    EXPECT_TRUE(radius.points.empty());
    EXPECT_TRUE(k.points.empty());
    EXPECT_EQ(radius.stats.distance_evaluations, 0u);
    EXPECT_EQ(k.stats.distance_evaluations, 0u);
}

TEST(SearchCounters, SingletonIsEvaluatedExactlyOnceByEverySearch)
{
    const std::vector<Point2d> points{{1.25, -2.5}};
    const Point2d query{0, 0};
    KDTree tree;
    tree.build(points);
    const auto indexed = tree.nearest_neighbor(query);
    ASSERT_EQ(indexed.points.size(), 1u);
    EXPECT_EQ(indexed.points.front(), 0u);
    EXPECT_EQ(indexed.stats.distance_evaluations, 1u);
    EXPECT_EQ(nearest_neighbor(points, query).stats.distance_evaluations, 1u);
    EXPECT_EQ(radius_search(points, query, 0).stats.distance_evaluations, 1u);
    EXPECT_EQ(k_nearest_neighbors(points, query, 10).stats.distance_evaluations, 1u);
}

TEST(SearchCounters, BruteForceScansEveryPointRegardlessOfMatchCount)
{
    const std::vector<Point2d> points{{-2, 0}, {0, 0}, {2, 0}, {4, 0}};
    const Point2d query{0, 0};
    EXPECT_EQ(nearest_neighbor(points, query).stats.distance_evaluations, points.size());
    for (double radius : {0.0, 1.0, 100.0})
        EXPECT_EQ(radius_search(points, query, radius).stats.distance_evaluations, points.size());
    for (std::size_t k : {1u, 2u, 10u})
        EXPECT_EQ(k_nearest_neighbors(points, query, k).stats.distance_evaluations, points.size());
    const auto zero = k_nearest_neighbors(points, query, 0);
    EXPECT_TRUE(zero.points.empty());
    EXPECT_EQ(zero.stats.distance_evaluations, 0u);
}

TEST(SearchCounters, RadiusAndKResultsArePreserved)
{
    const std::vector<Point2d> points{{-2, 0}, {0, 0}, {2, 0}, {4, 0}};
    EXPECT_EQ(radius_search(points, {0, 0}, 2).points,
              (std::vector<std::size_t>{0, 1, 2}));
    EXPECT_EQ(k_nearest_neighbors(points, {0, 0}, 3).points,
              (std::vector<std::size_t>{1, 0, 2}));
    EXPECT_THROW(radius_search(points, {0, 0}, -1), std::invalid_argument);
}

TEST(KDTreeSearch, FindsCloserPointAcrossTheSplit)
{
    const std::vector<Point2d> points{{1, 0}, {5, 100}, {5.1, 0}};
    KDTree tree;
    tree.build(points);
    const auto result = tree.nearest_neighbor({4.9, 0});
    ASSERT_EQ(result.points.size(), 1u);
    EXPECT_EQ(result.points.front(), 2u);
    EXPECT_LE(result.stats.distance_evaluations, points.size());
}

TEST(KDTreeSearch, EqualPlaneDistanceStillSearchesFarSideForSmallerIndex)
{
    // Root is (0,100); query takes the right side first. The far candidate
    // ties the current best exactly at the pruning boundary.
    const std::vector<Point2d> points{{0, 0}, {0, 100}, {2, 0}};
    KDTree tree;
    tree.build(points);
    const auto result = tree.nearest_neighbor({1, 0});
    ASSERT_EQ(result.points.size(), 1u);
    EXPECT_EQ(result.points.front(), 0u);
    EXPECT_EQ(result.stats.distance_evaluations, 3u);
}

TEST(KDTreeSearch, DuplicatePointsUseSmallestIndexAndVisitEachPointOnce)
{
    const std::vector<Point2d> points(31, Point2d{2.5, -3.5});
    KDTree tree;
    tree.build(points);
    const auto result = tree.nearest_neighbor({2.5, -3.5});
    ASSERT_EQ(result.points.size(), 1u);
    EXPECT_EQ(result.points.front(), 0u);
    EXPECT_EQ(result.stats.distance_evaluations, points.size());
}

TEST(KDTreeSearch, PrunesAndResetsCountersForEveryQuery)
{
    std::vector<Point2d> points;
    for (int i = 0; i < 127; ++i)
        points.push_back({static_cast<double>(i), 0});
    KDTree tree;
    tree.build(points);
    const auto first = tree.nearest_neighbor({-1, 0});
    const auto second = tree.nearest_neighbor({-1, 0});
    EXPECT_EQ(first.points, (std::vector<std::size_t>{0}));
    EXPECT_EQ(second.points, first.points);
    EXPECT_GT(first.stats.distance_evaluations, 0u);
    EXPECT_LT(first.stats.distance_evaluations, points.size());
    EXPECT_EQ(second.stats.distance_evaluations, first.stats.distance_evaluations);
    EXPECT_EQ(nearest_neighbor(points, {-1, 0}).stats.distance_evaluations, points.size());
    tree.build({});
    const auto empty = tree.nearest_neighbor({-1, 0});
    EXPECT_TRUE(empty.points.empty());
    EXPECT_EQ(empty.stats.distance_evaluations, 0u);
}

TEST(KDTreeSearch, MatchesBruteForceForSeededCloudsAndExactMatches)
{
    std::mt19937 engine(42);
    std::uniform_real_distribution<double> distribution(-100, 100);
    KDTree tree;
    for (std::size_t count = 0; count <= 128; ++count)
    {
        SCOPED_TRACE(count);
        std::vector<Point2d> points;
        for (std::size_t i = 0; i < count; ++i)
            points.push_back({distribution(engine), distribution(engine)});
        tree.build(points);
        auto verify = [&](const Point2d& query) {
            const auto result = tree.nearest_neighbor(query);
            const auto brute = nearest_neighbor(points, query);
            EXPECT_EQ(result.points, brute.points);
            EXPECT_EQ(brute.stats.distance_evaluations, points.size());
            EXPECT_LE(result.stats.distance_evaluations, points.size());
            if (!points.empty()) { EXPECT_GT(result.stats.distance_evaluations, 0u); }
        };
        for (int i = 0; i < 50; ++i)
            verify({distribution(engine), distribution(engine)});
        for (const auto& point : points)
            verify(point);
    }
}

TEST(KDTreeRadius, EmptyAndSingletonCounters)
{
    KDTree tree;
    auto empty = tree.radius_search({0, 0}, 1);
    EXPECT_TRUE(empty.points.empty());
    EXPECT_EQ(empty.stats.distance_evaluations, 0u);
    const std::vector<Point2d> points{{3, 4}};
    tree.build(points);
    const auto inside = tree.radius_search({0, 0}, 5);
    EXPECT_EQ(inside.points, (std::vector<std::size_t>{0}));
    EXPECT_EQ(inside.stats.distance_evaluations, 1u);
    const auto outside = tree.radius_search({0, 0}, 4);
    EXPECT_TRUE(outside.points.empty());
    EXPECT_EQ(outside.stats.distance_evaluations, 1u);
}

TEST(KDTreeRadius, RejectsInvalidRadiiEvenOnEmptyTrees)
{
    KDTree tree;
    for (double radius : {-1.0, std::numeric_limits<double>::infinity(),
                          -std::numeric_limits<double>::infinity(),
                          std::numeric_limits<double>::quiet_NaN()})
        EXPECT_THROW(tree.radius_search({0, 0}, radius), std::invalid_argument);
}

TEST(KDTreeRadius, IncludesBoundaryAcrossSplitPlane)
{
    const std::vector<Point2d> points{{0, 0}, {0, 100}, {2, 0}};
    KDTree tree;
    tree.build(points);
    auto result = tree.radius_search({1, 0}, 1);
    std::sort(result.points.begin(), result.points.end());
    EXPECT_EQ(result.points, (std::vector<std::size_t>{0, 2}));
    EXPECT_EQ(result.stats.distance_evaluations, 3u);
}

TEST(KDTreeRadius, ZeroRadiusIncludesEveryCoincidentPoint)
{
    const std::vector<Point2d> points{{-0.25, 0.5}, {1, 1}, {-0.25, 0.5}, {0, 0}};
    KDTree tree;
    tree.build(points);
    auto result = tree.radius_search({-0.25, 0.5}, 0);
    std::sort(result.points.begin(), result.points.end());
    EXPECT_EQ(result.points, (std::vector<std::size_t>{0, 2}));
    EXPECT_LE(result.stats.distance_evaluations, points.size());
}

TEST(KDTreeRadius, PrunesAndResetsEachQueryAndAfterRebuild)
{
    std::vector<Point2d> points;
    for (int i = 0; i < 127; ++i)
        points.push_back({static_cast<double>(i), 0});
    KDTree tree;
    tree.build(points);
    const auto first = tree.radius_search({0, 0}, 0);
    const auto second = tree.radius_search({0, 0}, 0);
    EXPECT_EQ(first.points, (std::vector<std::size_t>{0}));
    EXPECT_EQ(first.points, second.points);
    EXPECT_GT(first.stats.distance_evaluations, 0u);
    EXPECT_LT(first.stats.distance_evaluations, points.size());
    EXPECT_EQ(first.stats.distance_evaluations, second.stats.distance_evaluations);
    tree.build({});
    const auto empty = tree.radius_search({0, 0}, 1);
    EXPECT_TRUE(empty.points.empty());
    EXPECT_EQ(empty.stats.distance_evaluations, 0u);
}

TEST(KDTreeRadius, MatchesBruteForceAcrossSeededCloudsAndRadii)
{
    std::mt19937 engine(42);
    std::uniform_real_distribution<double> distribution(-100, 100);
    KDTree tree;
    for (std::size_t count = 0; count <= 100; ++count)
    {
        SCOPED_TRACE(count);
        std::vector<Point2d> points;
        for (std::size_t i = 0; i < count; ++i)
            points.push_back({distribution(engine), distribution(engine)});
        tree.build(points);
        for (int q = 0; q < 20; ++q)
        {
            const Point2d query{distribution(engine), distribution(engine)};
            for (double radius : {0.0, 1.0, 10.0, 75.0, 300.0})
            {
                SCOPED_TRACE(radius);
                auto result = tree.radius_search(query, radius);
                const auto brute = cloudindex::radius_search(points, query, radius);
                std::sort(result.points.begin(), result.points.end());
                EXPECT_EQ(result.points, brute.points);
                EXPECT_LE(result.stats.distance_evaluations, count);
                if (count > 0) { EXPECT_GT(result.stats.distance_evaluations, 0u); }
            }
        }
    }
}

TEST(KDTreeKNearest, EmptyAndZeroKHaveNoEvaluations)
{
    KDTree tree;
    const auto empty = tree.k_nearest_neighbors({0, 0}, 3);
    EXPECT_TRUE(empty.points.empty());
    EXPECT_EQ(empty.stats.distance_evaluations, 0u);
    const std::vector<Point2d> points{{1, 2}};
    tree.build(points);
    const auto zero = tree.k_nearest_neighbors({0, 0}, 0);
    EXPECT_TRUE(zero.points.empty());
    EXPECT_EQ(zero.stats.distance_evaluations, 0u);
    const auto one = tree.k_nearest_neighbors({0, 0}, 1);
    EXPECT_EQ(one.points, (std::vector<std::size_t>{0}));
    EXPECT_EQ(one.stats.distance_evaluations, 1u);
}

TEST(KDTreeKNearest, CapsKAndReturnsNearestFirstWithIndexTies)
{
    const std::vector<Point2d> points{{-2, 0}, {0, 0}, {2, 0}, {4, 0}};
    KDTree tree;
    tree.build(points);
    const auto limited = tree.k_nearest_neighbors({0, 0}, 3);
    EXPECT_EQ(limited.points, (std::vector<std::size_t>{1, 0, 2}));
    for (std::size_t k : {points.size(), points.size() + 5,
                         std::numeric_limits<std::size_t>::max()})
    {
        const auto all = tree.k_nearest_neighbors({0, 0}, k);
        EXPECT_EQ(all.points, (std::vector<std::size_t>{1, 0, 2, 3}));
        EXPECT_EQ(all.stats.distance_evaluations, points.size());
    }
}

TEST(KDTreeKNearest, EqualPlaneBoundaryCanReplaceLargerIndex)
{
    const std::vector<Point2d> points{{0, 0}, {0, 100}, {2, 0}};
    KDTree tree;
    tree.build(points);
    const auto result = tree.k_nearest_neighbors({1, 0}, 1);
    EXPECT_EQ(result.points, (std::vector<std::size_t>{0}));
    EXPECT_EQ(result.stats.distance_evaluations, 3u);
}

TEST(KDTreeKNearest, DuplicatePointsRetainSmallestIndices)
{
    const std::vector<Point2d> points(31, Point2d{0.25, -0.5});
    KDTree tree;
    tree.build(points);
    const auto result = tree.k_nearest_neighbors({0.25, -0.5}, 4);
    EXPECT_EQ(result.points, (std::vector<std::size_t>{0, 1, 2, 3}));
    EXPECT_EQ(result.stats.distance_evaluations, points.size());
}

TEST(KDTreeKNearest, PrunesAndResetsCountersAfterEachQueryAndRebuild)
{
    std::vector<Point2d> points;
    for (int i = 0; i < 127; ++i)
        points.push_back({static_cast<double>(i), 0});
    KDTree tree;
    tree.build(points);
    const auto first = tree.k_nearest_neighbors({-1, 0}, 3);
    const auto again = tree.k_nearest_neighbors({-1, 0}, 3);
    EXPECT_EQ(first.points, (std::vector<std::size_t>{0, 1, 2}));
    EXPECT_EQ(again.points, first.points);
    EXPECT_GT(first.stats.distance_evaluations, 0u);
    EXPECT_LT(first.stats.distance_evaluations, points.size());
    EXPECT_EQ(again.stats.distance_evaluations, first.stats.distance_evaluations);
    tree.build({});
    const auto empty = tree.k_nearest_neighbors({-1, 0}, 3);
    EXPECT_TRUE(empty.points.empty());
    EXPECT_EQ(empty.stats.distance_evaluations, 0u);
}

TEST(KDTreeKNearest, MatchesBruteForceAcrossCloudsQueriesAndK)
{
    std::mt19937 engine(42);
    // A small coordinate grid deliberately creates duplicates and distance ties.
    std::uniform_int_distribution<int> distribution(-10, 10);
    KDTree tree;
    for (std::size_t count = 0; count <= 64; ++count)
    {
        SCOPED_TRACE(count);
        std::vector<Point2d> points;
        for (std::size_t i = 0; i < count; ++i)
            points.push_back({distribution(engine) * 0.5, distribution(engine) * 0.5});
        tree.build(points);
        for (int q = 0; q < 20; ++q)
        {
            const Point2d query{distribution(engine) * 0.5, distribution(engine) * 0.5};
            for (std::size_t k : {std::size_t{0}, std::size_t{1}, std::size_t{3}, count, count + 5})
            {
                SCOPED_TRACE(k);
                const auto result = tree.k_nearest_neighbors(query, k);
                const auto brute = cloudindex::k_nearest_neighbors(points, query, k);
                EXPECT_EQ(result.points, brute.points);
                EXPECT_LE(result.stats.distance_evaluations, count);
                if (k == 0 || count == 0)
                    EXPECT_EQ(result.stats.distance_evaluations, 0u);
                else
                    EXPECT_GT(result.stats.distance_evaluations, 0u);
            }
        }
    }
}

TEST(KDTreeRange, IncludesEdgesCornersAndDegenerateBoxes)
{
    const std::vector<Point2d> points{{0,0}, {1,0}, {0,1}, {1,1}, {0.5,0.5}, {2,2}, {0.5,0.5}};
    KDTree tree;
    tree.build(points);
    for (const Box2d box : {Box2d{{0,0},{1,1}}, Box2d{{0.5,0.5},{0.5,0.5}},
                            Box2d{{0,0},{0,1}}, Box2d{{0,1},{1,1}},
                            Box2d{{-3,-3},{-1,-1}}})
    {
        auto result = tree.range_search(box);
        const auto brute = cloudindex::range_search(points, box);
        std::sort(result.points.begin(), result.points.end());
        EXPECT_EQ(result.points, brute.points);
        EXPECT_EQ(result.stats.distance_evaluations, 0u);
        EXPECT_LE(result.stats.point_checks, points.size());
        EXPECT_EQ(brute.stats.point_checks, points.size());
    }
    auto full = tree.range_search({{0,0},{1,1}});
    std::sort(full.points.begin(), full.points.end());
    EXPECT_EQ(full.points, (std::vector<std::size_t>{0,1,2,3,4,6}));
}

TEST(KDTreeRange, EmptyInputsAndPerQueryCounters)
{
    KDTree tree;
    const auto empty = tree.range_search({{0,0},{1,1}});
    EXPECT_TRUE(empty.points.empty());
    EXPECT_EQ(empty.stats.point_checks, 0u);
    std::vector<Point2d> points;
    for (int i = 0; i < 127; ++i) points.push_back({static_cast<double>(i),0});
    tree.build(points);
    const auto first = tree.range_search({{0,0},{0,0}});
    const auto second = tree.range_search({{0,0},{0,0}});
    EXPECT_EQ(first.points, (std::vector<std::size_t>{0}));
    EXPECT_EQ(first.points, second.points);
    EXPECT_GT(first.stats.point_checks, 0u);
    EXPECT_LT(first.stats.point_checks, points.size());
    EXPECT_EQ(first.stats.point_checks, second.stats.point_checks);
    EXPECT_EQ(first.stats.distance_evaluations, 0u);
    tree.build({});
    EXPECT_EQ(tree.range_search({{0,0},{0,0}}).stats.point_checks, 0u);
}

TEST(KDTreeRange, RejectsInvertedAndNonfiniteBounds)
{
    KDTree tree;
    const double inf = std::numeric_limits<double>::infinity();
    const double nan = std::numeric_limits<double>::quiet_NaN();
    for (const Box2d box : {Box2d{{1,0},{0,1}}, Box2d{{0,1},{1,0}},
                            Box2d{{-inf,0},{1,1}}, Box2d{{0,nan},{1,1}},
                            Box2d{{0,0},{inf,1}}, Box2d{{0,0},{1,nan}}})
    {
        EXPECT_THROW(tree.range_search(box), std::invalid_argument);
        const std::vector<Point2d> empty;
        EXPECT_THROW(cloudindex::range_search(empty,box), std::invalid_argument);
    }
}

TEST(KDTreeRange, MatchesBruteForceOnBothAxesAndRandomBoxes)
{
    std::mt19937 engine(42);
    std::uniform_real_distribution<double> d(-100,100);
    KDTree tree;
    for (std::size_t n = 0; n <= 100; ++n)
    {
        SCOPED_TRACE(n);
        std::vector<Point2d> points;
        for (std::size_t i = 0; i < n; ++i) points.push_back({d(engine),d(engine)});
        tree.build(points);
        for (int q = 0; q < 50; ++q)
        {
            const double x1=d(engine), x2=d(engine), y1=d(engine), y2=d(engine);
            const Box2d box{{std::min(x1,x2),std::min(y1,y2)},
                            {std::max(x1,x2),std::max(y1,y2)}};
            auto result = tree.range_search(box);
            const auto brute = cloudindex::range_search(points,box);
            std::sort(result.points.begin(), result.points.end());
            EXPECT_EQ(result.points, brute.points);
            EXPECT_LE(result.stats.point_checks, n);
            EXPECT_EQ(result.stats.distance_evaluations, 0u);
        }
    }
}
} // namespace
