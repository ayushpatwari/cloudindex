#include "cloudindex/quadtree.hpp"
#include "cloudindex/brute_force.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <random>
#include <vector>

namespace
{
using namespace cloudindex;

void validate_node(const QuadNode& node, const std::vector<Point2d>& points,
                   std::vector<bool>& seen, std::size_t depth, std::size_t max_depth)
{
    ASSERT_LE(depth, max_depth);
    if (node.is_leaf())
    {
        for (const auto& child : node.children) EXPECT_EQ(child, nullptr);
        for (const auto index : node.indices)
        {
            ASSERT_LT(index, points.size());
            EXPECT_FALSE(seen[index]);
            seen[index] = true;
            EXPECT_GE(points[index].x, node.bounds.min.x);
            EXPECT_LE(points[index].x, node.bounds.max.x);
            EXPECT_GE(points[index].y, node.bounds.min.y);
            EXPECT_LE(points[index].y, node.bounds.max.y);
        }
        return;
    }
    EXPECT_TRUE(node.indices.empty());
    for (const auto& child : node.children)
    {
        ASSERT_NE(child, nullptr);
        validate_node(*child, points, seen, depth + 1, max_depth);
    }
}

void validate_tree(const QuadTree& tree, const std::vector<Point2d>& points, std::size_t max_depth)
{
    ASSERT_NE(tree.root(), nullptr);
    std::vector<bool> seen(points.size(), false);
    validate_node(*tree.root(), points, seen, 0, max_depth);
    EXPECT_TRUE(std::all_of(seen.begin(), seen.end(), [](bool value) { return value; }));
}

TEST(QuadTreeConstruction, DefaultEmptyAndSingleton)
{
    QuadTree tree;
    EXPECT_EQ(tree.root(), nullptr);
    EXPECT_TRUE(tree.range_search({{0,0},{1,1}}).points.empty());
    tree.build({}, {{0,0},{1,1}});
    ASSERT_NE(tree.root(), nullptr);
    EXPECT_TRUE(tree.root()->is_leaf());
    EXPECT_TRUE(tree.root()->indices.empty());
    const std::vector<Point2d> points{{0.25,0.5}};
    tree.build(points, {{0,0},{1,1}});
    validate_tree(tree, points, 20);
    const auto result = tree.range_search({{0,0},{1,1}});
    EXPECT_EQ(result.points, (std::vector<std::size_t>{0}));
    EXPECT_EQ(result.stats.point_checks, 1u);
    EXPECT_EQ(result.stats.distance_evaluations, 0u);
}

TEST(QuadTreeConstruction, SplitsFourRegionsAndRoutesMidpointsHigh)
{
    QuadTree tree(1, 5);
    const std::vector<Point2d> points{{0,0}, {2,0}, {0,2}, {2,2}};
    tree.build(points, {{0,0},{4,4}});
    ASSERT_NE(tree.root(), nullptr);
    ASSERT_FALSE(tree.root()->is_leaf());
    for (std::size_t i = 0; i < 4; ++i)
    {
        ASSERT_NE(tree.root()->children[i], nullptr);
        EXPECT_EQ(tree.root()->children[i]->indices, (std::vector<std::size_t>{i}));
    }
    validate_tree(tree, points, 5);
}

TEST(QuadTreeConstruction, DuplicatePointsStopAtMaximumDepth)
{
    QuadTree tree(1, 3);
    const std::vector<Point2d> points(100, {0.5,0.5});
    tree.build(points, {{0,0},{1,1}});
    validate_tree(tree, points, 3);
    auto result = tree.range_search({{0.5,0.5},{0.5,0.5}});
    std::sort(result.points.begin(), result.points.end());
    ASSERT_EQ(result.points.size(), points.size());
    for (std::size_t i = 0; i < points.size(); ++i) EXPECT_EQ(result.points[i], i);
}

TEST(QuadTreeConstruction, ZeroDepthAndUnsplittableBoundsAllowOverflow)
{
    const std::vector<Point2d> points(20, {0,0});
    QuadTree flat(1, 0);
    flat.build(points, {{-1,-1},{1,1}});
    EXPECT_TRUE(flat.root()->is_leaf());
    EXPECT_EQ(flat.root()->indices.size(), points.size());
    QuadTree tree(1, 20);
    for (const Box2d box : {Box2d{{0,0},{0,0}}, Box2d{{0,0},{0,1}},
                            Box2d{{0,0},{1,0}},
                            Box2d{{0,0},{std::nextafter(0.0,1.0),std::nextafter(0.0,1.0)}}})
    {
        tree.build(points, box);
        ASSERT_TRUE(tree.root()->is_leaf());
        EXPECT_EQ(tree.root()->indices.size(), points.size());
    }
}

TEST(QuadTreeConstruction, InvalidInputPreservesExistingTree)
{
    EXPECT_THROW(QuadTree(0), std::invalid_argument);
    QuadTree tree;
    const std::vector<Point2d> good{{0,0}};
    tree.build(good, {{-1,-1},{1,1}});
    const double inf = std::numeric_limits<double>::infinity();
    const double nan = std::numeric_limits<double>::quiet_NaN();
    for (const std::vector<Point2d>& bad : {std::vector<Point2d>{{2,0}},
                                          std::vector<Point2d>{{inf,0}},
                                          std::vector<Point2d>{{0,nan}}})
        EXPECT_THROW(tree.build(bad, {{-1,-1},{1,1}}), std::invalid_argument);
    EXPECT_THROW(tree.build(good, {{1,0},{0,1}}), std::invalid_argument);
    EXPECT_THROW(tree.build(good, {{-inf,0},{1,1}}), std::invalid_argument);
    EXPECT_THROW(tree.range_search({{0,0},{1,nan}}), std::invalid_argument);
    EXPECT_EQ(tree.range_search({{-1,-1},{1,1}}).points, (std::vector<std::size_t>{0}));
}

TEST(QuadTreeConstruction, OwnsInputAndRebuildClearsOldContents)
{
    QuadTree tree(1);
    std::vector<Point2d> points{{0,0}, {1,1}};
    const auto original = points;
    tree.build(points, {{0,0},{1,1}});
    EXPECT_EQ(points[0].x, original[0].x);
    EXPECT_EQ(points[1].y, original[1].y);
    points.clear();
    EXPECT_EQ(tree.range_search({{0,0},{1,1}}).points.size(), 2u);
    tree.build({}, {{-1,-1},{1,1}});
    EXPECT_TRUE(tree.range_search({{-1,-1},{1,1}}).points.empty());
}

TEST(QuadTreeRange, IncludesEdgesAndRejectsNonoverlappingRegionsWithoutChecks)
{
    QuadTree tree(1);
    const std::vector<Point2d> points{{0,0}, {1,0}, {0,1}, {1,1}, {0.5,0.5}, {0.5,0.5}};
    tree.build(points, {{0,0},{1,1}});
    for (const Box2d box : {Box2d{{0,0},{1,1}}, Box2d{{0.5,0.5},{0.5,0.5}},
                            Box2d{{0,0},{0,1}}, Box2d{{1,0},{2,1}}})
    {
        auto result = tree.range_search(box);
        const auto brute = cloudindex::range_search(points, box);
        std::sort(result.points.begin(), result.points.end());
        EXPECT_EQ(result.points, brute.points);
        EXPECT_LE(result.stats.point_checks, points.size());
        EXPECT_EQ(result.stats.distance_evaluations, 0u);
    }
    const auto outside = tree.range_search({{2,2},{3,3}});
    EXPECT_TRUE(outside.points.empty());
    EXPECT_EQ(outside.stats.point_checks, 0u);
    const auto first = tree.range_search({{0,0},{0,0}});
    const auto second = tree.range_search({{0,0},{0,0}});
    EXPECT_EQ(first.stats.point_checks, second.stats.point_checks);
    EXPECT_LT(first.stats.point_checks, points.size());
}

TEST(QuadTreeConstruction, MidpointDoesNotOverflowForExtremeFiniteBounds)
{
    const double large = std::numeric_limits<double>::max();
    const std::vector<Point2d> points{{-large,-large}, {large,large}, {0,0}};
    QuadTree tree(1, 4);
    tree.build(points, {{-large,-large},{large,large}});
    validate_tree(tree, points, 4);
    EXPECT_EQ(tree.range_search({{-large,-large},{large,large}}).points.size(), points.size());
}

TEST(QuadTreeRange, MatchesBruteForceForSeededCloudsAndBoxes)
{
    std::mt19937 engine(42);
    std::uniform_real_distribution<double> d(-100,100);
    for (std::size_t capacity : {1u, 4u, 16u})
    {
        QuadTree tree(capacity, 8);
        for (std::size_t n : {0u, 1u, 17u, 100u, 1000u})
        {
            SCOPED_TRACE(capacity);
            SCOPED_TRACE(n);
            std::vector<Point2d> points;
            for (std::size_t i = 0; i < n; ++i) points.push_back({d(engine),d(engine)});
            tree.build(points, {{-100,-100},{100,100}});
            validate_tree(tree, points, 8);
            for (int q = 0; q < 100; ++q)
            {
                const double x1=d(engine), x2=d(engine), y1=d(engine), y2=d(engine);
                const Box2d box{{std::min(x1,x2),std::min(y1,y2)},
                                {std::max(x1,x2),std::max(y1,y2)}};
                auto result = tree.range_search(box);
                const auto brute = cloudindex::range_search(points, box);
                std::sort(result.points.begin(), result.points.end());
                EXPECT_EQ(result.points, brute.points);
                EXPECT_LE(result.stats.point_checks, n);
                EXPECT_EQ(result.stats.distance_evaluations, 0u);
            }
        }
    }
}
} // namespace
