# Copies this fork's build (build\deploy-x64-release, from gpuvm\build.cmd Release) into GpuVM's repo
# (..\gpu-vm\viewer, git-ignored there), with Moonlight.exe as GpuVMViewer.exe and VERSION (upstream tag + this fork's commit).
param([string]$GpuVM = (Join-Path $PSScriptRoot '..\..\gpu-vm'))
$ErrorActionPreference = 'Stop'
$root = Resolve-Path (Join-Path $PSScriptRoot '..')
$deploy = Join-Path $root 'build\deploy-x64-release'
if (-not (Test-Path (Join-Path $deploy 'Moonlight.exe'))) { throw "No build in $deploy; run gpuvm\build.cmd Release first." }
$out = Join-Path (Resolve-Path $GpuVM) 'viewer'
if (Test-Path $out) { Remove-Item $out -Recurse -Force }
Copy-Item $deploy $out -Recurse
Rename-Item (Join-Path $out 'Moonlight.exe') 'GpuVMViewer.exe'
$commit = (git -C $root rev-parse --short HEAD).Trim()
$dirty = if (git -C $root status --porcelain -- app) { '-dirty' } else { '' }
$tag = (git -C $root describe --tags --abbrev=0).Trim()
Set-Content (Join-Path $out 'VERSION') "$tag+gpuvm.$commit$dirty" -Encoding ASCII
'{0}  GpuVMViewer.exe  {1}' -f (Get-FileHash (Join-Path $out 'GpuVMViewer.exe')).Hash.Substring(0, 12), (Get-Content (Join-Path $out 'VERSION'))
