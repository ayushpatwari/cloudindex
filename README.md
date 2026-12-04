# CloudIndex

A learning project for a C++20 spatial indexing library and a separate SFML visualizer.
Point types, distance functions, uniform dataset generation, brute-force spatial
queries, and the interactive visualizer are implemented. KD-tree construction is
compiled into the core library and has dedicated structural tests. KD-tree nearest, radius, k-nearest, and rectangular range searches are implemented
and tested. All searches return the shared `SearchResult` type.

## Build and run on macOS (Apple Silicon)

Requires Apple Command Line Tools (`xcode-select --install`) and CMake >=3.28.
This Mac uses Apple Clang 21 and CMake 4.4.5. CMake is installed in the ignored
`.tools/cmake` Python environment, with `cmake`, `ctest`, and `cpack` command links
in `/opt/homebrew/bin`. Keep that environment in place while using those links.
On another Mac, install CMake using your preferred package manager.

```sh
cmake --preset macos-debug
cmake --build --preset macos-debug --parallel 4
ctest --preset macos-debug
open build/macos-debug/bin/cloudindex_visualizer.app
```

For an automatic 60-frame window check, run
`open -W build/macos-debug/bin/cloudindex_visualizer.app --args --smoke-test`.
The Mac visualizer is packaged as an application bundle for Launch Services. Release builds use `macos-release` for configure, build, and test;
headless builds use `macos-headless` and skip SFML and benchmarks.
The spatial-search benchmark executable is
`./build/macos-release/bin/cloudindex_benchmarks`; see the benchmark instructions below.

VS Code: select the **macOS Apple Clang** C/C++ configuration. Ctrl+Shift+B
configures and builds the Debug preset; **CloudIndex: test** runs tests. For F5,
install the recommended CodeLLDB extension and select **Debug CloudIndex (macOS)**.
Editor extensions are not installed automatically.

The core is a STATIC library that compiles `src/core/kdtree.cpp`.
`tests/kdtree_construction_test.cpp` checks empty and singleton trees, median
selection, alternating axes, ancestor split constraints, unique point coverage,
balance, duplicate and collinear points, fractional/negative coordinates, random
clouds, rebuilds, and preservation of caller input. Inputs in these tests have
finite coordinates. `tests/search_test.cpp` also covers KD-tree nearest-neighbor
correctness against brute force, tie handling, pruning, and shared counters.
Non-finite input policy is not covered.
A Mac-only FetchContent patch guards a null pixel encoding returned to SFML 3.0.2
on newer macOS versions; the dependency revision remains pinned.

## Original Windows environment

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
The benchmark measures brute-force queries, KD-tree queries, and KD-tree construction.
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

`CloudIndex::Core` / `cloudindex_core` is a STATIC library containing KD-tree
construction. It exports C++20, compiler options, and the public include directory
to consumers, and has no graphics dependency.
Executable targets: `cloudindex_visualizer`, `cloudindex_tests`, `cloudindex_benchmarks`.
Warnings apply to our consumers, not to upstream sources. Optional ASan/UBSan is
configured for Linux GCC/Clang using `-DCLOUDINDEX_ENABLE_SANITIZERS=ON`;
the current MinGW setup intentionally rejects that option. CI covers release and
headless sanitizer configurations; remote CI is not claimed to have run locally.

## Layout

