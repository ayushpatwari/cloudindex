#include "cloudindex/brute_force.hpp"
#include "cloudindex/dataset.hpp"
#include "cloudindex/kdtree.hpp"
#include "cloudindex/quadtree.hpp"

#include <benchmark/benchmark.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <random>
#include <string>
#include <vector>

namespace
{
using namespace cloudindex;
constexpr std::size_t query_count = 128;
constexpr Box2d root_bounds{{-1000, -1000}, {1000, 1000}};
enum class Query { Nearest, Radius, KNearest, Range };
enum class Backend { BruteForce, KDTree, QuadTree };

std::vector<Point2d> make_points(std::size_t count, std::int64_t distribution)
{
    if (distribution == 0)
        return generate_uniform_points(count, -1000, 1000, 42);
    constexpr std::array<Point2d, 4> centers{{{-600,-600}, {-600,600}, {600,-600}, {600,600}}};
    std::mt19937 engine(42);
    std::normal_distribution<double> offset(0, 80);
    std::vector<Point2d> points;
    points.reserve(count);
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto& center = centers[i % centers.size()];
        points.push_back({std::clamp(center.x + offset(engine), -1000.0, 1000.0),
                          std::clamp(center.y + offset(engine), -1000.0, 1000.0)});
    }
    return points;
}

const char* distribution_name(std::int64_t distribution)
{
    return distribution == 0 ? "uniform" : "four clusters; sigma=80; clipped to root";
}

template<Query query_type, Backend backend>
SearchResult execute(const std::vector<Point2d>& points, const KDTree& kd,
                     const QuadTree& quad, const Point2d& query, std::int64_t parameter)
{
    if constexpr (query_type == Query::Nearest)
    {
        if constexpr (backend == Backend::KDTree) return kd.nearest_neighbor(query);
        else return nearest_neighbor(points, query);
    }
    else if constexpr (query_type == Query::Radius)
    {
        if constexpr (backend == Backend::KDTree) return kd.radius_search(query, static_cast<double>(parameter));
        else return radius_search(points, query, static_cast<double>(parameter));
    }
    else if constexpr (query_type == Query::KNearest)
    {
        if constexpr (backend == Backend::KDTree) return kd.k_nearest_neighbors(query, static_cast<std::size_t>(parameter));
        else return k_nearest_neighbors(points, query, static_cast<std::size_t>(parameter));
    }
    else
    {
        const double half_width = static_cast<double>(parameter);
        const Box2d box{{query.x - half_width, query.y - half_width},
                        {query.x + half_width, query.y + half_width}};
        if constexpr (backend == Backend::KDTree) return kd.range_search(box);
        else if constexpr (backend == Backend::QuadTree) return quad.range_search(box);
        else return range_search(points, box);
    }
}

template<Query query_type, Backend backend>
void benchmark_queries(benchmark::State& state)
{
    const auto points = make_points(static_cast<std::size_t>(state.range(0)), state.range(1));
    // Separate seed and a uniform query batch shared by every backend/distribution.
    const auto queries = generate_uniform_points(query_count, -1000, 1000, 1337);
    const auto parameter = query_type == Query::Nearest ? std::int64_t{0} : state.range(2);
    KDTree kd;
    kd.build(points);
    QuadTree quad(16, 20);
    if constexpr (query_type == Query::Range) quad.build(points, root_bounds);

    // Validate the indexed answers before timing, including unordered result sets.
    for (const auto& query : queries)
    {
        auto expected = execute<query_type, Backend::BruteForce>(points, kd, quad, query, parameter);
        auto actual = execute<query_type, Backend::KDTree>(points, kd, quad, query, parameter);
        if constexpr (query_type == Query::Range || query_type == Query::Radius)
        {
            std::sort(expected.points.begin(), expected.points.end());
            std::sort(actual.points.begin(), actual.points.end());
        }
        if (actual.points != expected.points)
        {
            state.SkipWithError("KD-tree result differs from brute force");
            return;
        }
        if constexpr (query_type == Query::Range)
        {
            auto quad_result = quad.range_search({{query.x - static_cast<double>(parameter), query.y - static_cast<double>(parameter)},
                                                  {query.x + static_cast<double>(parameter), query.y + static_cast<double>(parameter)}});
            std::sort(quad_result.points.begin(), quad_result.points.end());
            if (quad_result.points != expected.points)
            {
                state.SkipWithError("Quadtree result differs from brute force");
                return;
            }
        }
    }

    std::uint64_t distances = 0, point_checks = 0, matches = 0;
    for (auto iteration : state)
    {
        (void)iteration;
        // Every iteration measures the complete batch, avoiding backend-dependent
        // query frequencies when Google Benchmark chooses different iteration counts.
        for (const auto& query : queries)
        {
            auto result = execute<query_type, backend>(points, kd, quad, query, parameter);
            benchmark::DoNotOptimize(result);
            distances += result.stats.distance_evaluations;
            point_checks += result.stats.point_checks;
            matches += result.points.size();
        }
    }
    const double measured_queries = static_cast<double>(state.iterations()) * static_cast<double>(queries.size());
    state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(queries.size()));
    state.counters["evaluations/query"] = static_cast<double>(distances) / measured_queries;
    state.counters["point_checks/query"] = static_cast<double>(point_checks) / measured_queries;
    state.counters["matches/query"] = static_cast<double>(matches) / measured_queries;
    state.counters["seconds/query"] = benchmark::Counter(measured_queries,
        benchmark::Counter::kIsRate | benchmark::Counter::kInvert);
    state.SetLabel(std::string(distribution_name(state.range(1))) + "; seeds=42/1337; 128 uniform queries");
}

