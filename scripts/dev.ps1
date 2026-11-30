param(
    [ValidateSet('configure','build','test','run','window-smoke','benchmark')]
    [string]$Action = 'build',
    [ValidateSet('debug','release','headless')][string]$Configuration = 'debug'
)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$env:PATH = "C:\msys64\ucrt64\bin;$env:PATH"
$cmake = Join-Path $root '.tools/cmake/bin/cmake.exe'
$ctest = Join-Path $root '.tools/cmake/bin/ctest.exe'
if (!(Test-Path $cmake)) { $cmake = 'cmake'; $ctest = 'ctest' }
Push-Location $root
try {
    switch ($Action) {
        configure { & $cmake --preset "windows-$Configuration" }
        build { & $cmake --build --preset "windows-$Configuration" --parallel 4 }
        test { & $ctest --preset "windows-$Configuration" --output-on-failure }
        run { & "./build/$Configuration/bin/cloudindex_visualizer.exe" }
        window-smoke { & "./build/$Configuration/bin/cloudindex_visualizer.exe" --smoke-test }
        benchmark { & "./build/$Configuration/bin/cloudindex_benchmarks.exe" --benchmark_min_time=0.01s }
    }
    if ($LASTEXITCODE -ne 0) { throw "Command failed with exit code $LASTEXITCODE" }
} finally { Pop-Location }
