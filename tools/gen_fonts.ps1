# Génère les polices LVGL de l'interface à partir des fichiers TTF/OTF.
#
#   powershell -ExecutionPolicy Bypass -File tools\gen_fonts.ps1
#
# Polices de la charte (resources/Screens.psd) :
#   - Digit    : chiffres des valeurs (resources/fonts/digit/Digit.TTF)
#   - HemiHead : libellés, unités, splash. Cherchée dans resources/fonts, puis
#                dans les polices Windows de l'utilisateur et du système (le
#                fichier n'est pas versionné, pour ne pas le redistribuer).
#
# Nécessite Node.js (npx télécharge lv_font_conv au premier lancement).
# Écrit src/ui/fonts/*.c et src/ui/fonts/fonts.h, à versionner.

$ErrorActionPreference = 'Stop'
$root = Resolve-Path (Join-Path $PSScriptRoot '..')
$out = Join-Path $root 'src\ui\fonts'
New-Item -ItemType Directory -Force $out | Out-Null
$converterVersion = '1.5.3'

# lv_font_conv : copie locale du cache npx si elle existe (sans réseau), sinon npx.
$localConv = Get-ChildItem (Join-Path $env:LOCALAPPDATA 'npm-cache\_npx') -Directory -ErrorAction SilentlyContinue |
    ForEach-Object { Join-Path $_.FullName 'node_modules\lv_font_conv' } |
    Where-Object { (Test-Path (Join-Path $_ 'package.json')) -and
                   ((Get-Content (Join-Path $_ 'package.json') -Raw) -match ('"version": "' + $converterVersion + '"')) } |
    Select-Object -First 1
function Invoke-FontConv([string[]]$convArgs) {
    if ($localConv) {
        & node (Join-Path $localConv 'lv_font_conv.js') @convArgs
    } else {
        & npx --yes "lv_font_conv@$converterVersion" @convArgs
    }
    if ($LASTEXITCODE -ne 0) { throw "Echec lv_font_conv : $($convArgs -join ' ')" }
}

function Find-Font([string[]]$names) {
    $dirs = @(
        (Join-Path $root 'resources\fonts'),
        (Join-Path $env:LOCALAPPDATA 'Microsoft\Windows\Fonts'),
        (Join-Path $env:WINDIR 'Fonts')
    )
    foreach ($d in $dirs) {
        if (-not (Test-Path $d)) { continue }
        foreach ($n in $names) {
            $f = Get-ChildItem -Path $d -Recurse -File -Filter $n -ErrorAction SilentlyContinue | Select-Object -First 1
            if ($null -ne $f) { return $f.FullName }
        }
    }
    return $null
}

$digit = Find-Font @('Digit.TTF', 'Digit.ttf')
$hemi = Find-Font @('HemiHead-Regular.otf', 'HemiHead-Regular.ttf', 'HemiHead.otf', 'HemiHead.ttf', 'HemiHead-BoldItalic.otf', 'HemiHead*.otf', 'HemiHead*.ttf')
if (-not $digit) { throw 'Police Digit introuvable (resources/fonts/digit/Digit.TTF).' }

# nom, fichier, taille (px), plages de caractères
$ascii = '0x20-0x7E'
$digits = '0x20,0x2D-0x2E,0x30-0x3A'
$jobs = @(
    @{ name = 'font_digit_100'; file = $digit; size = 100; range = $digits },
    @{ name = 'font_digit_55'; file = $digit; size = 55; range = $digits },
    @{ name = 'font_digit_36'; file = $digit; size = 36; range = $digits }
)
if ($hemi) {
    $jobs += @(
        @{ name = 'font_hemi_24'; file = $hemi; size = 24; range = $ascii },
        @{ name = 'font_hemi_30'; file = $hemi; size = 30; range = $ascii },
        @{ name = 'font_hemi_36'; file = $hemi; size = 36; range = $ascii },
        @{ name = 'font_hemi_60'; file = $hemi; size = 60; range = $ascii },
        @{ name = 'font_hemi_100'; file = $hemi; size = 100; range = '0x20,0x30-0x39,0x41-0x5A,0x61-0x7A' }
    )
} else {
    Write-Warning 'HemiHead introuvable : les libellés utiliseront Montserrat en attendant.'
}

# Calage sur Photoshop : la « taille » du PSD ne correspond pas à celle de lv_font_conv.
# Hauteur d'encre mesurée dans Screens.psd, par px de taille PSD :
#   Digit    : « 125 » fait 82 px de haut en taille 100 -> 0,82 (chiffres) ;
#   HemiHead : « IC8 » fait 68 px de haut en taille 100 -> 0,68 (capitales et chiffres).
# On génère le glyphe de référence « 8 » en 100 px, on lit sa hauteur, et on en déduit
# l'échelle. Les noms de police gardent la taille PSD (font_hemi_60 = taille 60 du PSD).
$psdInk = @{ $digit = 0.82 }
if ($hemi) { $psdInk[$hemi] = 0.68 }
$scale = @{}
$tmp = Join-Path $env:TEMP 'ic800_font_ref.c'
foreach ($f in $psdInk.Keys) {
    Invoke-FontConv @('--font', $f, '--range', '0x38', '--size', '100', '--bpp', '1', '--format', 'lvgl',
                      '--lv-include', 'lvgl.h', '--lv-font-name', 'font_ref', '--no-compress', '-o', $tmp)
    $m = Select-String -Path $tmp -Pattern '\.box_h = (\d+)' -AllMatches |
        ForEach-Object { $_.Matches } | ForEach-Object { [int]$_.Groups[1].Value } |
        Where-Object { $_ -gt 0 } | Select-Object -First 1
    if (-not $m) { throw "Hauteur du glyphe de reference introuvable pour $f" }
    $scale[$f] = $psdInk[$f] * 100.0 / $m
    Write-Host ("Echelle {0} : {1:N3} (glyphe 8 = {2} px en 100 px)" -f (Split-Path $f -Leaf), $scale[$f], $m)
}
Remove-Item $tmp -ErrorAction SilentlyContinue

foreach ($j in $jobs) {
    $dst = Join-Path $out ($j.name + '.c')
    $px = [int][math]::Round($j.size * $scale[$j.file])
    Write-Host ("{0} <- {1} (taille PSD {2}, {3} px)" -f $j.name, (Split-Path $j.file -Leaf), $j.size, $px)
    Invoke-FontConv @('--font', $j.file, '--range', $j.range, '--size', "$px", '--bpp', '4', '--format', 'lvgl',
                      '--lv-include', 'lvgl.h', '--lv-font-name', $j.name, '--no-compress', '-o', $dst)
}

# En-tête commun.
$lines = @(
    '// Généré par tools/gen_fonts.ps1 : ne pas modifier à la main.',
    '#pragma once',
    '',
    '#include "lvgl.h"',
    '',
    '#ifdef __cplusplus',
    'extern "C" {',
    '#endif',
    ''
)
foreach ($j in $jobs) { $lines += "LV_FONT_DECLARE($($j.name))" }
$lines += @('', '#ifdef __cplusplus', '}', '#endif', '')
$lines += ('#define IC800_HAS_HEMIHEAD ' + $(if ($hemi) { '1' } else { '0' }))
$lines += ''
Set-Content -Path (Join-Path $out 'fonts.h') -Value $lines -Encoding utf8
Write-Host "Polices écrites dans $out"
