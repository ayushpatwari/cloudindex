# CloudIndex

A learning project for a C++20 spatial indexing library and a separate SFML visualizer.
The current milestone is development infrastructure and a dark graphical window only.
No point types, distance functions, datasets, or spatial algorithms are implemented.

## Local environment

Windows x64; MSYS2 UCRT64 GCC 14.2.0, MinGW Make and GDB; Git 2.45.1;
CMake 3.31.6 copied from RaySense's local tools into ignored `.tools/cmake`.
RaySense is not changed. No global PATH or package installation is required.
On a fresh machine install CMake >=3.28 and C++20 tools; adapt the machine-specific
Windows presets if MSYS2 is installed elsewhere. `scripts/dev.ps1` also accepts CMake on PATH.
VS Code recommendations: Microsoft C/C++ and CMake Tools. Ctrl+Shift+B builds;
F5 launches GDB. Extension installation is not assumed.

## Build and run (PowerShell, from this directory)

```powershell
.\scripts\dev.ps1 configure
.\scripts\dev.ps1 build
.\scripts\dev.ps1 test
.\scripts\dev.ps1 run
.\scripts\dev.ps1 window-smoke
.\scripts\dev.ps1 configure -Configuration release
.\scripts\dev.ps1 build -Configuration release
.\scripts\dev.ps1 benchmark -Configuration release
```

The window is 1280 x 800 with a dark background. Close it with the title-bar X or
Escape. `window-smoke` renders 60 frames and closes automatically.
The benchmark exercises only the harness; its timing says nothing about spatial search.
For future results add `--benchmark_out=results.json --benchmark_out_format=json`
when invoking the release executable; store generated results in `benchmark-results/`.

Direct equivalents (add `.tools/cmake/bin` and `C:/msys64/ucrt64/bin` to session PATH):

```powershell
cmake --preset windows-debug
cmake --build --preset windows-debug --parallel 4
ctest --preset windows-debug
.\build\debug\bin\cloudindex_visualizer.exe
.\build\release\bin\cloudindex_benchmarks.exe --benchmark_min_time=0.01s
```

Headless: configure/build/test with `windows-headless`. No SFML is fetched or linked.
Portable CLI: `cmake -S . -B build/local -DCLOUDINDEX_BUILD_VISUALIZER=OFF`,
`cmake --build build/local`, then `ctest --test-dir build/local --output-on-failure`.
Disable tests with `-DBUILD_TESTING=OFF` and benchmarks with
`-DCLOUDINDEX_BUILD_BENCHMARKS=OFF` for a dependency-free core configure.

## Dependencies and targets

FetchContent configures static SFML 3.0.2 (graphics/window/system only), GoogleTest
1.15.2, and Google Benchmark 1.9.4 at pinned revisions. First configure requires
network access; subsequent builds reuse the local source/build cache.
See CMakeLists.txt for exact revisions and authoritative upstream repositories:
https://github.com/SFML/SFML, https://github.com/google/googletest,
https://github.com/google/benchmark.

`CloudIndex::Core` / `cloudindex_core` is initially an INTERFACE library with no
implementation. It carries C++20 and the public include directory, and has no graphics
dependency. Add implementation files incrementally and convert it to STATIC when needed.
Executable targets: `cloudindex_visualizer`, `cloudindex_tests`, `cloudindex_benchmarks`.
Warnings apply to our consumers, not to upstream sources. Optional ASan/UBSan is
configured for Linux GCC/Clang using `-DCLOUDINDEX_ENABLE_SANITIZERS=ON`;
the current MinGW setup intentionally rejects that option. CI covers release and
headless sanitizer configurations; remote CI is not claimed to have run locally.

## Layout

```text
include/cloudindex/    public library headers (empty until your first assignment)
src/core/              future compiled library modules
apps/visualizer/       SFML window boilerplate
tests/                 GoogleTest infrastructure smoke
benchmarks/            Google Benchmark infrastructure smoke
datasets/              ignored local datasets
assets/                future presentation assets
docs/                  assignments and verification
scripts/               development commands
.vscode/               IntelliSense, build, debug
.github/workflows/     CI
```

Build outputs, downloaded dependencies, and large datasets are ignored. The repository
is local only: no remote, publish, push, or initial commit is performed automatically.
License selection is pending; see LICENSE before redistribution.

## Roadmap and learning agreement

1. Environment and minimal window (current setup).
2. Point representation, then distances, deterministic datasets, and drawing points.
3. Brute-force nearest, k-nearest, and radius queries; mouse queries and timing.
4. KD-tree construction, partitions, then pruned searches checked against brute force.
5. Quadtree insertion and range queries with configurable depth and capacity.
6. Generic 2D/3D representations, octree, CSV and KITTI loading.
7. Reproducible benchmarks across distributions and sizes, latency percentiles, memory,
   contiguous layouts, profiling and eventually parallel batches.
8. Reusable API, examples, documentation, and possible RaySense integration.

Million-point support and speedups are goals, not measured achievements. Measure build
cost separately from query cost; verify exact search results before optimizing.
The learner writes all algorithms. Mentoring proceeds one assignment at a time with
review and tests before advancing. Start with docs/first-assignment.md.
