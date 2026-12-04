# CloudIndex setup report

Project location: `C:\Users\ayush\Projects\cloudindex`

Initial setup is complete. No point representation, distance calculation, dataset
generator, search, KD-tree, quadtree, or octree has been implemented. RaySense's
project files were not modified. Its local CMake installation was read and copied.

## Environment

- Windows x64, OS build 10.0.22631.
- MSYS2 UCRT64 GCC 14.2.0; C++20 compilation verified by the smoke consumer.
- CMake 3.31.6 copied to ignored `.tools/cmake`; not installed globally.
- Git 2.45.1.windows.1; new local repository initialized on `main`.
- Existing MinGW Make and GDB reused from `C:/msys64/ucrt64/bin`.
- VS Code already has Microsoft C/C++ and CMake Tools installed.

## Configured dependencies

Static FetchContent dependencies, downloaded and built locally:

| Dependency | Version | Pinned Git object | Resolved commit |
|---|---|---|---|
| SFML | 3.0.2 | `0fa201c969e48ecc253581c5841ce73f44d42f49` | same |
| GoogleTest | 1.15.2 | `b514bdc898e2951020cbdca1304b75f5950d1f59` | same |
| Google Benchmark | 1.9.4 | `31c66f47f60d06790a4885a261d682ba339bd100` (annotated tag object) | `eddb0241389718a23a42db6af5f0164b6e0139af` |

SFML audio and network modules are disabled. The core target has no SFML dependency.
SFML's pinned source also manages its own platform dependencies, including FreeType.
No global tool or VS Code extension installation was needed.

## Created files and structure

```text
cloudindex/
  CMakeLists.txt                 C++20 targets, warnings, dependencies, sanitizer option
  CMakePresets.json              Windows Debug, Release, headless presets
  README.md                     objectives, commands, architecture and roadmap
  LICENSE                       license selection pending; rights reserved for now
  .gitignore                    build outputs, local tools and datasets excluded
  include/cloudindex/.gitkeep    empty public API directory
  src/core/.gitkeep              empty implementation directory
  apps/visualizer/main.cpp       minimal dark window, X/Escape handling, smoke mode
  tests/smoke_test.cpp           C++20 / GoogleTest infrastructure smoke
  benchmarks/smoke_benchmark.cpp Google Benchmark infrastructure smoke
  datasets/README.md            local data policy
  assets/.gitkeep
  docs/first-assignment.md       first independent assignment and acceptance criteria
  docs/setup-verification.md     this report
  scripts/dev.ps1               configure/build/test/run/smoke/benchmark commands
  .vscode/                      settings, extensions, IntelliSense, tasks, GDB launch
  .github/workflows/ci.yml       Linux Release and headless sanitizer jobs
```

`cloudindex_core` / `CloudIndex::Core` is an empty INTERFACE target. Convert it to
a compiled STATIC library when you introduce compiled modules. Executable targets
are `cloudindex_visualizer`, `cloudindex_tests`, and `cloudindex_benchmarks`.
No initial commit, remote, or GitHub push was performed.

## Build and execution

Run these commands in PowerShell:

```powershell
Set-Location C:\Users\ayush\Projects\cloudindex
.\scripts\dev.ps1 configure
.\scripts\dev.ps1 build
.\scripts\dev.ps1 run
```

The launcher sets the compiler runtime PATH for its own session. The visualizer
opens a 1280 x 800 dark window. X and Escape handlers are present in the source.
For VS Code, open this directory, use Ctrl+Shift+B to build and F5 to debug.

## Testing

```powershell
.\scripts\dev.ps1 test
.\scripts\dev.ps1 window-smoke
.\scripts\dev.ps1 configure -Configuration headless
.\scripts\dev.ps1 build -Configuration headless
.\scripts\dev.ps1 test -Configuration headless
```

Verified locally: Debug build succeeded; 1/1 GoogleTest smoke passed. Headless
build succeeded and 1/1 smoke passed without configuring SFML. Release build
succeeded and its 1/1 smoke passed. These are infrastructure tests only.

## Benchmarking

```powershell
.\scripts\dev.ps1 configure -Configuration release
.\scripts\dev.ps1 build -Configuration release
.\scripts\dev.ps1 benchmark -Configuration release
```

Verified locally: `BM_Infrastructure` completed successfully in Release. It
contains only a benchmark optimization barrier and is not a spatial performance
measurement. No throughput, memory, scale, or search performance target is claimed.

## Graphical verification

Automated window smoke rendered 60 frames and exited with code 0. The normal
window was opened and its dark canvas visually confirmed. The user stopped
computer use with physical Escape during the title-bar close check; no further UI
actions were taken. Title-bar close behavior is therefore not verified. The normal
visualizer was still running at the last process check and can be closed manually.

