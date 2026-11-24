# Crea l'installer di Essenza Base:  .\installer\crea.ps1  [-SenzaCompilare]
# Compila in Release, rifà i PDF dei manuali, raccoglie i file in installer\stage e lancia Inno Setup 6.
# Serve: tutto quello di build.ps1, Python 3 (per i PDF), Edge o Chrome, Inno Setup 6.
param([switch]$SenzaCompilare)

$ErrorActionPreference = 'Stop'
$radice = Split-Path -Parent $PSScriptRoot
$build  = Join-Path $radice 'build\release'
$stage  = Join-Path $PSScriptRoot 'stage'

# La versione è quella del progetto CMake.
$versione = [regex]::Match((Get-Content (Join-Path $radice 'CMakeLists.txt') -Raw), 'project\(Essenza VERSION ([0-9.]+)').Groups[1].Value
Write-Host "Essenza Base $versione"

if (-not $SenzaCompilare) {
    & (Join-Path $radice 'build.ps1')
    if ($LASTEXITCODE) { exit $LASTEXITCODE }
}

$iscc = @("${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe", "$env:ProgramFiles\Inno Setup 6\ISCC.exe",
          "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe") | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $iscc) { throw "Inno Setup 6 non trovato: winget install JRSoftware.InnoSetup" }

# I manuali in PDF, anche nel repository (docs\pdf).
python -I (Join-Path $PSScriptRoot 'manuali.py') (Join-Path $radice 'docs') (Join-Path $radice 'docs\pdf')
if ($LASTEXITCODE) { throw "PDF dei manuali non riusciti" }

# Tutto in stage, com'è nella cartella d'installazione.
if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
New-Item -ItemType Directory -Force $stage, "$stage\VST3", "$stage\manuali" | Out-Null

$artefatti = Join-Path $build 'Essenza_artefacts\Release'
Copy-Item (Join-Path $artefatti 'Essenza.exe'), (Join-Path $artefatti 'essenza-mcp.exe') $stage
Copy-Item (Join-Path $build 'Essenza_artefacts\JuceLibraryCode\icon.ico') $stage
Copy-Item (Join-Path $radice 'LICENSE') (Join-Path $stage 'LICENSE.txt')
Copy-Item -Recurse (Join-Path $radice 'mappe'), (Join-Path $radice 'modelli'), (Join-Path $radice 'ai') $stage
Copy-Item (Join-Path $radice 'docs\pdf\*.pdf') "$stage\manuali"

Get-ChildItem (Join-Path $build 'plugins') -Recurse -Directory -Filter *.vst3 |
    Where-Object { $_.FullName -match '\\Release\\VST3\\' } |
    ForEach-Object { Copy-Item -Recurse $_.FullName "$stage\VST3\" }
$plugin = (Get-ChildItem "$stage\VST3" -Directory).Count
if ($plugin -ne 9) { throw "Attesi 9 plugin, trovati $plugin" }

# La skill anche in ZIP, pronta da caricare in Claude Desktop.
Compress-Archive -Path "$stage\ai\skill\essenza-base" -DestinationPath "$stage\ai\skill\essenza-base.zip" -Force

& $iscc "/DVersione=$versione" (Join-Path $PSScriptRoot 'essenza-base.iss')
if ($LASTEXITCODE) { exit $LASTEXITCODE }

$setup = Join-Path $PSScriptRoot "uscita\EssenzaBase-Setup-$versione.exe"
Write-Host ""
Write-Host "Pronto: $setup ($([math]::Round((Get-Item $setup).Length / 1MB, 1)) MB)"
