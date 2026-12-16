#include <cloudindex/batch.hpp>
#include <cloudindex/brute_force.hpp>
#include <cloudindex/dataset.hpp>
#include <cloudindex/kdtree.hpp>
#include <cloudindex/octree.hpp>

#include <chrono>
#include <iostream>
#include <stdexcept>
#include <string_view>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#else
#include <sys/resource.h>
#endif

namespace
{
using Clock = std::chrono::steady_clock;
using namespace cloudindex;

double elapsed_us(Clock::time_point start)
{
    return std::chrono::duration<double, std::micro>(Clock::now() - start).count();
}

void print_peak_memory()
{
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS counters{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters)))
        std::cout << "Peak process RSS MiB: " << static_cast<double>(counters.PeakWorkingSetSize) / (1024.0 * 1024.0) << '\n';
#else
    rusage usage{};
    if (getrusage(RUSAGE_SELF, &usage) == 0)
    {
#ifdef __APPLE__
        constexpr double units_per_mib = 1024.0 * 1024.0;
#else
        constexpr double units_per_mib = 1024.0;
#endif
        std::cout << "Peak process RSS MiB: " << static_cast<double>(usage.ru_maxrss) / units_per_mib << '\n';
    }
#endif
}

template<typename Query>
void profile(std::string_view name, const std::vector<Point3d>& queries, const Query& query)
{
    std::vector<double> samples;
    std::size_t matches = 0, checks = 0;
    for (const auto& point : queries)
    {
        const auto start = Clock::now();
        const auto result = query(point);
        samples.push_back(elapsed_us(start));
        matches += result.points.size();
        checks += result.stats.distance_evaluations + result.stats.point_checks;
    }
    std::sort(samples.begin(), samples.end());
    const auto percentile = [&](std::size_t percent) {
        return samples[(percent * samples.size() + 99) / 100 - 1];
    };
    std::cout << name << " p50/p95/p99 us: " << percentile(50) << " / "
              << percentile(95) << " / " << percentile(99)
              << " | matches " << matches << " | checks " << checks << '\n';
}

Box3d around(const Point3d& q)
{
    return {{q.x-3,q.y-3,q.z-3}, {q.x+3,q.y+3,q.z+3}};
}

// A flat copy of range-query nodes isolates the cost of node layout.
struct FlatNode
{
    Box3d box;
    std::size_t end;
    std::size_t first;
    std::size_t count;
};

void flatten(const OctNode& node, std::vector<FlatNode>& nodes, std::vector<std::size_t>& indices)
{
    const auto index = nodes.size();
    nodes.push_back({node.bounds, 0, indices.size(), node.indices.size()});
    indices.insert(indices.end(), node.indices.begin(), node.indices.end());
    for (const auto& child : node.children)
        if (child) flatten(*child, nodes, indices);
    nodes[index].end = nodes.size();
}

SearchResult flat_range(const std::vector<FlatNode>& nodes, const std::vector<std::size_t>& indices,
                        const std::vector<Point3d>& points, const Box3d& query)
{
    SearchResult result;
    for (std::size_t i = 0; i < nodes.size();)
    {
        const auto& node = nodes[i];
        bool overlaps = true;
        for (std::size_t axis = 0; axis < 3; ++axis)
            overlaps = overlaps && node.box.max[axis] >= query.min[axis]
                                && node.box.min[axis] <= query.max[axis];
        if (!overlaps)
        {
            i = node.end;
            continue;
        }
        for (std::size_t j = node.first; j < node.first + node.count; ++j)
        {
            ++result.stats.point_checks;
            if (box_contains(query, points[indices[j]])) result.points.push_back(indices[j]);
        }
        ++i;
    }
    return result;
}
}

