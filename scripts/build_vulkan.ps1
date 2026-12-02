param(
    [ValidateSet('x64','x86')][string]$Arch = 'x64',
    [string]$Premake = 'premake5.exe',
    [string]$MsysRoot = 'C:\msys64'
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$toolchain = if ($Arch -eq 'x86') { 'mingw32' } else { 'mingw64' }
$env:Path = "$MsysRoot\$toolchain\bin;$MsysRoot\usr\bin;$env:Path"
if ($Arch -eq 'x86') { Remove-Item Env:VULKAN_SDK -ErrorAction SilentlyContinue }
$makeDir = if ($Arch -eq 'x86') { 'build/vulkan-x86/makefiles' } else { 'build/makefiles' }
$bin = if ($Arch -eq 'x86') { 'build/vulkan-x86/bin' } else { 'build/bin' }
Push-Location $root
try {
    & python scripts/compile_shaders.py
    if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar shaders Vulkan' }
    & $Premake --file=build.lua "--vkarch=$Arch" gmake2
    if ($LASTEXITCODE -ne 0) { throw 'Falha ao gerar makefiles Vulkan' }
    & "$MsysRoot\mingw64\bin\mingw32-make.exe" -C $makeDir config=release -j4
    if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar Vulkan' }
    $dest = Join-Path $root "builds\Vulkan\$Arch"
    New-Item -ItemType Directory -Force -Path $dest | Out-Null
    Copy-Item "$bin/app.exe" (Join-Path $dest "Vlither-1.7-Vulkan-$Arch.exe") -Force
    Copy-Item "$bin/app", "$bin/ignite" $dest -Recurse -Force
    Copy-Item LICENSE $dest -Force
    if ($Arch -eq 'x86') {
        foreach ($dll in @('libstdc++-6.dll', 'libgcc_s_dw2-1.dll', 'libwinpthread-1.dll')) {
            Copy-Item (Join-Path "$MsysRoot\mingw32\bin" $dll) $dest -Force
            Copy-Item (Join-Path "$MsysRoot\mingw32\bin" $dll) $bin -Force
        }
    }
    Write-Host "Release: $dest"
} finally { Pop-Location }
