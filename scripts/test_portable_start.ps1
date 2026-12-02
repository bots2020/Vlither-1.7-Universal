param(
    [Parameter(Mandatory=$true)][string]$Package,
    [Parameter(Mandatory=$true)][string]$Executable
)
$ErrorActionPreference = 'Stop'
$source = (Resolve-Path -LiteralPath $Package).Path
$unicode = [string]::Concat([char]0x00E1, ' ', [char]0x6F22)
$root = Join-Path ([IO.Path]::GetTempPath()) ('Vlither teste ' + $unicode + ' ' + [Guid]::NewGuid().ToString('N'))
$copy = Join-Path $root 'pacote independente'
$other = Join-Path $root 'outro diretorio de trabalho'
New-Item -ItemType Directory -Path $root, $other | Out-Null
Copy-Item -LiteralPath $source -Destination $copy -Recurse
$exe = Join-Path $copy $Executable
if (!(Test-Path -LiteralPath $exe)) { throw "Executável ausente: $exe" }
$process = Start-Process -FilePath $exe -WorkingDirectory $other -PassThru
try {
    $deadline = [DateTime]::UtcNow.AddSeconds(25)
    do {
        Start-Sleep -Milliseconds 250
        $process.Refresh()
        if ($process.HasExited) { throw "Encerrou antes da janela: código $($process.ExitCode)" }
    } while ($process.MainWindowHandle -eq 0 -and [DateTime]::UtcNow -lt $deadline)
    if ($process.MainWindowHandle -eq 0) { throw 'Nenhuma janela encontrada em 25 segundos' }
    Start-Sleep -Seconds 3
    $process.Refresh()
    if ($process.HasExited) { throw "Encerrou após abrir janela: código $($process.ExitCode)" }
    Write-Host "Janela aberta: $($process.MainWindowTitle), PID $($process.Id), pacote: $copy"
    if (!$process.CloseMainWindow()) { throw 'Não foi possível enviar fechamento à janela' }
    if (!$process.WaitForExit(10000)) { throw 'Não encerrou após solicitação de fechamento' }
    Write-Host "Encerramento: $($process.ExitCode)"
    if ($process.ExitCode -ne 0) { throw 'Código de saída diferente de zero' }
} finally {
    $process.Refresh()
    if (!$process.HasExited) { Stop-Process -Id $process.Id -Force }
    Write-Host "Cópia de teste preservada: $root"
}