int main(int argc, char** argv)
try
{
    using namespace cloudindex;
    const auto count = argc > 1 ? std::stoull(argv[1]) : 1000000ULL;
    const std::string_view distribution = argc > 2 ? argv[2] : "uniform";
    if (count == 0 || count > 10000000 || (distribution != "uniform" && distribution != "clustered"))
        throw std::invalid_argument("Usage: cloudindex_profile_3d [1..10000000] [uniform|clustered]");
    constexpr std::array<Point3d, 3> centers{{{-40,-30,20}, {40,40,40}, {30,-40,-45}}};
    const auto size = static_cast<std::size_t>(count);
    const auto points = distribution == "uniform"
        ? generate_uniform_points<3>(size, -100, 100, 42)
        : generate_clustered_points<3>(size, centers, 8.0, 42);
    auto queries = generate_uniform_points<3>(512, -100, 100, 77);
    if (distribution == "clustered")
        queries = generate_clustered_points<3>(512, centers, 15.0, 77);
    std::cout << count << ' ' << distribution << " points, " << queries.size() << " queries\n";

    Box3d root{{-100,-100,-100}, {100,100,100}};
    for (const auto& point : points)
        for (std::size_t axis = 0; axis < 3; ++axis)
        {
            root.min[axis] = std::min(root.min[axis], point[axis]);
            root.max[axis] = std::max(root.max[axis], point[axis]);
        }

    Octree octree;
    KDTree3d kd;
    auto start = Clock::now();
    octree.build(points, root);
    std::cout << "Octree build ms: " << elapsed_us(start) / 1000 << '\n';
    start = Clock::now();
    kd.build(points);
    std::cout << "KD-tree build ms: " << elapsed_us(start) / 1000 << '\n';

    std::vector<FlatNode> flat;
    std::vector<std::size_t> indices;
    flatten(*octree.root(), flat, indices);
    const auto oct_query = [&](const Point3d& q) { return octree.nearest_neighbor(q); };
    const auto oct_range = [&](const Point3d& q) { return octree.range_search(around(q)); };
    const auto flat_query = [&](const Point3d& q) { return flat_range(flat, indices, points, around(q)); };
    for (std::size_t i = 0; i < 32; ++i)
    {
        const auto& q = queries[i];
        const auto expected = nearest_neighbor(points, q).points;
        if (oct_query(q).points != expected || kd.nearest_neighbor(q).points != expected)
            throw std::runtime_error("Nearest results differ from brute force");
        const auto expected_box = range_search(points, around(q)).points;
        auto indexed = oct_range(q).points;
        auto contiguous = flat_query(q).points;
        std::sort(indexed.begin(), indexed.end());
        std::sort(contiguous.begin(), contiguous.end());
        if (indexed != expected_box || contiguous != expected_box)
            throw std::runtime_error("Box results differ from brute force");
    }
    std::cout << "32 queries per workload verified against brute force.\n";
    profile("Brute-force nearest", queries, [&](const auto& q) { return nearest_neighbor(points, q); });
    profile("KD-tree nearest", queries, [&](const auto& q) { return kd.nearest_neighbor(q); });
    profile("Octree nearest", queries, oct_query);
    profile("Octree box (pointer nodes)", queries, oct_range);
    profile("Octree box (contiguous nodes)", queries, flat_query);
    profile("Octree radius", queries, [&](const auto& q) { return octree.radius_search(q, 5.0); });
    profile("Octree k-nearest", queries, [&](const auto& q) { return octree.k_nearest_neighbors(q, 10); });

    start = Clock::now();
    const auto serial = query_batch<3>(queries, oct_query, 1);
    const auto serial_time = elapsed_us(start);
    start = Clock::now();
    const auto parallel = query_batch<3>(queries, oct_query, 4);
    const auto parallel_time = elapsed_us(start);
    for (std::size_t i = 0; i < serial.size(); ++i)
        if (serial[i].points != parallel[i].points) throw std::runtime_error("Batch results differ");
    std::cout << "Serial/four-worker batch ms: " << serial_time / 1000 << " / " << parallel_time / 1000 << '\n';
    std::cout << "Flat node and index vector capacity MiB: "
              << static_cast<double>(flat.capacity() * sizeof(FlatNode)
                 + indices.capacity() * sizeof(std::size_t)) / (1024.0 * 1024.0) << '\n';
    print_peak_memory();
}
catch (const std::exception& error)
{
    std::cerr << error.what() << '\n';
    return 1;
}
