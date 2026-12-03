param(
    [string]$WinShunRoot = "",
    [switch]$Restart,
    [switch]$SkipBuild
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$manifest = Get-Content -LiteralPath (Join-Path $root "package\plugin.json") -Raw -Encoding utf8 | ConvertFrom-Json
$pluginId = $manifest.id

if (-not $WinShunRoot) {
    $running = Get-Process -Name WinShun -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($running -and $running.Path) {
        $WinShunRoot = Split-Path -Parent $running.Path
    }
    else {
        $candidates = @(
            (Join-Path $env:LOCALAPPDATA "Programs\WinShun"),
            (Join-Path $env:LOCALAPPDATA "WinShun"),
            "E:\Scoop\apps\winshun\current"
        )
        foreach ($candidate in $candidates) {
            if (Test-Path (Join-Path $candidate "WinShun.exe")) {
                $WinShunRoot = $candidate
                break
            }
        }
    }
}

if (-not $WinShunRoot -or -not (Test-Path (Join-Path $WinShunRoot "WinShun.exe"))) {
    throw "没有找到 Win顺。请用 -WinShunRoot 指定安装目录。"
}

if (-not $SkipBuild) {
    & (Join-Path $PSScriptRoot "package.ps1")
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

$stage = Join-Path $root "dist\$pluginId"
if (-not (Test-Path (Join-Path $stage "awake.exe"))) {
    throw "没有找到打包产物：$stage"
}

# 便携配置的插件目录在安装目录的 data 下；普通安装用用户目录。
$pluginsDir = Join-Path $WinShunRoot "data\plugins"
if (-not (Test-Path (Join-Path $WinShunRoot "data"))) {
    $pluginsDir = Join-Path $env:LOCALAPPDATA "WinShun\plugins"
}

$target = Join-Path $pluginsDir $pluginId
New-Item -ItemType Directory -Force $target | Out-Null
Copy-Item (Join-Path $stage "*") $target -Force

Write-Host "已复制到：$target"

if ($Restart) {
    $process = Get-Process -Name WinShun -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($process) {
        Write-Host "正在停止 Win顺（PID $($process.Id)）…"
        $process.CloseMainWindow() | Out-Null
        if (-not $process.WaitForExit(5000)) {
            Stop-Process -Id $process.Id -Force
            $process.WaitForExit(5000) | Out-Null
        }
    }
    Start-Process (Join-Path $WinShunRoot "WinShun.exe")
    Write-Host "已重新启动 Win顺。"
}

Write-Host ""
Write-Host "下一步：打开 Win顺 的“设置 → 插件”，找到“保持唤醒”，打开开关并确认三个权限；"
Write-Host "然后输入 awake 检查状态、预设和停止。开发者模式的“消息记录”能看到完整往返。"