```text
include/cloudindex/    public library headers
src/core/              compiled KD-tree construction
apps/visualizer/       SFML window boilerplate
tests/                 GoogleTest infrastructure and KD-tree construction tests
benchmarks/            reproducible search and index-construction benchmarks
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

## Visualizer search comparison

Click the **Backend** button in the inspector or press **Tab** to switch between
brute force and KD-tree searches. Switching preserves the query mode and
reruns the last query at the same position, updating highlighted points, the
algorithm label, and distance-evaluation count. Left-click for nearest-neighbor
search; right-click for radius search with a visible radius-75 circle.
Both indexes use the same dataset as brute force and are rebuilt when the point count changes.
Shift+left-click selects k-nearest search; K reruns the last position in k-nearest mode; Up/Down changes k and reruns the query.
The selected backend applies to nearest-neighbor, radius, k-nearest, and box range searches.
Press B to enter box mode, then drag a rectangle in any direction. Tab reruns the
same box using the other backend. Right-click returns to radius mode; K returns
to k-nearest mode. Box searches display `stats.point_checks`, counting one
containment check per visited point; their distance-evaluation count stays zero.

## Changing visualizer point count

Use the - / + buttons beside the dataset count, or the [ / ] keyboard keys, to
step through 100, 1,000, 10,000, and 100,000 points (default 1,000). Limits are
clamped at the first/last size. Changes regenerate the same seeded uniform
distribution, rebuild the KD-tree and quadtree, refresh cell geometry, and rerun
the current query while preserving its position, box, mode, and backend. k is
clamped to the new dataset size. An in-progress drag ends when the count changes.
Points and quadtree lines are batched into vertex arrays; marker size shrinks
for large datasets. The interactive dataset remains uniform; clustered inputs
are currently provided by the benchmark suite.

## Search results and counters

All implemented searches return a result containing `stats.distance_evaluations`.
Every implemented search (brute force and KD-tree) returns `SearchResult` with
a `points` vector and `stats`. Nearest-neighbor results contain zero or one index;
k-nearest results are ordered by distance then index, and radius results are
unordered. Check `result.points.empty()` before accessing `.front()`.
These types and `SearchStats` live in `include/cloudindex/search_result.hpp`.

Count point-to-query squared distances by calling
`result.stats.evaluate_distance(point, query)` (or the shared `stats` reference
inside a recursive helper). This both computes the distance and increments the
per-query counter. Split-plane checks, heap comparisons, sorting, and tree
construction are excluded. These are distance evaluations, not total comparisons
or a runtime measurement. Counters start at zero on every query and are returned
by value; there is no global counter. Empty searches and k=0 perform zero distance
evaluations. Brute-force nonempty queries scan N points (except k=0); KD-tree
nearest search evaluates at most N points and counts the root only once.

Example: `tree.nearest_neighbor(query).stats.distance_evaluations`.
The visualizer reads the same field for its existing brute-force modes.
Future range searches should also return `SearchResult` and pass their result
or `SearchStats` by reference through recursive calls.

## Reproducible benchmarks

```sh
cmake --preset macos-release -DCLOUDINDEX_BUILD_VISUALIZER=OFF
cmake --build --preset macos-release --target cloudindex_benchmarks --parallel 4
mkdir -p benchmark-results
./build/macos-release/bin/cloudindex_benchmarks \
  --benchmark_min_time=0.1s --benchmark_repetitions=3 \
  --benchmark_out=benchmark-results/search-release.json --benchmark_out_format=json
