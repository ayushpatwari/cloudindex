#include "cloudindex/octree.hpp"
#include "cloudindex/brute_force.hpp"
#include "cloudindex/dataset.hpp"
#include "cloudindex/kdtree.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <random>
#include <type_traits>
#include <vector>

namespace
{
using namespace cloudindex;

void validate_node(const OctNode& node, const std::vector<Point3d>& points,
                   std::vector<bool>& seen, std::size_t depth, std::size_t max_depth)
{
    ASSERT_LE(depth,max_depth);
    if (node.is_leaf())
    {
        for (const auto& child : node.children) EXPECT_EQ(child,nullptr);
        for (auto index : node.indices)
        {
            ASSERT_LT(index,points.size());
            EXPECT_FALSE(seen[index]);
            seen[index] = true;
            EXPECT_TRUE(box_contains(node.bounds,points[index]));
        }
        return;
    }
    EXPECT_TRUE(node.indices.empty());
    for (const auto& child : node.children)
    {
        ASSERT_NE(child,nullptr);
        validate_node(*child,points,seen,depth+1,max_depth);
    }
}

void validate_tree(const Octree& tree, const std::vector<Point3d>& points, std::size_t depth)
{
    ASSERT_NE(tree.root(),nullptr);
    std::vector<bool> seen(points.size(),false);
    validate_node(*tree.root(),points,seen,0,depth);
    EXPECT_TRUE(std::all_of(seen.begin(),seen.end(),[](bool value){ return value; }));
}

TEST(OctreeConstruction, EmptySingletonAndAliases)
{
    static_assert(std::is_same_v<QuadTree,OrthantTree<2>>);
    static_assert(std::is_same_v<Octree,OrthantTree<3>>);
    static_assert(OctNode::child_count == 8);
    Octree tree;
    EXPECT_EQ(tree.root(),nullptr);
    EXPECT_TRUE(tree.range_search({{-1,-1,-1},{1,1,1}}).points.empty());
    tree.build({},{{-1,-1,-1},{1,1,1}});
    ASSERT_NE(tree.root(),nullptr);
    EXPECT_TRUE(tree.root()->is_leaf());
    const std::vector<Point3d> points{{0,0,0.5}};
    tree.build(points,{{-1,-1,-1},{1,1,1}});
    validate_tree(tree,points,20);
    const auto result = tree.range_search({{0,0,0.5},{0,0,0.5}});
    EXPECT_EQ(result.points,(std::vector<std::size_t>{0}));
    EXPECT_EQ(result.stats.point_checks,1u);
    EXPECT_EQ(result.stats.distance_evaluations,0u);
}

TEST(OctreeConstruction, EightChildrenUseXYZBitsAndRouteMidpointsHigh)
{
    std::vector<Point3d> points;
    for (std::size_t index = 0; index < 8; ++index)
        points.push_back({index & 1 ? 0.0 : -1.0,
                          index & 2 ? 0.0 : -1.0,
                          index & 4 ? 0.0 : -1.0});
    Octree tree(1,4);
    tree.build(points,{{-1,-1,-1},{1,1,1}});
    ASSERT_NE(tree.root(),nullptr);
    ASSERT_FALSE(tree.root()->is_leaf());
    for (std::size_t index = 0; index < 8; ++index)
    {
        const auto& child = tree.root()->children[index];
        ASSERT_NE(child,nullptr);
        EXPECT_EQ(child->indices,(std::vector<std::size_t>{index}));
        for (std::size_t axis = 0; axis < 3; ++axis)
        {
            EXPECT_EQ(child->bounds.min[axis],index & (std::size_t{1} << axis) ? 0 : -1);
            EXPECT_EQ(child->bounds.max[axis],index & (std::size_t{1} << axis) ? 1 : 0);
        }
    }
    validate_tree(tree,points,4);
}

TEST(OctreeConstruction, DuplicatePointsStopAtDepthLimit)
{
    const std::vector<Point3d> points(100,{0.5,0.5,0.5});
    Octree tree(1,3);
    tree.build(points,{{0,0,0},{1,1,1}});
    validate_tree(tree,points,3);
    auto result = tree.range_search({{0.5,0.5,0.5},{0.5,0.5,0.5}});
    std::sort(result.points.begin(),result.points.end());
    ASSERT_EQ(result.points.size(),points.size());
    for (std::size_t index = 0; index < points.size(); ++index) EXPECT_EQ(result.points[index],index);
}

TEST(OctreeConstruction, DegenerateAndUnrepresentableSplitsStayLeaves)
{
    const std::vector<Point3d> points(20,{0,0,0});
    Octree flat(1,0);
    flat.build(points,{{-1,-1,-1},{1,1,1}});
    EXPECT_TRUE(flat.root()->is_leaf());
    Octree tree(1,20);
    for (const Box3d box : {Box3d{{0,0,0},{1,1,0}}, Box3d{{0,0,0},{0,1,1}},
                            Box3d{{0,0,0},{0,0,0}},
                            Box3d{{0,0,0},{1,1,std::nextafter(0.0,1.0)}}})
    {
        tree.build(points,box);
        EXPECT_TRUE(tree.root()->is_leaf());
        EXPECT_EQ(tree.root()->indices.size(),points.size());
    }
    const double large = std::numeric_limits<double>::max();
    const std::vector<Point3d> extremes{{-large,-large,-large},{large,large,large},{0,0,0}};
    tree.build(extremes,{{-large,-large,-large},{large,large,large}});
    validate_tree(tree,extremes,20);
}

TEST(OctreeRange, InclusiveFacesEdgesCornersAndZPruning)
{
    const std::vector<Point3d> points{{0,0,0},{1,1,1},{0.5,0.5,0.5},{0.5,0.5,0.5},
                                       {0.5,0.5,0},{0.5,0.5,1}};
    Octree tree(1,6);
    tree.build(points,{{0,0,0},{1,1,1}});
    for (const Box3d box : {Box3d{{0,0,0},{1,1,1}},Box3d{{0,0,0.5},{1,1,0.5}},
                            Box3d{{0.5,0.5,0},{0.5,0.5,1}},Box3d{{1,1,1},{2,2,2}}})
    {
        auto result = tree.range_search(box);
        std::sort(result.points.begin(),result.points.end());
        EXPECT_EQ(result.points,range_search(points,box).points);
        EXPECT_LE(result.stats.point_checks,points.size());
        EXPECT_EQ(result.stats.distance_evaluations,0u);
    }
    const auto outside = tree.range_search({{0,0,2},{1,1,3}});
    EXPECT_TRUE(outside.points.empty());
    EXPECT_EQ(outside.stats.point_checks,0u);
    const auto first = tree.range_search({{0,0,0},{0,0,0}});
    EXPECT_EQ(first.stats.point_checks,tree.range_search({{0,0,0},{0,0,0}}).stats.point_checks);
    EXPECT_LT(first.stats.point_checks,points.size());
}

TEST(OctreeConstruction, InvalidBoundsAndPointsPreservePreviousTree)
{
    EXPECT_THROW(Octree(0),std::invalid_argument);
    Octree tree;
    const std::vector<Point3d> good{{0,0,0}};
    const Box3d bounds{{-1,-1,-1},{1,1,1}};
    tree.build(good,bounds);
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();
    for (const std::vector<Point3d>& bad : {std::vector<Point3d>{{0,0,2}},
                                           std::vector<Point3d>{{0,0,nan}},
                                           std::vector<Point3d>{{0,inf,0}}})
        EXPECT_THROW(tree.build(bad,bounds),std::invalid_argument);
    EXPECT_THROW(tree.build(good,{{-1,-1,1},{1,1,0}}),std::invalid_argument);
    EXPECT_THROW(tree.range_search({{-1,-1,-1},{1,1,inf}}),std::invalid_argument);
    EXPECT_EQ(tree.range_search(bounds).points,(std::vector<std::size_t>{0}));
}

TEST(OctreeConstruction, OwnsInputAndRebuildsEmpty)
{
    Octree tree(1);
    std::vector<Point3d> points{{-1,-1,-1},{1,1,1}};
    tree.build(points,{{-1,-1,-1},{1,1,1}});
    points.clear();
    EXPECT_EQ(tree.range_search({{-1,-1,-1},{1,1,1}}).points.size(),2u);
    tree.build({},{{0,0,0},{1,1,1}});
    EXPECT_TRUE(tree.range_search({{0,0,0},{1,1,1}}).points.empty());
    EXPECT_EQ(tree.range_search({{0,0,0},{1,1,1}}).stats.point_checks,0u);
}

TEST(OctreeRange, SeededBoxesAgreeWithBruteForceAndKDTree)
{
    std::mt19937 engine(1337);
    std::uniform_real_distribution<double> d(-100,100);
    for (std::size_t capacity : {1u,4u,16u})
    {
        Octree tree(capacity,8);
        KDTree3d kd;
        for (std::size_t count : {0u,1u,17u,100u,1000u})
        {
            SCOPED_TRACE(capacity);
            SCOPED_TRACE(count);
            const auto points = generate_uniform_points<3>(count,-100,100,42);
            tree.build(points,{{-100,-100,-100},{100,100,100}});
            kd.build(points);
            validate_tree(tree,points,8);
            for (int q = 0; q < 100; ++q)
            {
                Box3d box;
                for (std::size_t axis = 0; axis < 3; ++axis)
                {
                    const double a=d(engine), b=d(engine);
                    box.min[axis]=std::min(a,b);
                    box.max[axis]=std::max(a,b);
                }
                auto result = tree.range_search(box);
                auto indexed = kd.range_search(box);
                const auto brute = range_search(points,box);
                std::sort(result.points.begin(),result.points.end());
                std::sort(indexed.points.begin(),indexed.points.end());
                EXPECT_EQ(result.points,brute.points);
                EXPECT_EQ(result.points,indexed.points);
                EXPECT_LE(result.stats.point_checks,count);
                EXPECT_EQ(result.stats.distance_evaluations,0u);
            }
        }
    }
}
} // namespace
