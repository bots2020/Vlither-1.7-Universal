param(
    [string]$Premake = 'premake5.exe',
    [string]$MsysRoot = 'C:\msys64'
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
Push-Location $root
try {
    foreach ($arch in @('x64', 'x86')) {
        & "$root\scripts\build_directx11.ps1" -Arch $arch -Premake $Premake -MsysRoot $MsysRoot
    }
    foreach ($arch in @('x64', 'x86')) {
        & "$root\scripts\build_vulkan.ps1" -Arch $arch -Premake $Premake -MsysRoot $MsysRoot
    }
    & python "$root\launcher\scripts\package_clients.py"
    if ($LASTEXITCODE -ne 0) { throw 'Falha ao empacotar clientes' }
    & python "$root\launcher\scripts\test_packages.py"
    if ($LASTEXITCODE -ne 0) { throw 'Falha ao verificar pacotes' }
} finally { Pop-Location }