The implementation uses the SFML 3 event loop documented at
https://www.sfml-dev.org/tutorials/3.0/window/window/ and drawing calls documented at
https://www.sfml-dev.org/tutorials/3.0/graphics/draw/.

## Outstanding configuration items

- No build or dependency blockers remain.
- GitHub Actions has been authored but not run remotely.
- ASan/UBSan is configured for Linux GCC/Clang and has not been executed here;
  enabling it on this MinGW preset produces an explicit unsupported-platform error.
- Select an open-source license before publishing the project for reuse.
- VS Code configuration is present; an interactive GDB debugging session was not exercised.
- Initial FetchContent configuration requires Internet access. Machine-specific
  Windows compiler/debugger paths must be adapted on other machines.

## Your first independent programming assignment

Objective: implement `cloudindex::Point2D` yourself in
`include/cloudindex/point2d.hpp`. It will be the value stored by later indexes.

Concepts: structs, namespaces, default member initialization, aggregate
initialization, const objects, and value copying. The mathematical model is an
ordered Cartesian pair (x, y); coordinate order matters.

Requirements and expected behavior: use two `double` coordinates named `x` and
`y`; default construction gives (0, 0); initialization with two coordinates
preserves them; const points are readable; copies are independent values. Keep
the header independent of SFML and protect it against repeated inclusion.

Acceptance tests: default values, (3.5, -2.0), (0.0, 0.0), reading a const point,
and modifying a copy without changing the original. Add these to the existing
GoogleTest target. A headless C++20 consumer must compile successfully.

Create only the header and its tests. Do not implement distances, generators, or
searches yet. Share your code for review and testing before the next assignment.


## macOS verification — November 30, 2026

- Apple Silicon arm64, Apple Clang 21.0.0; CMake 4.4.5 installed via the PyPI
  CMake package in `.tools/cmake`, a Python virtual environment.
- `/opt/homebrew/bin/{cmake,ctest,cpack}` link to that environment. Homebrew's
  nested sandbox prevented the Homebrew bottle installation; it was not used.
- `cmake --preset macos-debug` and
  `cmake --build --preset macos-debug --parallel 4` succeeded, including the
  visualizer, GoogleTest smoke executable, and benchmark harness.
- `ctest --preset macos-debug`: 1/1 infrastructure tests passed.
- Debug benchmark harness ran with `--benchmark_min_time=0.01s`. Its timings
  are not spatial-query measurements. CPU metadata/affinity warnings occurred.
- A Mac-only, idempotent FetchContent patch adds a null pixel-encoding guard
  to pinned SFML 3.0.2. Without it, window initialization crashed in
  `CFStringCompare` after `CGDisplayModeCopyPixelEncoding` returned null.
- Visualizer built as a `.app` bundle. Launched through native app control and
  visually verified the rendered 1,000-point cloud and query inspector.
  The sandboxed command-line window smoke check could not create an OpenGL
  context; `open` from the sandbox also failed. Neither is claimed as passing.
- macOS Debug, Release, and headless presets and VS Code build/LLDB settings
  were added. Only the Debug preset was built and tested during this setup;
  editor debugging and the other build configurations were not exercised.
- Learner algorithm files were not modified. The incomplete KD-tree source
  remains excluded from the build. Passing infrastructure checks do not
  validate the KD-tree or establish algorithm correctness.


## KD-tree construction integration — November 30, 2026

`cloudindex_core` is now a STATIC library compiling `src/core/kdtree.cpp` with
public include paths and C++20/warning requirements. The existing test target
also compiles `tests/kdtree_construction_test.cpp`. The macOS Debug configure and
full build passed, and CTest passed all 11 tests (10 construction tests plus the
infrastructure smoke test). Construction tests exercise finite coordinates,
including deterministic random clouds of sizes 0 through 128, ancestor split
constraints, balance, coverage, duplicates, collinear inputs, and rebuilds.
The learner requested the numeric iterator-offset casts be corrected; those
casts were the only implementation changes made during this integration.
KD-tree search remains unimplemented. No performance claim is made.


## Shared search counters and nearest-neighbor tests — November 30, 2026

Search results now share `SearchStats` from `search_result.hpp`, exposed as
`result.stats.distance_evaluations`. All existing brute-force searches and KD-tree
nearest-neighbor search use `SearchStats::evaluate_distance` to count actual
point-distance evaluations. The KD-tree root is evaluated once by its recursive
helper. Search/traversal algorithms were retained; no radius or k-nearest KD-tree
algorithm was added. The visualizer was migrated to the shared stats field.
The macOS Debug build passed and CTest passed all 20 tests. New permanent tests
cover counter reset, empty/singleton cases, k=0, brute-force scan counts, preserved
radius/k results, cross-plane and tie-boundary cases, duplicates, pruning, and
nearest-neighbor agreement with brute force for seeded finite-coordinate inputs.


