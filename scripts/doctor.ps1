#Requires -Version 7.0
param([switch]$SmokeTest)
$ErrorActionPreference = 'Stop'
if (-not $IsWindows -or [Runtime.InteropServices.RuntimeInformation]::OSArchitecture -ne 'X64') {
    throw 'This preview requires Windows x64. Linux, WSL and macOS are not native targets.'
}
if (-not [Environment]::UserInteractive) { throw 'Run from an interactive Windows desktop.' }
foreach ($tool in 'gcc','g++','cmake','ninja') {
    $exe = Get-Command $tool -CommandType Application -ErrorAction Stop | Select-Object -First 1
    $version = & $exe.Source --version | Select-Object -First 1
    Write-Host "$version : $($exe.Source)"
    if ($tool -eq 'cmake' -and ($version -notmatch 'version (\d+\.\d+)' -or [version]$Matches[1] -lt [version]'3.25')) {
        throw 'CMake 3.25 or newer required.'
    }
    if ($tool -in 'gcc','g++') {
        $target = & $exe.Source -dumpmachine
        if ($target -notmatch '^x86_64-.*mingw') { throw "$tool targets $target; expected MinGW-w64 x64." }
    }
}
foreach ($dll in 'd3d11.dll','d3dcompiler_47.dll','dxgi.dll') {
    if (-not (Test-Path (Join-Path ([Environment]::SystemDirectory) $dll))) { throw "Missing Windows component: $dll" }
}
Write-Host 'Basic checks passed. Only -SmokeTest exercises the window, rendering and touch.'
if ($SmokeTest) {
    $root = Split-Path -Parent $PSScriptRoot
    $output = Join-Path $root ('build/smoke-' + [guid]::NewGuid() + '.png')
    $before = $output -replace '\.png$', '-before.png'
    & (Join-Path $PSScriptRoot 'capture.ps1') -Demo -Width 480 -Height 272 -Actions @('shot before','tap 240,136') -SettleMs 400 -Output $output
    if ($LASTEXITCODE -ne 0 -or !(Test-Path $output) -or !(Test-Path $before)) { throw 'Capture failed. Check the LVGL cache and build logs.' }
    if ((Get-FileHash $before).Hash -eq (Get-FileHash $output).Hash) { throw 'The tap produced no visible change.' }
    Write-Host 'Frames differ. Check for blue Tap to toggle -> red Preview active.'
}
