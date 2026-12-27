# 打包 Windows 发布版（含 Qt 依赖）、调试版和 PDB 调试符号。
# 用法：package-windows.ps1 -ReleaseDir <目录> -DebugDir <目录> -OutDir <目录> -Name <名称>
param(
    [Parameter(Mandatory = $true)][string]$ReleaseDir,
    [Parameter(Mandatory = $true)][string]$DebugDir,
    [Parameter(Mandatory = $true)][string]$OutDir,
    [Parameter(Mandatory = $true)][string]$Name
)

$ErrorActionPreference = 'Stop'
$repoRoot = Split-Path -Parent $PSScriptRoot
$apps = @('latex2html-widgets', 'latex2html-quick')
$stageRoot = Join-Path $OutDir '.stage-windows'

$windeployqt = Join-Path $env:QT_ROOT_DIR 'bin\windeployqt.exe'
if (-not (Test-Path -LiteralPath $windeployqt)) {
    $cmd = Get-Command windeployqt.exe -ErrorAction SilentlyContinue
    if ($cmd) { $windeployqt = $cmd.Source } else { throw "找不到 windeployqt，请确认 QT_ROOT_DIR" }
}

foreach ($app in $apps) {
    foreach ($dir in @($ReleaseDir, $DebugDir)) {
        $exe = Join-Path $dir "$app.exe"
        if (-not (Test-Path -LiteralPath $exe)) { throw "缺少可执行文件：$exe" }
    }
}

New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
if (Test-Path -LiteralPath $stageRoot) { Remove-Item -Recurse -Force -LiteralPath $stageRoot }
$releaseStage = Join-Path $stageRoot 'release'
$debugStage = Join-Path $stageRoot 'debug'
$symbolStage = Join-Path $stageRoot 'symbols'
New-Item -ItemType Directory -Force -Path $releaseStage, $debugStage, $symbolStage | Out-Null

function Copy-Docs([string]$target) {
    Copy-Item -LiteralPath (Join-Path $repoRoot 'LICENSE') -Destination $target
    Copy-Item -LiteralPath (Join-Path $repoRoot 'THIRD_PARTY_NOTICES.md') -Destination $target
    Copy-Item -LiteralPath (Join-Path $repoRoot 'README.md') -Destination $target
    Copy-Item -LiteralPath (Join-Path $repoRoot 'LICENSES') -Destination $target -Recurse
    $buildTime = (Get-Date).ToUniversalTime().ToString('yyyy-MM-ddTHH:mm:ssZ')
    $lines = @(
        '程序：latex2html（QtWidgets 版与 QtQuick 版）'
        "名称：$Name"
        '架构：windows-x64'
        '构建类型：见文件名后缀'
    )
    if ($env:TAG) { $lines += "标签：$($env:TAG)" }
    if ($env:GIT_SHA) { $lines += "提交：$($env:GIT_SHA)" }
    $lines += "构建时间（UTC）：$buildTime"
    $lines += '源码：https://github.com/Cream-CN/latex2html'
    $lines += ''
    $lines += '本包按 GPL-3.0-only 分发，完整源码见上述地址对应标签。'
    $lines += '发布版与调试版包含 windeployqt 收集的 Qt 运行时；系统需装有 Microsoft Visual C++ 运行库。'
    $lines += '运行时还需要 pandoc；公式 SVG 由包内 MathJax 生成。'
    Set-Content -LiteralPath (Join-Path $target 'BUILD_INFO.txt') -Value $lines -Encoding UTF8
}

foreach ($app in $apps) {
    Copy-Item -LiteralPath (Join-Path $ReleaseDir "$app.exe") -Destination $releaseStage
    & $windeployqt --release --no-translations --no-system-d3d-compiler --no-opengl-sw (Join-Path $releaseStage "$app.exe") | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "windeployqt 处理 $app 失败" }
}
Copy-Docs $releaseStage

foreach ($app in $apps) {
    Copy-Item -LiteralPath (Join-Path $DebugDir "$app.exe") -Destination $debugStage
    & $windeployqt --debug --no-translations --no-system-d3d-compiler --no-opengl-sw (Join-Path $debugStage "$app.exe") | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "windeployqt（调试）处理 $app 失败" }
    $pdb = Join-Path $DebugDir "$app.pdb"
    if (Test-Path -LiteralPath $pdb) { Copy-Item -LiteralPath $pdb -Destination $symbolStage }
}
Copy-Docs $debugStage

if (-not (Get-ChildItem -LiteralPath $symbolStage)) {
    Set-Content -LiteralPath (Join-Path $symbolStage 'README.txt') -Value '本次构建未生成 PDB。请在 CMake 配置时给 Release/Debug 加上 /Zi 与 /DEBUG 链接选项。' -Encoding UTF8
}

Add-Type -AssemblyName System.IO.Compression.FileSystem
function New-Zip([string]$sourceDir, [string]$zipPath) {
    if (Test-Path -LiteralPath $zipPath) { Remove-Item -Force -LiteralPath $zipPath }
    [System.IO.Compression.ZipFile]::CreateFromDirectory($sourceDir, $zipPath)
}
New-Zip $releaseStage (Join-Path $OutDir "$Name-release.zip")
New-Zip $debugStage (Join-Path $OutDir "$Name-debug.zip")
New-Zip $symbolStage (Join-Path $OutDir "$Name-symbols.zip")

Remove-Item -Recurse -Force -LiteralPath $stageRoot

$lines = foreach ($suffix in @('release', 'debug', 'symbols')) {
    $file = Join-Path $OutDir "$Name-$suffix.zip"
    $hash = (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash.ToLower()
    "$hash  $Name-$suffix.zip"
}
Add-Content -LiteralPath (Join-Path $OutDir 'SHA256SUMS') -Value $lines

Get-ChildItem -LiteralPath $OutDir -Filter "$Name-*.zip" | ForEach-Object {
    Write-Output ("  {0}  {1:N1} MB" -f $_.Name, ($_.Length / 1MB))
}