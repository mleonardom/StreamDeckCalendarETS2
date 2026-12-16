<#
.SYNOPSIS
  Compila e instala la app StreamDeck para el usuario actual (sin permisos de administrador).

.DESCRIPTION
  - Publica StreamDeck.exe autocontenido (lleva .NET dentro, con sus DLL al lado) en app\publish.
  - Lo copia a %LOCALAPPDATA%\Programs\StreamDeck, cerrando antes la app si estaba abierta.
  - Crea el acceso directo "StreamDeck" en el menu Inicio.
  - Si el arranque con Windows estaba activado (desde otra ruta), lo apunta al exe instalado.
    Con -AutoStart lo activa aunque no lo estuviera.
  - Arranca la app instalada.

  Con -Uninstall cierra la app y quita el exe, el acceso directo y el arranque con Windows.
  La configuracion de la Deck vive en la placa, no en el PC: desinstalar no la toca.

.EXAMPLE
  powershell -ExecutionPolicy Bypass -File app\install.ps1
.EXAMPLE
  powershell -ExecutionPolicy Bypass -File app\install.ps1 -AutoStart
.EXAMPLE
  powershell -ExecutionPolicy Bypass -File app\install.ps1 -Uninstall
#>
param(
    [switch]$AutoStart,
    [switch]$Uninstall
)

$ErrorActionPreference = 'Stop'

$dest     = Join-Path $env:LOCALAPPDATA 'Programs\StreamDeck'
$exe      = Join-Path $dest 'StreamDeck.exe'
$shortcut = Join-Path ([Environment]::GetFolderPath('Programs')) 'StreamDeck.lnk'
$runKey   = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run'
$runName  = 'StreamDeck'
$project  = Join-Path $PSScriptRoot 'StreamDeckApp\StreamDeckApp.csproj'
$publish  = Join-Path $PSScriptRoot 'publish'

function Stop-StreamDeck {
    $procs = Get-Process -Name 'StreamDeck' -ErrorAction SilentlyContinue
    if (-not $procs) { return }
    Write-Host 'Cerrando la app StreamDeck que estaba abierta...'
    foreach ($p in $procs) {
        try { Stop-Process -Id $p.Id -Force -ErrorAction Stop } catch { }
    }
    # Que Windows suelte el exe antes de sobrescribirlo.
    Start-Sleep -Milliseconds 800
}

function Get-RunValue {
    $item = Get-ItemProperty -Path $runKey -Name $runName -ErrorAction SilentlyContinue
    if ($item) { return $item.$runName }
    return $null
}

if ($Uninstall) {
    Stop-StreamDeck
    if (Test-Path $dest)     { Remove-Item -Recurse -Force $dest }
    if (Test-Path $shortcut) { Remove-Item -Force $shortcut }
    if (Get-RunValue)        { Remove-ItemProperty -Path $runKey -Name $runName }
    Write-Host 'StreamDeck desinstalada.'
    return
}

if (-not (Get-Command dotnet -ErrorAction SilentlyContinue)) {
    throw 'No encuentro dotnet. Hace falta el SDK de .NET 11 para compilar (Visual Studio 2026 lo trae).'
}

Write-Host 'Compilando (Release, autocontenido)...'
if (Test-Path $publish) { Remove-Item -Recurse -Force $publish }
& dotnet publish $project -c Release -o $publish --nologo -v quiet
if ($LASTEXITCODE -ne 0) { throw "dotnet publish fallo (codigo $LASTEXITCODE)." }

Stop-StreamDeck
# Carpeta limpia: que no queden DLL de una version anterior.
if (Test-Path $dest) { Remove-Item -Recurse -Force $dest }
New-Item -ItemType Directory -Force -Path $dest | Out-Null
Copy-Item -Path (Join-Path $publish '*') -Destination $dest -Recurse -Force
Write-Host "Instalada en $dest"

# Acceso directo en el menu Inicio.
$shell = New-Object -ComObject WScript.Shell
$lnk = $shell.CreateShortcut($shortcut)
$lnk.TargetPath = $exe
$lnk.WorkingDirectory = $dest
$lnk.IconLocation = "$exe,0"
$lnk.Description = 'StreamDeck: app de bandeja y editor de la Deck'
$lnk.Save()
Write-Host 'Acceso directo creado en el menu Inicio.'

# Arranque con Windows: el valor tiene que apuntar al exe instalado, no al de Visual Studio.
$command = '"' + $exe + '" --oculta'
if ($AutoStart -or (Get-RunValue)) {
    Set-ItemProperty -Path $runKey -Name $runName -Value $command
    Write-Host 'Arranque con Windows: activado (apunta a la app instalada).'
} else {
    Write-Host 'Arranque con Windows: desactivado (se activa desde la ventana de la app o con -AutoStart).'
}

Start-Process -FilePath $exe
Write-Host 'Listo: la app esta en marcha en la bandeja.'
