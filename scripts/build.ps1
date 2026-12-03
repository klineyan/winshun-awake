param(
    [ValidateSet("Release", "Debug")]
    [string]$Configuration = "Release",
    [string]$Generator = "",
    [string]$BuildDir = "build",
    [switch]$SkipTests
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$buildPath = Join-Path $root $BuildDir

if (-not $Generator) {
    if (Get-Command mingw32-make -ErrorAction SilentlyContinue) {
        $Generator = "MinGW Makefiles"
    }
    elseif (Get-Command ninja -ErrorAction SilentlyContinue) {
        $Generator = "Ninja"
    }
}

$cmakeArgs = @("-S", $root, "-B", $buildPath)
if ($Generator) {
    $cmakeArgs += @("-G", $Generator)
}
if ($Generator -notmatch "Visual Studio|Xcode") {
    $cmakeArgs += "-DCMAKE_BUILD_TYPE=$Configuration"
}

& cmake @cmakeArgs
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

& cmake --build $buildPath --config $Configuration --parallel
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

if (-not $SkipTests) {
    & ctest --test-dir $buildPath -C $Configuration --output-on-failure
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}
