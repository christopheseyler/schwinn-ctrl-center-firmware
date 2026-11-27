# Compile et lance le simulateur d'interface (LVGL sans fenêtre) avec MSVC.
#
#   powershell -ExecutionPolicy Bypass -File tools\ui_sim\run_ui_sim.ps1
#
# Prérequis : Visual Studio Build Tools (C++), et les sources LVGL téléchargées
# par PlatformIO (.pio/libdeps/waveshare35/lvgl : lancer `pio run` une fois).
# LVGL est compilé une seule fois dans une bibliothèque (.pio/ui-sim/lvgl.lib).
# Les captures sont écrites dans docs/ui/.

param([switch]$Rebuild)

$ErrorActionPreference = 'Stop'
$root = Resolve-Path (Join-Path $PSScriptRoot '..\..')
$lvgl = Join-Path $root '.pio\libdeps\waveshare35\lvgl'
$out = Join-Path $root '.pio\ui-sim'
$shots = Join-Path $root 'docs\ui'
if (-not (Test-Path (Join-Path $lvgl 'lvgl.h'))) { throw 'Sources LVGL absentes : lancer pio run une fois.' }
New-Item -ItemType Directory -Force $out, $shots | Out-Null

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw 'Outils C++ MSVC introuvables.' }
$vcvars = Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'

$inc = @(
    "/I`"$lvgl`"", "/I`"$(Join-Path $root 'include')`"", "/I`"$(Join-Path $root 'src')`"",
    "/I`"$(Join-Path $root 'lib\ic800_core\src')`"", "/I`"$PSScriptRoot`""
) -join ' '
$defs = '/DLV_CONF_INCLUDE_SIMPLE /DLV_LVGL_H_INCLUDE_SIMPLE /D_CRT_SECURE_NO_WARNINGS'

function Invoke-Vc([string]$cmd) {
    cmd /c "call `"$vcvars`" >nul 2>&1 && $cmd"
    if ($LASTEXITCODE -ne 0) { throw "Echec : $cmd" }
}

# 1. LVGL (une fois).
$lib = Join-Path $out 'lvgl.lib'
if ($Rebuild -or -not (Test-Path $lib)) {
    $objdir = Join-Path $out 'obj-lvgl'
    New-Item -ItemType Directory -Force $objdir | Out-Null
    $srcs = Get-ChildItem (Join-Path $lvgl 'src') -Recurse -Filter *.c | ForEach-Object { $_.FullName }
    $rsp = Join-Path $out 'lvgl.rsp'
    ($srcs | ForEach-Object { '"' + $_ + '"' }) -join "`n" | Set-Content -Path $rsp -Encoding ascii
    Write-Host "Compilation de LVGL ($($srcs.Count) fichiers)..."
    Invoke-Vc "cl /nologo /c /MP /O2 /W0 /std:c11 /utf-8 $defs $inc /Fo`"$objdir\\`" @`"$rsp`""
    Invoke-Vc "lib /nologo /OUT:`"$lib`" `"$objdir\*.obj`""
}

# 2. Interface, cœur, application et simulateur.
$objapp = Join-Path $out 'obj-app'
if (Test-Path $objapp) { Remove-Item -Recurse -Force $objapp }
New-Item -ItemType Directory -Force $objapp | Out-Null
$c = @()
$c += Get-ChildItem (Join-Path $root 'src\ui\fonts') -Filter *.c
$c += Get-ChildItem (Join-Path $root 'src\ui\images') -Filter *.c
$cpp = @()
$cpp += Get-ChildItem (Join-Path $root 'src\ui') -Recurse -Filter *.cpp
# Application : fichiers portables seulement (esp_* et settings_store dépendent d'Arduino).
$cpp += Get-ChildItem (Join-Path $root 'src\app') -Filter *.cpp | Where-Object { $_.Name -notmatch '^(esp_|settings_store)' }
$cpp += Get-ChildItem (Join-Path $root 'lib\ic800_core\src') -Filter *.cpp
$cpp += Get-ChildItem $PSScriptRoot -Filter *.cpp
$crsp = Join-Path $out 'c.rsp'
$cpprsp = Join-Path $out 'cpp.rsp'
($c | ForEach-Object { '"' + $_.FullName + '"' }) -join "`n" | Set-Content -Path $crsp -Encoding ascii
($cpp | ForEach-Object { '"' + $_.FullName + '"' }) -join "`n" | Set-Content -Path $cpprsp -Encoding ascii
$force = "/FI`"$(Join-Path $PSScriptRoot 'sim_config.h')`""
Write-Host "Compilation de l'interface ($($c.Count + $cpp.Count) fichiers)..."
Invoke-Vc "cl /nologo /c /MP /O1 /W0 /std:c11 /utf-8 $defs $inc /Fo`"$objapp\\`" @`"$crsp`""
Invoke-Vc "cl /nologo /c /MP /O1 /W3 /WX /std:c++17 /EHsc /utf-8 /Zc:__cplusplus $defs $inc $force /Fo`"$objapp\\`" @`"$cpprsp`""
$exe = Join-Path $out 'ui_sim.exe'
Invoke-Vc "link /nologo /OUT:`"$exe`" `"$objapp\*.obj`" `"$lib`""

# 3. Scénarios et captures.
Push-Location $root
try {
    & $exe $shots
    $code = $LASTEXITCODE
} finally {
    Pop-Location
}
exit $code
