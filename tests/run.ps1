<#
.SYNOPSIS
  Build and run the logic tests on Windows (MSVC). MVP form of g4exlike's tests/run.ps1 (docs/detail-build-test.md section 3.3):
  one process, no cache. The same tests run on Linux with scripts/test-linux.sh.
.PARAMETER Filter
  A doctest test-case filter (wildcards, comma-separated). Fails when nothing matches.
#>
param([string]$Filter = '')
$ErrorActionPreference = 'Stop'
$repo = Split-Path $PSScriptRoot -Parent
$src = Join-Path $repo 'src'
$work = Join-Path $repo 'work/tests'
New-Item -ItemType Directory -Force $work | Out-Null

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vsPath = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$vcvars = Join-Path $vsPath 'VC\Auxiliary\Build\vcvars64.bat'

# The logic layers (AGENTS.md section 2) and the tests. No drawing file, no vendor .cpp.
$layers = 'core', 'ontology', 'model', 'world', 'observe', 'belief', 'books', 'sim', 'headless'
$units = @(foreach ($l in $layers) {
    $dir = Join-Path $src $l
    if (Test-Path $dir) { Get-ChildItem $dir -Filter *.cpp | Sort-Object Name | ForEach-Object { $_.FullName } }
}) + @(Get-ChildItem (Join-Path $repo 'tests') -Filter *.cpp | Sort-Object Name | ForEach-Object { $_.FullName })
$names = @($units | ForEach-Object { [IO.Path]::GetFileNameWithoutExtension($_) })
if (@($names | Sort-Object -Unique).Count -ne $names.Count) { throw 'run: translation unit base names must be unique.' }

$obj = Join-Path $work 'obj'
Remove-Item -Recurse -Force $obj -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force $obj | Out-Null
$exe = Join-Path $work 'super-tests.exe'
$repoForward = $repo -replace '\\', '/'
$utf8 = New-Object Text.UTF8Encoding($false)
$rsp = Join-Path $work 'cl.rsp'
[IO.File]::WriteAllLines($rsp, @($units | ForEach-Object { "`"$_`"" }), $utf8)
$cmd = Join-Path $work 'build.cmd'
$opts = "/nologo /std:c++17 /EHsc /MT /utf-8 /W3 /WX /fp:precise /DUNICODE /D_UNICODE /I`"$src`" /I`"$repo\tests`" /I`"$src\vendor`" /DSUPER_REPO_DIR=\`"$repoForward\`""
$lines = @('@echo off', "call `"$vcvars`" >nul", "cd /d `"$work`"", "cl $opts /MP /Fo`"$obj\\`" /Fe`"$exe`" @`"$rsp`" || exit /b 1")
[IO.File]::WriteAllLines($cmd, $lines, $utf8)
$output = & cmd.exe /d /c "`"$cmd`""
$code = $LASTEXITCODE
$output | Where-Object { $_ -match 'error|warning' } | ForEach-Object { Write-Output $_ }
if ($code -ne 0) { Write-Output "run: build failed ($code)"; exit $code }

$testArgs = @('-ns')
if ($Filter) {
    $listed = & $exe -ltc "-tc=$Filter" | Where-Object { $_ -and $_ -notmatch '^\[doctest\]|^=+$' }
    if (@($listed).Count -eq 0) { Write-Output "run: no test case matches '$Filter'"; exit 1 }
    $testArgs += "-tc=$Filter"
}
& $exe @testArgs
$code = $LASTEXITCODE
Write-Output "run: exit $code"
exit $code