```

On Windows use `windows-release` and `build/release/bin/cloudindex_benchmarks.exe`.
The 108 cases cover 1,000 / 10,000 / 100,000 points on two distributions:
0 = uniform; 1 = four Gaussian clusters (centers at +/-600, sigma 80), clipped
inside [-1000,1000] on each axis. Point generation uses seed 42; all queries
use a separate uniform batch of 128 positions with seed 1337. The clustered
workload therefore includes queries in gaps between clusters as well as near them.

| Operation | Backends | Parameters |
| --- | --- | --- |
| Nearest | Brute force, KD-tree | One neighbor |
| Radius | Brute force, KD-tree | Radius 50 and 200 |
| k-nearest | Brute force, KD-tree | k=10 and k=32 |
| Box range | Brute force, KD-tree, quadtree | Square half-width 50 and 200 |
| Construction | KD-tree, quadtree | Quadtree capacity 16, max depth 20 |

Every query iteration runs the **entire 128-query batch**, so all backends get
exactly the same query mix. Standard Time/CPU columns are per batch; divide by
128 for per-query timings. The `seconds/query` counter already reports CPU
seconds per query. `items_per_second` is query throughput. The suite also reports
`evaluations/query`, `point_checks/query`, and `matches/query`. Construction rows
measure one full build per iteration and input-point throughput.

Generation, tree setup, and oracle comparisons are outside query timing. All
indexed answers are checked against brute force on all 128 queries before
measurement. Unordered radius/range results are sorted only for validation,
not inside the timed loop. Query timing includes result allocation/destruction
and counter collection for every backend. Build timing includes each public
build method's validation/copying/partitioning/allocation, but excludes input
generation and teardown. Construction and query costs remain separate.

Filter cases with `--benchmark_filter=Radius`, `KNearest`, `Range`, or `Build`.
The repeated query batch favors warm caches. Aggregate median/variation rows
summarize repetitions, not per-query P95/P99 latency. Fixed seeds reproduce inputs
on the same standard-library platform; floating-point random distributions can
differ between libraries. Use Release builds with other heavy applications idle.
These are 2D workloads up to 100,000 points; million-point, memory, and latency
percentile studies remain future work.

## Shared 2D and 3D templates

The core uses `Point<Dimensions>`, `Box<Dimensions>`, and `KDTreeT<Dimensions>`.
`Point2d` / `Point3d` and `Box2d` / `Box3d` are aliases for dimensions 2 and 3.
Point specializations preserve aggregate initialization and `.x`, `.y`, `.z`;
algorithms use `point[axis]`. `KDTree` and `KDTree2d` alias `KDTreeT<2>`, while
`KDTree3d` aliases `KDTreeT<3>`. The existing 2D visualizer, quadtree, and benchmarks
continue to use their existing names.

```cpp
auto points = cloudindex::generate_uniform_points<3>(1000, -100.0, 100.0, 42);
cloudindex::KDTree3d tree;
tree.build(points);
auto nearest = tree.nearest_neighbor({1.0, 2.0, 3.0});
auto radius = tree.radius_search({1.0, 2.0, 3.0}, 10.0);
auto knn = tree.k_nearest_neighbors({1.0, 2.0, 3.0}, 10);
cloudindex::Box3d box{{-10.0, -10.0, -10.0}, {10.0, 10.0, 10.0}};
auto range = tree.range_search(box);
auto baseline = cloudindex::nearest_neighbor(points, cloudindex::Point3d{1, 2, 3});
```

Distance, uniform generation, shared counters, all four brute-force queries,
and all four KD-tree queries share dimension-generic implementations. Thin
2D/3D brute-force overloads preserve vector-to-span conversion and braced query
arguments; other dimensions can call `nearest_neighbor<N>(points, query)` and
its companion templates explicitly. All queries return `SearchResult`.

KD-tree definitions live in `include/cloudindex/detail/kdtree.tpp`, included by
`kdtree.hpp`, so the compiler can instantiate them. `src/core/kdtree.cpp` explicitly
instantiates dimensions 2 and 3 into the core library. The splitting axis is
`depth % Dimensions`; box validation/containment and distance computation loop
across all axes. A 4D regression case exercises the same generic implementation.
The new dimensional tests also cover z-only separation, XYZ partitions, ties,
boundaries, counters, and 3D agreement with brute force. The current visualizer
and benchmark workloads remain 2D; 3D rendering is future work. QuadTree and
Octree now share the orthant-tree implementation described below.

## Shared quadtree / octree templates and forwarding headers

`OrthantTree<Dimensions>` and `OrthantNode<Dimensions>` live in
`include/cloudindex/orthant_tree.hpp`, with method definitions in
`include/cloudindex/detail/orthant_tree.tpp`. QuadTree/QuadNode alias dimension 2;
Octree/OctNode alias dimension 3. Nodes have 2^Dimensions children, with each
axis contributing one child-index bit (x=1, y=2, z=4). Midpoint ties go high.
Validation, bucket capacity, depth/precision stopping conditions, rebuilding,
range pruning, and shared SearchResult counters use one implementation.
`src/core/quadtree.cpp` explicitly instantiates both supported dimensions.

The small `point2d.hpp`, `point3d.hpp`, `box2d.hpp`, `box3d.hpp`, `quadtree.hpp`,
and `octree.hpp` files are intentional forwarding headers. They keep existing
include paths usable while the definitions live in the shared template headers.
They are not empty placeholders. Comments inside each identify its shared file.

```cpp
cloudindex::Octree tree(16, 20);
auto points = cloudindex::generate_uniform_points<3>(1000, -100.0, 100.0, 42);
tree.build(points, {{-100, -100, -100}, {100, 100, 100}});
auto result = tree.range_search({{-10, -10, -10}, {10, 10, 10}});
```

All previous quadtree methods remain available through their original names.
Octree range searches include touching faces/edges/corners and count containment
checks rather than distance evaluations. Octree nearest/radius/k-nearest APIs
are separate future work. The separate 3D viewer currently renders the point cloud;
query overlays are the next milestone.

## Quadtree visualization

Press Q for quadtree box-search mode. A starter rectangle appears if none has
been selected; drag to replace it. Green outlines show quadtree leaf cells,
and orange points are query matches. V toggles the cell overlay. The inspector
shows leaf-cell count, capacity, matching points, and containment checks.
In box mode, Tab or the Backend button cycles brute force → KD-tree → quadtree.
Other query modes use brute force and KD-tree; leaving quadtree box mode for
radius or k-nearest selects the KD-tree backend. The tree and cell geometry
are rebuilt when the dataset size changes, independently of each query.

## Quadtree

`QuadTree(leaf_capacity = 16, max_depth = 20)` owns a copy of its input points.
Call `build(points, bounds)` with a finite, ordered root rectangle containing all
points, then `range_search(query_bounds)` to obtain a shared `SearchResult`.
Range queries include boundary points and increment `stats.point_checks` once
per tested leaf point; distance evaluations remain zero.

Leaves hold indices; internal nodes have four children in low-x/low-y,
high-x/low-y, low-x/high-y, high-x/high-y order. Midpoint ties go to the high
side. Subdivision stops at the configured depth or when floating-point bounds
cannot split strictly on both axes. Terminal leaves may exceed capacity, so
coincident points and degenerate root bounds remain valid. Root depth is zero;
max_depth=0 disables subdivision. Zero capacity is rejected. An empty build
creates an empty leaf with the supplied root bounds. Failed rebuilds preserve
the existing tree. Queries can extend outside the root rectangle.

`tests/quadtree_test.cpp` covers construction invariants, ownership, rebuilds,
invalid inputs, extreme and degenerate bounds, duplicates, inclusive range
queries, counters, and 1,500 seeded comparisons against brute force.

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


## 3D point-cloud viewer

Build with the existing `macos-debug` preset. In VS Code, select
**Debug CloudIndex 3D (macOS)** and press F5. From the project directory:

```sh
open build/macos-debug/bin/cloudindex_visualizer_3d.app
```

The separate viewer draws a seeded 3D cloud with perspective, depth testing,
a ground grid, RGB axes, and a bounding cube. Drag to orbit, scroll or use
+/- to zoom, use arrow keys to rotate, R to reset, Space for automatic orbit,
and G to toggle the grid. Use [ / ] or the sidebar buttons to select 100,
1,000, 10,000, or 100,000 points. Escape closes the window.

The CMake target is `cloudindex_visualizer_3d`; Windows builds produce
`cloudindex_visualizer_3d.exe`. The existing 2D viewer remains a separate target.
Octree cell outlines and interactive 3D box queries are the next step.
