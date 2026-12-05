param([string]$MsysRoot='C:\msys64', [string]$Premake='premake5.exe', [switch]$SkipClientBuild)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$env:Path="$MsysRoot\mingw32\bin;$MsysRoot\mingw64\bin;$MsysRoot\usr\bin;$env:Path"
Push-Location $root
try {
    # Avoid silently packaging stale official clients in a normal release build.
    if (-not $SkipClientBuild) {
        & "$root\launcher\scripts\build_clients.ps1" -Premake $Premake -MsysRoot $MsysRoot
    }
    & python launcher/scripts/package_clients.py
    if($LASTEXITCODE -ne 0){throw 'Erro ao criar pacotes'}
    & python launcher/scripts/test_packages.py
    if($LASTEXITCODE -ne 0){throw 'Erro ao verificar pacotes'}
    & python launcher/scripts/generate_resources.py
    if($LASTEXITCODE -ne 0){throw 'Erro ao gerar recursos'}
    New-Item -ItemType Directory -Force dist,build/launcher | Out-Null
    & "$MsysRoot\mingw64\bin\g++.exe" -std=c++11 -O2 -static -mwindows -idirafter "$MsysRoot\mingw32\include" launcher/src/probe_helper.cpp launcher/src/graphics_probe.cpp -luuid -o build/launcher/probe64.exe
    if($LASTEXITCODE -ne 0){throw 'Erro ao compilar detector x64'}
    Add-Content launcher/resources/payloads.rc '105 RCDATA "build/launcher/probe64.exe"'
    & windres launcher/resources/payloads.rc -O coff -o build/launcher/payloads.o
    if($LASTEXITCODE -ne 0){throw 'Erro ao incorporar recursos'}
    & g++ -std=c++11 -O2 -static -municode -mwindows -D_WIN32_WINNT=0x0601 launcher/src/main.cpp launcher/src/graphics_probe.cpp build/launcher/payloads.o -lz -lcomctl32 -lshell32 -ladvapi32 -luuid -o dist/Vlither-1.7.exe
    if($LASTEXITCODE -ne 0){throw 'Erro ao compilar launcher'}
    Copy-Item -Force dist/Vlither-1.7.exe (Join-Path $root 'Vlither-1.7.exe')
    $hash=(Get-FileHash -Algorithm SHA256 dist/Vlither-1.7.exe).Hash.ToLowerInvariant()
    [IO.File]::WriteAllText((Join-Path $root 'dist/SHA256SUMS.txt'), "$hash  Vlither-1.7.exe`n")
    Write-Host "SHA-256: $hash"
} finally {Pop-Location}
