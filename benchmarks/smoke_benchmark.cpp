#include <benchmark/benchmark.h>

// Harness smoke only; this measures no spatial algorithm or performance target.
static void BM_Infrastructure(benchmark::State& state)
{
    for (auto _ : state)
    {
        (void)_;
        int value = 42;
        benchmark::DoNotOptimize(value);
    }
}
BENCHMARK(BM_Infrastructure);
