# Compila Essenza.  Uso:  .\build.ps1            (Release)
#                         .\build.ps1 -Debug     (Debug)
#                         .\build.ps1 -Avvia     (compila e avvia)
param([switch]$Debug, [switch]$Avvia)

$ErrorActionPreference = 'Stop'
$config = if ($Debug) { 'Debug' } else { 'Release' }
$build  = Join-Path $PSScriptRoot "build\$($config.ToLower())"

# Ambiente del compilatore MSVC a 64 bit (solo se non è già attivo)
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    $vcvars = Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'
    cmd /c "`"$vcvars`" >nul && set" | ForEach-Object {
        if ($_ -match '^([^=]+)=(.*)$') { Set-Item "env:$($Matches[1])" $Matches[2] }
    }
}

cmake -S $PSScriptRoot -B $build -G Ninja "-DCMAKE_BUILD_TYPE=$config"
if ($LASTEXITCODE) { exit $LASTEXITCODE }
cmake --build $build
if ($LASTEXITCODE) { exit $LASTEXITCODE }

# I nostri VST3 in Documenti\Essenza\VST3: Essenza ci guarda, e non servono diritti di amministratore.
$vst3 = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'Essenza\VST3'
New-Item -ItemType Directory -Force $vst3 | Out-Null
Get-ChildItem (Join-Path $build 'plugins') -Recurse -Directory -Filter *.vst3 | ForEach-Object {
    $dest = Join-Path $vst3 $_.Name
    if (Test-Path $dest) { Remove-Item -Recurse -Force $dest }
    Copy-Item -Recurse $_.FullName $dest
    Write-Host "Plugin: $dest"
}

$exe = Get-ChildItem $build -Recurse -Filter Essenza.exe | Select-Object -First 1
Write-Host "Pronto: $($exe.FullName)"
if ($Avvia) { Start-Process $exe.FullName }
