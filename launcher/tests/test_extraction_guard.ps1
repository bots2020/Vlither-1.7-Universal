param([string]$MsysRoot='C:\msys64')
$ErrorActionPreference='Stop'
$root=Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$env:Path="$MsysRoot\mingw32\bin;$MsysRoot\usr\bin;$env:Path"
$base=Join-Path ([IO.Path]::GetTempPath()) ('vlither-guard-test-'+[guid]::NewGuid().ToString('N'))
$good=Join-Path $base 'normal'
$outside=Join-Path $base 'outside'
$link=Join-Path $base 'junction'
New-Item -ItemType Directory -Force -Path $good,$outside | Out-Null
$exe=Join-Path $base 'guard-test.exe'
& g++ -std=c++11 -municode -static (Join-Path $root 'launcher\tests\extraction_guard_test.cpp') -ladvapi32 -o $exe
if($LASTEXITCODE -ne 0){throw 'Compilation failed'}
& $exe $good
if($LASTEXITCODE -ne 0){throw 'Normal directory or temporary file test failed'}
New-Item -ItemType Junction -Path $link -Target $outside | Out-Null
& $exe $link
if($LASTEXITCODE -ne 2){throw 'Existing junction was not rejected'}
$first=Start-Process -FilePath $exe -ArgumentList ('"'+$good+'"'), 'hold' -PassThru -WindowStyle Hidden
Start-Sleep -Milliseconds 600
$watch=[Diagnostics.Stopwatch]::StartNew()
& $exe $good
$second=$LASTEXITCODE
$watch.Stop()
$first.WaitForExit()
if($first.ExitCode -ne 0 -or $second -ne 0 -or $watch.ElapsedMilliseconds -lt 1500){throw 'Concurrent extractors were not serialized'}
Write-Host "Tests passed; second process waited $($watch.ElapsedMilliseconds) ms. Test files: $base"
Write-Host 'NOTE: this does not prove safety against a hostile concurrent directory rename.'
