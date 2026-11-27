# Compile et lance les tests du cœur logiciel (lib/ic800_core) sur le PC.
# Utilise g++ s'il est dans le PATH, sinon MSVC (Visual Studio Build Tools).
#
#   powershell -ExecutionPolicy Bypass -File test\native\run_tests.ps1

$ErrorActionPreference = 'Stop'
$root = Resolve-Path (Join-Path $PSScriptRoot '..\..')
$core = Join-Path $root 'lib\ic800_core\src'
$model = Join-Path $root 'src\model'
$tests = $PSScriptRoot
$out = Join-Path $root '.pio\native-tests'
New-Item -ItemType Directory -Force $out | Out-Null

$sources = @(Get-ChildItem "$core\*.cpp") + @(Get-ChildItem "$tests\*.cpp") | ForEach-Object { $_.FullName }
$exe = Join-Path $out 'native_tests.exe'

$gpp = Get-Command g++ -ErrorAction SilentlyContinue
if ($null -ne $gpp) {
    & g++ -std=c++17 -O1 -Wall -Wextra -Werror "-I$core" "-I$model" -o $exe @sources
    if ($LASTEXITCODE -ne 0) { throw 'Echec de compilation (g++)' }
} else {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path $vswhere)) { throw 'Ni g++ ni Visual Studio Build Tools trouves.' }
    $vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (-not $vs) { throw 'Outils C++ MSVC introuvables.' }
    $vcvars = Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'
    $srcList = ($sources | ForEach-Object { '"' + $_ + '"' }) -join ' '
    $cmd = "call `"$vcvars`" >nul 2>&1 && cl /nologo /std:c++17 /EHsc /W4 /WX /utf-8 /O1 /I`"$core`" /I`"$model`" /Fo`"$out\\`" /Fe`"$exe`" $srcList"
    cmd /c $cmd
    if ($LASTEXITCODE -ne 0) { throw 'Echec de compilation (MSVC)' }
}

& $exe
exit $LASTEXITCODE
