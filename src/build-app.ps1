<#
.SYNOPSIS
  Build outputs/super.exe (Windows, MSVC). MVP form of g4exlike's build-app.ps1 (docs/detail-build-test.md section 3.2):
  no object cache, no build slots, no precompiled header; every run compiles everything (GitHub Actions starts clean).
  All units: /utf-8 /MT /O2 /W3 /WX /fp:precise /DIMGUI_USE_WCHAR32. Prints "build-app: exit 0, warnings 0" on success.
#>
$ErrorActionPreference = 'Stop'
$src = $PSScriptRoot
$repo = Split-Path $src -Parent
$outputs = Join-Path $repo 'outputs'
$work = Join-Path $repo 'work/app'
New-Item -ItemType Directory -Force $outputs, $work | Out-Null

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vsPath = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vsPath) { throw 'build-app: Visual Studio with the C++ tools was not found.' }
$vcvars = Join-Path $vsPath 'VC\Auxiliary\Build\vcvars64.bat'

$vendorSources = @(
    'vendor/imgui/imgui.cpp', 'vendor/imgui/imgui_draw.cpp', 'vendor/imgui/imgui_tables.cpp', 'vendor/imgui/imgui_widgets.cpp',
    'vendor/imgui/backends/imgui_impl_win32.cpp', 'vendor/imgui/backends/imgui_impl_dx11.cpp',
    'vendor/implot/implot.cpp', 'vendor/implot/implot_items.cpp',
    'vendor/directxtk/Src/ScreenGrab.cpp', 'vendor/directxtk/Src/WICTextureLoader.cpp', 'vendor/directxtk/Src/SimpleMath.cpp')
$layers = 'platform', 'core', 'ontology', 'model', 'world', 'observe', 'belief', 'books', 'sim', 'ui', 'headless'
$gameSources = @(foreach ($l in $layers) {
    $dir = Join-Path $src $l
    if (Test-Path $dir) { Get-ChildItem $dir -Filter *.cpp | Sort-Object Name | ForEach-Object { "$l/$($_.Name)" } }
})
$names = @($gameSources + $vendorSources | ForEach-Object { [IO.Path]::GetFileNameWithoutExtension($_) })
if (@($names | Sort-Object -Unique).Count -ne $names.Count) { throw 'build-app: translation unit base names must be unique.' }

$includes = '/I. /Ivendor\imgui /Ivendor\implot /Ivendor\directxtk\Inc /Ivendor\directxtk\Src'
$common = '/nologo /c /std:c++17 /EHsc /utf-8 /MT /O2 /W3 /WX /fp:precise /DUNICODE /D_UNICODE /DNDEBUG /DIMGUI_USE_WCHAR32'
$libs = 'd3d11.lib d3dcompiler.lib windowscodecs.lib ole32.lib shell32.lib user32.lib gdi32.lib dwmapi.lib imm32.lib dbghelp.lib delayimp.lib'
$delay = '/DELAYLOAD:d3d11.dll /DELAYLOAD:d3dcompiler_47.dll'
$obj = Join-Path $work 'obj'
Remove-Item -Recurse -Force $obj -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force $obj | Out-Null

$utf8 = New-Object Text.UTF8Encoding($false)
$clRsp = Join-Path $work 'cl.rsp'
[IO.File]::WriteAllLines($clRsp, @($vendorSources + $gameSources), $utf8)
$linkRsp = Join-Path $work 'link.rsp'
[IO.File]::WriteAllLines($linkRsp, @($names | ForEach-Object { "`"$(Join-Path $obj ($_ + '.obj'))`"" }), $utf8)
$cmd = Join-Path $work 'build.cmd'
$lines = @('@echo off', "call `"$vcvars`" >nul", "cd /d `"$src`"",
    "cl $common /MP $includes /Fo`"$obj\\`" @`"$clRsp`" || exit /b 1",
    "link /nologo /WX /OUT:`"$outputs\super.exe`" /MAP:`"$work\super.map`" /SUBSYSTEM:WINDOWS @`"$linkRsp`" $libs $delay || exit /b 1")
[IO.File]::WriteAllLines($cmd, $lines, $utf8)
Write-Output "build-app: $($vendorSources.Count) vendor and $($gameSources.Count) game units."
$output = & cmd.exe /d /c "`"$cmd`""
$code = $LASTEXITCODE
$output | ForEach-Object { Write-Output $_ }
$warnings = @($output | Where-Object { $_ -match ' warning [A-Z]+\d+' }).Count
if ($code -ne 0) { Write-Output "build-app: exit $code, warnings $warnings"; exit $code }

$assetsOut = Join-Path $outputs 'assets'
New-Item -ItemType Directory -Force $assetsOut | Out-Null
$assetsIn = Join-Path $repo 'assets'
if (Test-Path $assetsIn) { Get-ChildItem $assetsIn -Filter *.json | Copy-Item -Destination $assetsOut -Force }
Write-Output "build-app: exit 0, warnings $warnings"
