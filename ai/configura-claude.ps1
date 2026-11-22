# Collega Essenza Base a Claude Desktop: aggiunge il server "essenza" a claude_desktop_config.json.
# Uso:  powershell -ExecutionPolicy Bypass -File configura-claude.ps1 [-Ponte "C:\...\essenza-mcp.exe"]
# Tiene tutto quello che c'è già nel file e ne fa una copia (.bak) prima di cambiarlo.
# Funziona con Windows PowerShell 5.1, quella che c'è in ogni Windows.
param([string]$Ponte)

$ErrorActionPreference = 'Stop'

if (-not $Ponte) {
    $Ponte = Join-Path (Split-Path -Parent $PSScriptRoot) 'essenza-mcp.exe'
    if (-not (Test-Path $Ponte)) { $Ponte = Join-Path $env:ProgramFiles 'Essenza Base\essenza-mcp.exe' }
}
if (-not (Test-Path $Ponte)) { Write-Host "Non trovo essenza-mcp.exe: indica il percorso con -Ponte"; exit 1 }

# Claude Desktop scaricato dal sito usa %APPDATA%\Claude; la versione in pacchetto (Microsoft Store e alcune
# installazioni recenti) tiene lo stesso file in una cartella del pacchetto. Si aggiornano quelle che esistono.
$cartelle = @(Join-Path $env:APPDATA 'Claude')
Get-ChildItem (Join-Path $env:LOCALAPPDATA 'Packages') -Directory -Filter 'Claude_*' -ErrorAction SilentlyContinue | ForEach-Object {
    $cartelle += Join-Path $_.FullName 'LocalCache\Roaming\Claude'
}

$fatti = 0
foreach ($cartella in $cartelle) {
    if (-not (Test-Path $cartella)) { continue }

    $file = Join-Path $cartella 'claude_desktop_config.json'
    $config = New-Object PSObject
    if (Test-Path $file) {
        Copy-Item $file "$file.bak" -Force
        $testo = Get-Content $file -Raw -Encoding UTF8
        if ($testo -and $testo.Trim()) { $config = $testo | ConvertFrom-Json }
    }

    if (-not $config.PSObject.Properties['mcpServers']) {
        $config | Add-Member -NotePropertyName mcpServers -NotePropertyValue (New-Object PSObject)
    }

    $server = [PSCustomObject]@{ command = $Ponte; args = @() }
    if ($config.mcpServers.PSObject.Properties['essenza']) { $config.mcpServers.essenza = $server }
    else { $config.mcpServers | Add-Member -NotePropertyName essenza -NotePropertyValue $server }

    # UTF-8 senza BOM: Claude Desktop non legge il BOM che Windows PowerShell metterebbe.
    $json = $config | ConvertTo-Json -Depth 20
    [IO.File]::WriteAllText($file, $json, (New-Object Text.UTF8Encoding $false))
    Write-Host "Aggiornato: $file"
    $fatti++
}

if ($fatti -eq 0) {
    Write-Host "Claude Desktop non sembra installato (nessuna cartella di configurazione trovata)."
    Write-Host "Installalo da https://claude.ai/download, aprilo una volta, poi rilancia questo script."
    exit 1
}

Write-Host ""
Write-Host "Fatto. Chiudi Claude Desktop del tutto (anche dall'icona vicino all'orologio) e riaprilo."
