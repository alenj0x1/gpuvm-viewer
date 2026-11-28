# Copies this fork's build (build\deploy-x64-release, from gpuvm\build.cmd Release) into GpuVM's repo
# (..\gpu-vm\viewer, git-ignored there), with Moonlight.exe as GpuVMViewer.exe and VERSION (upstream tag + this fork's
# commit), and pins it in GpuVM's streaming\forks.json (version and SHA-256), which GpuVM's build checks.
param([string]$GpuVM = (Join-Path $PSScriptRoot '..\..\gpu-vm'))
$ErrorActionPreference = 'Stop'
$root = Resolve-Path (Join-Path $PSScriptRoot '..')
$deploy = Join-Path $root 'build\deploy-x64-release'
if (-not (Test-Path (Join-Path $deploy 'Moonlight.exe'))) { throw "No build in $deploy; run gpuvm\build.cmd Release first." }
$GpuVM = Resolve-Path $GpuVM
$out = Join-Path $GpuVM 'viewer'
if (Test-Path $out) { Remove-Item $out -Recurse -Force }
Copy-Item $deploy $out -Recurse
Rename-Item (Join-Path $out 'Moonlight.exe') 'GpuVMViewer.exe'
$commit = (git -C $root rev-parse --short HEAD).Trim()
$dirty = if (git -C $root status --porcelain -- app) { '-dirty' } else { '' }
$tag = (git -C $root describe --tags --abbrev=0).Trim()
$version = "$tag+gpuvm.$commit$dirty"
Set-Content (Join-Path $out 'VERSION') $version -Encoding ASCII
$hash = (Get-FileHash (Join-Path $out 'GpuVMViewer.exe') -Algorithm SHA256).Hash.ToLower()

$record = Join-Path $GpuVM 'streaming\forks.json'
$text = [IO.File]::ReadAllText($record)
$pattern = '(?s)("viewer"\s*:\s*\{.*?"version"\s*:\s*")[^"]*(".*?"GpuVMViewer\.exe"\s*:\s*")[0-9a-fA-F]*(")'
if ($text -notmatch $pattern) { throw "$record has no viewer entry with a version and GpuVMViewer.exe's SHA-256." }
$text = [regex]::Replace($text, $pattern, { param($m) $m.Groups[1].Value + $version + $m.Groups[2].Value + $hash + $m.Groups[3].Value })
[IO.File]::WriteAllText($record, $text, (New-Object Text.UTF8Encoding $false))
'{0}  GpuVMViewer.exe  {1}' -f $hash.Substring(0, 12), $version
