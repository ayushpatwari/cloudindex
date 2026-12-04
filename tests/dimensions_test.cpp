#include "cloudindex/point2d.hpp"
#include "cloudindex/point3d.hpp"
#include "cloudindex/box3d.hpp"
#include "cloudindex/brute_force.hpp"
#include "cloudindex/dataset.hpp"
#include "cloudindex/kdtree.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <limits>
#include <type_traits>
#include <vector>

namespace
{
using namespace cloudindex;

TEST(DimensionTemplates, NamedFieldsAggregateInitializationAndIndexedCoordinates)
{
    static_assert(std::is_same_v<Point2d, Point<2>>);
    static_assert(std::is_same_v<Point3d, Point<3>>);
    static_assert(std::is_same_v<KDTree, KDTreeT<2>>);
    Point2d two{1,2};
    EXPECT_EQ(two[0], two.x);
    two[1] = -3;
    EXPECT_EQ(two.y, -3);
    Point3d three{1,2,3};
    const Point3d copy = three;
    for (std::size_t axis = 0; axis < 3; ++axis)
        EXPECT_EQ(copy[axis], static_cast<double>(axis + 1));
    three[2] = -4;
    EXPECT_EQ(three.z, -4);
    EXPECT_EQ(copy.z, 3);
    const Point3d zero;
    EXPECT_EQ(zero.x, 0);
    EXPECT_EQ(zero.y, 0);
    EXPECT_EQ(zero.z, 0);
}

TEST(DimensionTemplates, DistancesAndCountersIncludeEveryAxis)
{
    const Point3d zero;
    const Point3d point{1,2,2};
    EXPECT_DOUBLE_EQ(squared_distance(zero,point), 9);
    EXPECT_DOUBLE_EQ(distance(zero,point), 3);
    EXPECT_DOUBLE_EQ(squared_distance(point,zero), 9);
    EXPECT_DOUBLE_EQ(squared_distance(point,point), 0);
    EXPECT_DOUBLE_EQ(squared_distance(Point3d{0,0,-2},Point3d{0,0,2}), 16);
    EXPECT_DOUBLE_EQ(distance(Point2d{0,0},Point2d{3,4}), 5);
    SearchStats stats;
    EXPECT_EQ(stats.evaluate_distance(zero,point), 9);
    EXPECT_EQ(stats.distance_evaluations, 1u);
    EXPECT_EQ(stats.point_checks, 0u);
}

TEST(DimensionTemplates, SeededGenerationWorksInBothDimensions)
{
    const auto a = generate_uniform_points<3>(20,-5,5,42);
    const auto b = generate_uniform_points<3>(20,-5,5,42);
    ASSERT_EQ(a.size(), 20u);
    bool different_z = false;
    for (std::size_t i = 0; i < a.size(); ++i)
        for (std::size_t axis = 0; axis < 3; ++axis)
        {
            EXPECT_EQ(a[i][axis], b[i][axis]);
            EXPECT_GE(a[i][axis], -5);
            EXPECT_LE(a[i][axis], 5);
            if (a[i].z != a[0].z) different_z = true;
        }
    EXPECT_TRUE(different_z);
    const auto legacy = generate_uniform_points(20,-5,5,42);
    const auto generic = generate_uniform_points<2>(20,-5,5,42);
    for (std::size_t i = 0; i < legacy.size(); ++i)
    {
        EXPECT_EQ(legacy[i].x, generic[i].x);
        EXPECT_EQ(legacy[i].y, generic[i].y);
    }
}

TEST(KDTree3D, AllQueriesDistinguishPointsByZ)
{
    const std::vector<Point3d> points{{0,0,10}, {0,0,1}, {0,0,-1}, {2,0,0}, {0,3,0}};
    const Point3d query{};
    KDTree3d tree;
    tree.build(points);
    EXPECT_EQ(tree.nearest_neighbor(query).points, (std::vector<std::size_t>{1}));
    EXPECT_EQ(nearest_neighbor(points, query).points, (std::vector<std::size_t>{1}));
    auto radius = tree.radius_search(query,1);
    std::sort(radius.points.begin(), radius.points.end());
    EXPECT_EQ(radius.points, (std::vector<std::size_t>{1,2}));
    EXPECT_EQ(radius_search(points,query,1).points, radius.points);
    EXPECT_EQ(tree.k_nearest_neighbors(query,3).points, (std::vector<std::size_t>{1,2,3}));
    EXPECT_EQ(k_nearest_neighbors(points,query,3).points, tree.k_nearest_neighbors(query,3).points);
    const Box3d box{{-100,-100,0},{100,100,0}};
    auto range = tree.range_search(box);
    std::sort(range.points.begin(), range.points.end());
    EXPECT_EQ(range.points, (std::vector<std::size_t>{3,4}));
    EXPECT_EQ(range_search(points,box).points, range.points);
    EXPECT_EQ(range.stats.distance_evaluations, 0u);
    EXPECT_LE(range.stats.point_checks, points.size());
}

TEST(KDTree3D, ConstructionCyclesXYZAndPartitionsEverySubtree)
{
    const auto points = generate_uniform_points<3>(127,-100,100,42);
    KDTree3d tree;
    tree.build(points);
    bool saw_z = false;
    std::vector<bool> seen(points.size(), false);
    const auto validate = [&](const auto& self, const KDNode* node, std::size_t depth)
        -> std::vector<std::size_t>
    {
        if (!node) return {};
        EXPECT_EQ(node->axis, depth % 3);
        if (node->axis == 2) saw_z = true;
        EXPECT_LT(node->index, points.size());
        if (node->index >= points.size()) return {};
        EXPECT_FALSE(seen[node->index]);
        seen[node->index] = true;
        auto left = self(self,node->left.get(),depth+1);
        auto right = self(self,node->right.get(),depth+1);
        for (auto index : left) EXPECT_LE(points[index][node->axis],points[node->index][node->axis]);
        for (auto index : right) EXPECT_GE(points[index][node->axis],points[node->index][node->axis]);
        EXPECT_TRUE(left.size() == right.size() || left.size() == right.size()+1);
        left.push_back(node->index);
        left.insert(left.end(),right.begin(),right.end());
        return left;
    };
    EXPECT_EQ(validate(validate,tree.root(),0).size(), points.size());
    EXPECT_TRUE(saw_z);
    EXPECT_TRUE(std::all_of(seen.begin(),seen.end(),[](bool value){ return value; }));
}

TEST(KDTree3D, EmptySingletonDuplicatesAndCounterReset)
{
    KDTree3d tree;
    EXPECT_TRUE(tree.nearest_neighbor({}).points.empty());
    EXPECT_EQ(tree.nearest_neighbor({}).stats.distance_evaluations, 0u);
    EXPECT_TRUE(tree.k_nearest_neighbors({},3).points.empty());
    const std::vector<Point3d> singleton{{0,0,7}};
    tree.build(singleton);
    EXPECT_EQ(tree.nearest_neighbor({}).stats.distance_evaluations,1u);
    const std::vector<Point3d> duplicates(31,{1,2,3});
    tree.build(duplicates);
    EXPECT_EQ(tree.nearest_neighbor({1,2,3}).points,(std::vector<std::size_t>{0}));
    EXPECT_EQ(tree.k_nearest_neighbors({1,2,3},3).points,(std::vector<std::size_t>{0,1,2}));
    EXPECT_EQ(tree.radius_search({1,2,3},0).points.size(),duplicates.size());
    EXPECT_EQ(tree.k_nearest_neighbors({},0).stats.distance_evaluations,0u);
    const auto first = tree.nearest_neighbor({});
    EXPECT_EQ(first.stats.distance_evaluations,tree.nearest_neighbor({}).stats.distance_evaluations);
    tree.build({});
    EXPECT_TRUE(tree.range_search({{-1,-1,-1},{1,1,1}}).points.empty());
}

TEST(KDTree3D, ValidatesZBoundsAndInvalidRadii)
{
    KDTree3d tree;
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();
    const std::vector<Point3d> points;
    for (const Box3d box : {Box3d{{0,0,2},{1,1,1}}, Box3d{{0,0,nan},{1,1,1}},
                            Box3d{{0,0,0},{1,1,inf}}})
    {
        EXPECT_THROW(tree.range_search(box),std::invalid_argument);
        EXPECT_THROW(range_search(points,box),std::invalid_argument);
    }
    EXPECT_THROW(tree.radius_search({},-1),std::invalid_argument);
    EXPECT_THROW(radius_search(points,{},nan),std::invalid_argument);
}

TEST(KDTree3D, SeededQueriesMatchBruteForceForEverySearch)
{
    const auto queries = generate_uniform_points<3>(20,-100,100,1337);
    KDTree3d tree;
    for (std::size_t count : {0u,1u,2u,7u,32u,127u})
    {
        SCOPED_TRACE(count);
        const auto points = generate_uniform_points<3>(count,-100,100,42);
        tree.build(points);
        for (const auto& query : queries)
        {
            const auto nearest = tree.nearest_neighbor(query);
            EXPECT_EQ(nearest.points,nearest_neighbor(points,query).points);
            EXPECT_LE(nearest.stats.distance_evaluations,count);
            for (std::size_t k : {std::size_t{0},std::size_t{1},std::size_t{10},count+5})
            {
                const auto result = tree.k_nearest_neighbors(query,k);
                EXPECT_EQ(result.points,k_nearest_neighbors(points,query,k).points);
                EXPECT_LE(result.stats.distance_evaluations,count);
            }
            for (double radius : {0.,25.,100.,500.})
            {
                auto result = tree.radius_search(query,radius);
                std::sort(result.points.begin(),result.points.end());
                EXPECT_EQ(result.points,radius_search(points,query,radius).points);
                EXPECT_LE(result.stats.distance_evaluations,count);
            }
            const Box3d box{{query.x-25,query.y-50,query.z-10},
                            {query.x+25,query.y+50,query.z+10}};
            auto range = tree.range_search(box);
            std::sort(range.points.begin(),range.points.end());
            EXPECT_EQ(range.points,range_search(points,box).points);
            EXPECT_LE(range.stats.point_checks,count);
        }
    }
}

TEST(DimensionTemplates, AdditionalDimensionsUseTheSameImplementation)
{
    const std::vector<Point<4>> points{{{0,0,0,10}}, {{0,0,0,1}}, {{2,0,0,0}}};
    const Point<4> query{};
    KDTreeT<4> tree;
    tree.build(points);
    EXPECT_EQ(tree.nearest_neighbor(query).points,(std::vector<std::size_t>{1}));
    EXPECT_EQ(nearest_neighbor<4>(points,query).points,tree.nearest_neighbor(query).points);
    EXPECT_EQ(tree.k_nearest_neighbors(query,3).points,(std::vector<std::size_t>{1,2,0}));
    const Box<4> box{{{-1,-1,-1,-1}},{{1,1,1,1}}};
    EXPECT_EQ(tree.range_search(box).points,(std::vector<std::size_t>{1}));
}
} // namespace