## Visualizer backend toggle — November 30, 2026

Added a clickable nearest-backend selector with Tab shortcut, using the same
fixed dataset and rerunning the last query. No search algorithms were modified.
The macOS Debug build and all 20 tests passed. Native UI checks verified mouse
and Tab switching: at the same query, both backends returned point index 105;
brute force evaluated 1,000 distances and the KD-tree evaluated 12. These counts
are one observed query, not a general performance guarantee.


## Radius-search visualization — November 30, 2026

The Backend selector now routes both nearest-neighbor and radius queries to
brute force or the learner-written KD-tree implementation, preserving query
position and mode when toggled. Right-click renders the radius-75 circle and
highlights matches. k-nearest remains brute force. Algorithms were not changed.
The Mac Debug build and existing 20 tests passed. A temporary sanitizer-enabled
check compared 15,150 radius queries against brute force with matching indices.
Native UI verification found 36 matches with both backends at the same query:
1,000 brute-force distance evaluations versus 99 KD-tree evaluations.


## Rectangular range search — December 2, 2026

Fixed the learner's y-axis branch to use y bounds, removed circular Box2d includes,
and counted containment checks in `SearchStats::point_checks` rather than distance
evaluations. Added a brute-force range baseline using the shared result type.
Box mode (B) supports drag selection in either direction, highlights matches,
and preserves the rectangle across backend switches. The Mac Debug build passed;
all 36 tests passed, including four range tests with 5,050 seeded box comparisons.
Native UI checks found 68 matches for the same rectangle with both backends:
1,000 brute-force containment checks versus 127 KD-tree checks. Reverse dragging
produced the same rectangle and results. Counts describe this query only.


## Nearest-neighbor benchmarks — December 2, 2026

Replaced the infrastructure-only benchmark with brute-force nearest queries,
KD-tree nearest queries, and KD-tree construction at 1k, 10k, and 100k uniform
points. Seeded point and query generation, tree setup, and an oracle comparison
of all 128 queries are outside query timing. Distance counters are reported per
query. Construction excludes generation and teardown. No core algorithms changed.
Release was configured without the visualizer, reusing the existing pinned
GoogleTest and Google Benchmark source caches; all 36 Release tests passed.
The suite ran with minimum time 0.1s and three repetitions. JSON reported Release
mode and no benchmark errors. Median CPU microseconds per query were:

| Points | Brute force | KD-tree | KD evaluations/query | Build CPU ms |
| --- | --- | --- | --- | --- |
| 1,000 | 1.260 | 0.164 | 15.72 | 0.063 |
| 10,000 | 12.749 | 0.233 | 18.97 | 1.689 |
| 100,000 | 125.811 | 0.320 | 22.69 | 20.604 |

This is a repeated-query, warm-cache uniform workload on this Mac. Build and
query timing are separate, and the medians are across repetitions rather than
per-query latency percentiles. Benchmark emitted macOS CPU frequency/affinity
metadata warnings, so its estimated CPU frequency is not used in reporting.


## Quadtree implementation — December 2, 2026

Implemented all declared quadtree methods in `src/core/quadtree.cpp`, fixed the
header child-array syntax and missing includes, and added nine permanent tests.
Construction owns point data, validates root bounds and points, routes midpoint
ties high, redistributes leaf buckets, and stops at max depth or unsplittable
floating-point bounds. Range search prunes nonoverlapping regions and returns
shared SearchResult statistics. Failed rebuilds preserve the previous tree.
The macOS Debug build passed without project-source warnings; all 45 tests
passed. All nine quadtree tests also passed in a separately instrumented
AddressSanitizer/UndefinedBehaviorSanitizer build, including 1,500 seeded range
comparisons with brute force. The standalone compilation emitted a GoogleTest
header character-conversion warning; no sanitizer runtime errors were reported.


## Quadtree visualization — December 2, 2026

Added quadtree as a third box-search backend, rendering its 139 leaf bounds
(capacity 16), plus Q to activate it and V to toggle the cell overlay. Tab
preserves the rectangle while cycling brute force, KD-tree, and quadtree.
Q supplies a starter [300,500] square on both axes when no rectangle exists.
The build passed and all 45 existing tests passed. Native UI checks verified
cell rendering, the V control, and all three backends returning 102 matches
for the starter box: 1,000 brute-force checks, 167 KD-tree checks, and 220
quadtree checks. Search algorithms were not changed. Automated mouse dragging
did not deliver a new selection during this UI run; drag logic is retained
from the previously verified box visualizer.


## Broader benchmarks and adjustable point count — December 2, 2026

