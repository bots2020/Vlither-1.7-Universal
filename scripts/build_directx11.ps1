param(
    [ValidateSet('x64', 'x86')][string]$Arch = 'x64',
    [string]$Premake = 'premake5.exe',
    [string]$MsysRoot = 'C:\msys64',
    [switch]$RebuildShaders
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$toolchain = if ($Arch -eq 'x86') { 'mingw32' } else { 'mingw64' }
$env:Path = "$MsysRoot\$toolchain\bin;$MsysRoot\mingw64\bin;$MsysRoot\usr\bin;$env:Path"
$make = Join-Path $MsysRoot 'mingw64\bin\mingw32-make.exe'
Push-Location $root
try {
    # The generated header is included in the source distribution. Regenerate
    # after modifying either HLSL source; this requires Python and the Windows SDK fxc.
    if ($RebuildShaders) {
        & python scripts/compile_directx_shaders.py
        if ($LASTEXITCODE -ne 0) { throw 'Offline shader compilation failed' }
    }
    & $Premake --file=build_directx11.lua "--arch=$Arch" gmake2
    if ($LASTEXITCODE -ne 0) { throw 'Premake failed' }
    & $make -C "build/directx11/$Arch/makefiles" config=release -j4
    if ($LASTEXITCODE -ne 0) { throw 'Direct3D 11 build failed' }
    $folder = if ($Arch -eq 'x86') { 'Vlither DirectX 32 bits' } else { 'Vlither DirectX 64 bits' }
    $dest = Join-Path $root $folder
    New-Item -ItemType Directory -Force -Path (Join-Path $dest 'app'), (Join-Path $dest 'ignite') | Out-Null
    Copy-Item -Force "build/directx11/$Arch/bin/release/Vlither-1.7-DirectX11-$Arch.exe" $dest
    Copy-Item -Recurse -Force 'app/res' (Join-Path $dest 'app')
    Copy-Item -Recurse -Force 'ignite/res' (Join-Path $dest 'ignite')
    Copy-Item -Force 'LICENSE' $dest
    Write-Host "Release: $dest"
} finally {
    Pop-Location
}
