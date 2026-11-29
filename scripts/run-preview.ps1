<#
.SYNOPSIS
  Draw one scene offscreen (outputs/super.exe --capture-ui <Name>) and print EXIT=<code> and the PNGs (AGENTS.md section 2).
  0: drawn and the scene's check passed, 12: the check failed (PNG written), 2: no executable or an unknown scene, 124: timed out.
#>
param([Parameter(Mandatory = $true)][string]$Name, [int]$TimeoutSeconds = 300)
$repo = (git -C $PSScriptRoot rev-parse --show-toplevel).Trim()
$exe = Join-Path $repo 'outputs/super.exe'
if (-not (Test-Path $exe)) { Write-Output 'preview: outputs/super.exe is missing (run src/build-app.ps1)'; Write-Output 'EXIT=2'; exit 2 }
$out = Join-Path $repo "work/preview/$Name"
New-Item -ItemType Directory -Force $out | Out-Null
Get-ChildItem $out -File -ErrorAction SilentlyContinue | Remove-Item -Force
$psi = New-Object Diagnostics.ProcessStartInfo
$psi.FileName = $exe
$psi.Arguments = "--capture-ui $Name --out `"$out`""
$psi.WorkingDirectory = $out
$psi.UseShellExecute = $false
$psi.RedirectStandardOutput = $true
$p = [Diagnostics.Process]::Start($psi)
$text = $p.StandardOutput.ReadToEndAsync()
if (-not $p.WaitForExit($TimeoutSeconds * 1000)) { $p.Kill(); Write-Output 'EXIT=124'; exit 124 }
$text.Result -split "`r?`n" | Where-Object { $_ } | ForEach-Object { Write-Output $_ }
$code = $p.ExitCode
Write-Output "EXIT=$code"
Get-ChildItem $out -Filter *.png | ForEach-Object { Write-Output "PNG $($_.FullName)" }
exit $code