Replaced the nearest-only source with `benchmarks/search_benchmark.cpp`. The
108 registered cases cover nearest/radius/k-nearest/box queries and both index
builds at 1k/10k/100k points on uniform and four-cluster datasets. Radius values
are 50 and 200; k values are 10 and 32; square half-widths are 50 and 200.
Box queries compare brute force, KD-tree, and quadtree. Every timed query
iteration runs all 128 seeded uniform query positions. Standard timing columns
are per batch; `seconds/query` is CPU time normalized per query. Evaluation,
containment, and match counts are also normalized per query. Generation, index
setup, and correctness comparisons are excluded from query timing; teardown
is excluded from build timing. Inputs use seeds 42/1337, and clustered points
use sigma 80 with centers at (+/-600,+/-600), clipped to root bounds.

The Release build and all 45 tests passed. The full matrix ran with 0.02s minimum
time and three repetitions, yielding 324 measured runs and 108 median rows.
The saved JSON reported no oracle errors; post-run checks confirmed equal match
counts across backends, exact brute-force scan counts, and consistent per-query
time normalization. This was a short exploratory warm-cache run on an active
Mac, with CPU-frequency/affinity metadata warnings; it is not a controlled
latency-percentile or million-point study.

The visualizer now offers 100/1,000/10,000/100,000 points using dataset -/+ buttons
or [/] keys. Each change rebuilds both indexes, refreshes batched point/cell
geometry, clamps k, and reruns the current query. Marker size shrinks at larger
sizes. Native UI checks verified keyboard growth through 100k, shrinking to 100,
the + button, preserved query results/counters after rebuild, and final scaled
rendering at 100k. The app was left at 1,000 points in quadtree box mode. Core
search algorithms were unchanged; 3D work has not begun.


## Dimension templates — December 2, 2026

Refactored point representation, distance functions, box helpers, uniform point
generation, SearchStats::evaluate_distance, brute-force queries, and KD-tree
construction/search into dimension-based templates. Existing named-coordinate
2D/3D point initialization is retained via Point<2>/Point<3> specializations.
KDTree remains a 2D alias; KDTree3d uses the same implementation, with all four
query types and shared counters. Generic KD-tree definitions moved to the
included detail/kdtree.tpp; the core source explicitly instantiates 2D and 3D.
A macOS-only MacTypes header formerly present in the old source was removed.
The quadtree and interactive renderer remain 2D.

Debug and Release builds passed, including the existing visualizer and benchmark
compilation. All 54 tests passed in both build configurations, preserving the
45 existing 2D/quadtree tests and adding nine dimensional tests. The nine new
tests also passed with AddressSanitizer and UndefinedBehaviorSanitizer. Coverage
includes named/indexed coordinates, zero initialization, 3D squared/Euclidean
distance, seeded generation, all four queries using z, XYZ tree partitions,
empty/singleton/duplicate inputs, counter reset, invalid z bounds, 3D comparisons
with brute force, and an implicitly instantiated 4D tree. Benchmark timing
results were not recollected for this refactor.


## Shared orthant tree / octree — December 2, 2026

Generalized the quadtree to OrthantTree<N>/OrthantNode<N>, retaining QuadTree and
QuadNode as 2D aliases and adding Octree/OctNode as 3D aliases. Definitions live
in orthant_tree.hpp and detail/orthant_tree.tpp. Compatibility headers forward
to those definitions; none are empty files. The shared implementation uses
2^N children, bitwise midpoint routing, all-axis split/overlap validation, owned
point storage, failure-safe rebuilds, and existing SearchResult/point_checks.

Debug and Release builds and all 62 tests passed. Eight new octree tests cover
all eight midpoint/octant routes, leaf ownership, depth/precision limits,
duplicates, zero-volume bounds, extreme finite coordinates, invalid z inputs,
rebuild behavior, boundary-inclusive queries, z-only pruning, and 1,500 seeded
comparisons against brute force and the 3D KD-tree. All eight octree tests also
passed with AddressSanitizer and UndefinedBehaviorSanitizer. Existing quadtree
and 2D visualizer/benchmark compilation remain compatible. 3D rendering and
additional octree query types were not added during this refactor.


## 3D viewer foundation — December 2, 2026

Added a separate SFML/OpenGL 3D viewer with a seeded uniform cloud, perspective
projection, depth testing, ground grid, bounding cube, and RGB axes. Camera
controls support mouse orbit, wheel/keyboard zoom, arrow rotation, reset, and
automatic orbit. Point-count controls select 100 through 100,000 points.
CMake and VS Code include a separate 3D target and launch configuration.
No spatial-search algorithms were changed in this milestone.

The macOS Debug build and all 66 tests passed, including four camera tests for
reset, orbit wrapping/pitch limits, zoom direction/limits, and nonfinite input.
The native 3D executable completed its 60-frame smoke test with no reported
OpenGL drawing errors. Desktop automation failed to connect, so screenshot and
interactive mouse verification remain unconfirmed. Linux/Windows runtime
behavior has not been checked locally.
