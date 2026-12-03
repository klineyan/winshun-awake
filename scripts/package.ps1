param(
    [ValidateSet("Release", "Debug")]
    [string]$Configuration = "Release"
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$buildPath = Join-Path $root "build"
$packagePath = Join-Path $root "package"
$distPath = Join-Path $root "dist"

& (Join-Path $PSScriptRoot "build.ps1") -Configuration $Configuration
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$exe = Join-Path $buildPath "awake.exe"
if (-not (Test-Path $exe)) {
    throw "没有找到编译产物：$exe"
}

$manifest = Get-Content -LiteralPath (Join-Path $packagePath "plugin.json") -Raw -Encoding utf8 | ConvertFrom-Json
$pluginId = $manifest.id
$version = $manifest.version

$stage = Join-Path $distPath $pluginId
if (Test-Path $stage) {
    Remove-Item -LiteralPath $stage -Recurse -Force
}
New-Item -ItemType Directory -Force $stage | Out-Null

Copy-Item (Join-Path $packagePath "plugin.json") $stage
Copy-Item $exe $stage
Copy-Item (Join-Path $root "README.md") $stage
Copy-Item (Join-Path $root "LICENSE") $stage
Copy-Item (Join-Path $root "THIRD_PARTY_NOTICES.md") $stage
Copy-Item (Join-Path $root "third_party\winshun\UPSTREAM.md") (Join-Path $stage "SDK-UPSTREAM.md")
Copy-Item (Join-Path $root "third_party\winshun\LICENSE") (Join-Path $stage "SDK-LICENSE")

$archive = Join-Path $distPath "$pluginId-$version.wsplugin"
if (Test-Path $archive) {
    Remove-Item -Force $archive
}
Compress-Archive -Path (Join-Path $stage "*") -DestinationPath $archive

Write-Host "已生成：$stage"
Write-Host "已生成：$archive"
