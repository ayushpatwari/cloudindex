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