template<Backend backend>
void benchmark_build(benchmark::State& state)
{
    const auto points = make_points(static_cast<std::size_t>(state.range(0)), state.range(1));
    if constexpr (backend == Backend::KDTree)
    {
        KDTree tree;
        for (auto iteration : state)
        {
            (void)iteration;
            tree.build(points);
            benchmark::DoNotOptimize(tree.root());
            benchmark::ClobberMemory();
            state.PauseTiming();
            tree = KDTree{};
            state.ResumeTiming();
        }
    }
    else
    {
        QuadTree tree(16, 20);
        for (auto iteration : state)
        {
            (void)iteration;
            tree.build(points, root_bounds);
            benchmark::DoNotOptimize(tree.root());
            benchmark::ClobberMemory();
            state.PauseTiming();
            tree = QuadTree{16, 20};
            state.ResumeTiming();
        }
    }
    state.SetItemsProcessed(state.iterations() * state.range(0));
    state.SetLabel(std::string(distribution_name(state.range(1))) + "; seed=42; generation/teardown excluded");
}

void basic_args(benchmark::internal::Benchmark* benchmark)
{
    benchmark->ArgNames({"points", "distribution"})->Unit(benchmark::kMicrosecond);
    for (const auto n : {1000, 10000, 100000})
        for (const auto distribution : {0, 1}) benchmark->Args({n, distribution});
}
void radius_args(benchmark::internal::Benchmark* benchmark)
{
    benchmark->ArgNames({"points", "distribution", "radius"})->Unit(benchmark::kMicrosecond);
    for (const auto n : {1000, 10000, 100000})
        for (const auto distribution : {0, 1})
            for (const auto radius : {50, 200}) benchmark->Args({n, distribution, radius});
}
void knn_args(benchmark::internal::Benchmark* benchmark)
{
    benchmark->ArgNames({"points", "distribution", "k"})->Unit(benchmark::kMicrosecond);
    for (const auto n : {1000, 10000, 100000})
        for (const auto distribution : {0, 1})
            for (const auto k : {10, 32}) benchmark->Args({n, distribution, k});
}
void range_args(benchmark::internal::Benchmark* benchmark)
{
    benchmark->ArgNames({"points", "distribution", "half_width"})->Unit(benchmark::kMicrosecond);
    for (const auto n : {1000, 10000, 100000})
        for (const auto distribution : {0, 1})
            for (const auto half_width : {50, 200}) benchmark->Args({n, distribution, half_width});
}

void BM_BruteForceNearest(benchmark::State& s) { benchmark_queries<Query::Nearest, Backend::BruteForce>(s); }
void BM_KDTreeNearest(benchmark::State& s) { benchmark_queries<Query::Nearest, Backend::KDTree>(s); }
void BM_BruteForceRadius(benchmark::State& s) { benchmark_queries<Query::Radius, Backend::BruteForce>(s); }
void BM_KDTreeRadius(benchmark::State& s) { benchmark_queries<Query::Radius, Backend::KDTree>(s); }
void BM_BruteForceKNearest(benchmark::State& s) { benchmark_queries<Query::KNearest, Backend::BruteForce>(s); }
void BM_KDTreeKNearest(benchmark::State& s) { benchmark_queries<Query::KNearest, Backend::KDTree>(s); }
void BM_BruteForceRange(benchmark::State& s) { benchmark_queries<Query::Range, Backend::BruteForce>(s); }
void BM_KDTreeRange(benchmark::State& s) { benchmark_queries<Query::Range, Backend::KDTree>(s); }
void BM_QuadTreeRange(benchmark::State& s) { benchmark_queries<Query::Range, Backend::QuadTree>(s); }
void BM_KDTreeBuild(benchmark::State& s) { benchmark_build<Backend::KDTree>(s); }
void BM_QuadTreeBuild(benchmark::State& s) { benchmark_build<Backend::QuadTree>(s); }

BENCHMARK(BM_BruteForceNearest)->Apply(basic_args);
BENCHMARK(BM_KDTreeNearest)->Apply(basic_args);
BENCHMARK(BM_BruteForceRadius)->Apply(radius_args);
BENCHMARK(BM_KDTreeRadius)->Apply(radius_args);
BENCHMARK(BM_BruteForceKNearest)->Apply(knn_args);
BENCHMARK(BM_KDTreeKNearest)->Apply(knn_args);
BENCHMARK(BM_BruteForceRange)->Apply(range_args);
BENCHMARK(BM_KDTreeRange)->Apply(range_args);
BENCHMARK(BM_QuadTreeRange)->Apply(range_args);
BENCHMARK(BM_KDTreeBuild)->Apply(basic_args);
BENCHMARK(BM_QuadTreeBuild)->Apply(basic_args);
} // namespace
