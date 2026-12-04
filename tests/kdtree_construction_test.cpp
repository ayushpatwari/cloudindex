#include "cloudindex/kdtree.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <random>
#include <vector>

namespace
{
using cloudindex::KDNode;
using cloudindex::KDTree;
using cloudindex::Point2d;

struct Constraint
{
    std::size_t axis;
    double coordinate;
    bool upper_bound;
};

double coordinate(const Point2d& point, std::size_t axis)
{
    return axis == 0 ? point.x : point.y;
}

// Check externally visible invariants, including every ancestor's split plane.
std::size_t validate_node(const KDNode* node, const std::vector<Point2d>& points,
                          std::size_t depth, std::vector<bool>& seen,
                          std::vector<Constraint> constraints)
{
    if (!node)
        return 0;
    if (depth > points.size())
    {
        ADD_FAILURE() << "Tree depth exceeds the number of input points";
        return 0;
    }
    if (node->index >= points.size())
    {
        ADD_FAILURE() << "Node index is outside the input";
        return 0;
    }
    EXPECT_FALSE(seen[node->index]) << "Repeated input index " << node->index;
    seen[node->index] = true;
    EXPECT_EQ(node->axis, depth % 2);
    for (const auto& bound : constraints)
    {
        const double value = coordinate(points[node->index], bound.axis);
        if (bound.upper_bound)
            EXPECT_LE(value, bound.coordinate);
        else
            EXPECT_GE(value, bound.coordinate);
    }

    auto left_constraints = constraints;
    left_constraints.push_back({depth % 2, coordinate(points[node->index], depth % 2), true});
    constraints.push_back({depth % 2, coordinate(points[node->index], depth % 2), false});
    const auto left = validate_node(node->left.get(), points, depth + 1, seen, left_constraints);
    const auto right = validate_node(node->right.get(), points, depth + 1, seen, constraints);
    EXPECT_TRUE(left == right || left == right + 1)
        << "Median construction should balance child counts";
    return 1 + left + right;
}

void validate_tree(const KDTree& tree, const std::vector<Point2d>& points)
{
    std::vector<bool> seen(points.size(), false);
    EXPECT_EQ(validate_node(tree.root(), points, 0, seen, {}), points.size());
    EXPECT_TRUE(std::all_of(seen.begin(), seen.end(), [](bool present) { return present; }));
}

TEST(KDTreeConstruction, DefaultAndEmptyTreeHaveNoRoot)
{
    KDTree tree;
    EXPECT_EQ(tree.root(), nullptr);
    tree.build({});
    EXPECT_EQ(tree.root(), nullptr);
}

TEST(KDTreeConstruction, SingletonIsAnXSplitLeaf)
{
    const std::vector<Point2d> points{{1.25, -2.5}};
    KDTree tree;
    tree.build(points);
    ASSERT_NE(tree.root(), nullptr);
    EXPECT_EQ(tree.root()->index, 0u);
    EXPECT_EQ(tree.root()->axis, 0u);
    EXPECT_EQ(tree.root()->left, nullptr);
    EXPECT_EQ(tree.root()->right, nullptr);
    validate_tree(tree, points);
}

TEST(KDTreeConstruction, TwoPointsUseUpperMedianWithoutRepeatingIt)
{
    const std::vector<Point2d> points{{8, 1}, {2, 3}};
    KDTree tree;
    tree.build(points);
    ASSERT_NE(tree.root(), nullptr);
    EXPECT_EQ(tree.root()->index, 0u);
    ASSERT_NE(tree.root()->left, nullptr);
    EXPECT_EQ(tree.root()->left->index, 1u);
    EXPECT_EQ(tree.root()->right, nullptr);
    validate_tree(tree, points);
}

TEST(KDTreeConstruction, AlternatesAxesAndRespectsAllAncestorPartitions)
{
    const std::vector<Point2d> points{
        {5, 5}, {1, 9}, {9, 1}, {3, 2}, {7, 8}, {2, 6}, {8, 4}};
    KDTree tree;
    tree.build(points);
    ASSERT_NE(tree.root(), nullptr);
    EXPECT_EQ(tree.root()->index, 0u);
    validate_tree(tree, points);
}

TEST(KDTreeConstruction, PreservesNegativeAndFractionalCoordinateOrdering)
{
    const std::vector<Point2d> points{
        {-0.1, -3.5}, {-0.9, 2.25}, {0.2, -1.75}, {-0.4, 0.125}, {0.8, 5.5}};
    KDTree tree;
    tree.build(points);
    ASSERT_NE(tree.root(), nullptr);
    EXPECT_EQ(tree.root()->index, 0u);
    validate_tree(tree, points);
}

TEST(KDTreeConstruction, IdenticalPointsRemainDistinctAndUseIndexTieBreak)
{
    const std::vector<Point2d> points(31, Point2d{2.5, -3.5});
    KDTree tree;
    tree.build(points);
    ASSERT_NE(tree.root(), nullptr);
    EXPECT_EQ(tree.root()->index, 15u);
    ASSERT_NE(tree.root()->left, nullptr);
    ASSERT_NE(tree.root()->right, nullptr);
    EXPECT_EQ(tree.root()->left->index, 7u);
    EXPECT_EQ(tree.root()->right->index, 23u);
    validate_tree(tree, points);
}

TEST(KDTreeConstruction, HandlesCollinearAndSortedInputs)
{
    KDTree tree;
    for (const bool vertical : {false, true})
    {
        for (const bool reverse : {false, true})
        {
            std::vector<Point2d> points;
            for (int i = -20; i <= 20; ++i)
                points.push_back(vertical ? Point2d{0, i * 0.25} : Point2d{i * 0.25, 0});
            if (reverse)
                std::reverse(points.begin(), points.end());
            tree.build(points);
            validate_tree(tree, points);
        }
    }
}

TEST(KDTreeConstruction, DeterministicRandomCloudsCoverOddAndEvenSizes)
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
        validate_tree(tree, points);
    }
}

TEST(KDTreeConstruction, RebuildReplacesOldNodesAndEmptyBuildClearsTree)
{
    KDTree tree;
    const std::vector<Point2d> first{{3, 1}, {1, 2}, {2, 3}, {4, 4}};
    tree.build(first);
    validate_tree(tree, first);
    const std::vector<Point2d> second{{-1, -2}};
    tree.build(second);
    validate_tree(tree, second);
    tree.build({});
    EXPECT_EQ(tree.root(), nullptr);
    tree.build(first);
    validate_tree(tree, first);
}

TEST(KDTreeConstruction, DoesNotReorderCallerInput)
{
    std::vector<Point2d> points{{9, 1}, {1, 8}, {5, 3}, {2, 7}};
    const auto original = points;
    KDTree tree;
    tree.build(points);
    ASSERT_EQ(points.size(), original.size());
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        EXPECT_EQ(points[i].x, original[i].x);
        EXPECT_EQ(points[i].y, original[i].y);
    }
    validate_tree(tree, original);
}
} // namespace
