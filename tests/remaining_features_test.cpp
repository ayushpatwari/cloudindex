#include <cloudindex/batch.hpp>
#include <cloudindex/brute_force.hpp>
#include <cloudindex/dataset.hpp>
#include <cloudindex/kdtree.hpp>
#include <cloudindex/kitti.hpp>
#include <cloudindex/octree.hpp>
#include <gtest/gtest.h>
#include <fstream>

TEST(OctreeDistance, MatchesBruteForceAfterInsertions)
{
    using namespace cloudindex;
    auto points = generate_uniform_points<3>(1500, -50, 50, 42);
    Octree tree(8);
    tree.build(points, {{-50,-50,-50}, {50,50,50}});
    for (int i = 0; i < 16; ++i)
    {
        EXPECT_EQ(tree.insert({0,0,0}), points.size());
        points.push_back({0,0,0});
    }
    EXPECT_THROW(tree.insert({51,0,0}), std::invalid_argument);
    for (const auto& query : generate_uniform_points<3>(25, -60, 60, 8))
    {
        EXPECT_EQ(tree.nearest_neighbor(query).points, nearest_neighbor(points, query).points);
        EXPECT_EQ(tree.k_nearest_neighbors(query, 17).points, k_nearest_neighbors(points, query, 17).points);
        EXPECT_EQ(tree.radius_search(query, 20).points, radius_search(points, query, 20).points);
    }
    EXPECT_EQ(tree.k_nearest_neighbors({0,0,0}, 3).points,
              (std::vector<std::size_t>{1500,1501,1502}));
    EXPECT_EQ(tree.radius_search({0,0,0}, 0).points.size(), 16u);
    EXPECT_LT(tree.nearest_neighbor({0,0,0}).stats.distance_evaluations, points.size());
    EXPECT_TRUE(tree.k_nearest_neighbors({0,0,0}, 0).points.empty());
    EXPECT_THROW(tree.radius_search({0,0,0}, -1), std::invalid_argument);
}

TEST(BatchQueries, MatchesSerialAndRethrowsWorkerErrors)
{
    using namespace cloudindex;
    const auto points = generate_uniform_points<3>(300, -50, 50, 42);
    KDTree3d tree;
    tree.build(points);
    EXPECT_EQ(tree.insert({0,0,0}), points.size());
    EXPECT_EQ(tree.nearest_neighbor({0,0,0}).points.front(), points.size());
    const auto query = [&tree](const Point3d& point) { return tree.nearest_neighbor(point); };
    const auto serial = query_batch<3>(points, query, 1);
    const auto parallel = query_batch<3>(points, query, 4);
    ASSERT_EQ(serial.size(), parallel.size());
    for (std::size_t i = 0; i < serial.size(); ++i)
        EXPECT_EQ(serial[i].points, parallel[i].points);
    EXPECT_THROW(query_batch<3>(points, [](const Point3d&) -> SearchResult {
        throw std::runtime_error("query failed");
    }, 4), std::runtime_error);
}

TEST(KittiLoader, ReadsLittleEndianAndRejectsPartialRecords)
{
    using namespace cloudindex;
    const std::filesystem::path path = "cloudindex-kitti-fixture.bin";
    struct Cleanup
    {
        std::filesystem::path path;
        ~Cleanup() { std::error_code error; std::filesystem::remove(path, error); }
    } cleanup{path};
    constexpr unsigned char bytes[]{0,0,128,63, 0,0,0,192, 0,0,64,64, 0,0,0,63};
    {
        std::ofstream out(path, std::ios::binary);
        out.write(reinterpret_cast<const char*>(bytes), sizeof(bytes));
    }
    const auto scan = load_kitti_scan(path);
    ASSERT_EQ(scan.size(), 1u);
    EXPECT_EQ(scan[0].position.x, 1);
    EXPECT_EQ(scan[0].position.y, -2);
    EXPECT_EQ(scan[0].position.z, 3);
    EXPECT_EQ(scan[0].intensity, 0.5f);
    {
        std::ofstream out(path, std::ios::binary | std::ios::app);
        out.put(0);
    }
    EXPECT_THROW(load_kitti_scan(path), std::runtime_error);
}

TEST(ClusteredData, SameSeedReproducesSamples)
{
    using namespace cloudindex;
    constexpr std::array<Point3d, 2> centers{{{10,20,30}, {-10,-20,-30}}};
    const auto a = generate_clustered_points<3>(500, centers, 0.5, 7);
    const auto b = generate_clustered_points<3>(500, centers, 0.5, 7);
    ASSERT_EQ(a.size(), 500u);
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        EXPECT_EQ(squared_distance(a[i], b[i]), 0);
        EXPECT_LT(std::min(squared_distance(a[i], centers[0]),
                           squared_distance(a[i], centers[1])), 16);
    }
}
