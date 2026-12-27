param(
    [string]$Eboot = ""
)

$ErrorActionPreference = "Stop"
$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path

if (-not $Eboot) {
    $Eboot = Join-Path $RepoRoot "source\EBOOT.PBP"
}

if (-not (Test-Path $Eboot)) {
    Write-Error "EBOOT.PBP nao encontrado em '$Eboot'. Rode scripts/build-psp.ps1 primeiro."
    exit 1
}

# Localiza PPSSPPWindows64.exe (PATH, winget, Program Files)
$Candidates = @(
    (Get-Command ppsspp -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Source),
    (Get-Command PPSSPPWindows64 -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Source),
    (Get-Command PPSSPPWindows -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Source),
    "C:\Program Files\PPSSPP\PPSSPPWindows64.exe",
    "C:\Program Files\PPSSPP\PPSSPPWindows.exe",
    "$env:LOCALAPPDATA\Programs\PPSSPP\PPSSPPWindows64.exe"
)

# Busca em pacotes portateis do winget
$WingetDir = Join-Path $env:LOCALAPPDATA "Microsoft\WinGet\Packages"
if (Test-Path $WingetDir) {
    $Found = Get-ChildItem -Path $WingetDir -Recurse -Filter "PPSSPPWindows64.exe" -ErrorAction SilentlyContinue |
        Select-Object -First 1 -ExpandProperty FullName
    if ($Found) { $Candidates += $Found }
}

$Exe = $Candidates | Where-Object { $_ -and (Test-Path $_) } | Select-Object -First 1
if (-not $Exe) {
    Write-Error "PPSSPP nao encontrado. Instale via: winget install --id PPSSPPTeam.PPSSPP --exact"
    exit 1
}

Write-Host ">> Abrindo $Eboot no PPSSPP ($Exe)..." -ForegroundColor Cyan
Start-Process -FilePath $Exe -ArgumentList "`"$Eboot`""
