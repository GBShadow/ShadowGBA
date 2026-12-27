param(
    [switch]$Clean,
    [string]$Image = "pspdev/pspdev:latest"
)

$ErrorActionPreference = "Stop"
$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path

# Verifica se o Docker Desktop esta rodando
$null = docker info --format '{{.ServerVersion}}' 2>$null
if ($LASTEXITCODE -ne 0) {
    Write-Error "Docker daemon nao esta em execucao. Abra o Docker Desktop e tente novamente."
    exit 1
}

$Target = if ($Clean) { "clean" } else { "" }
Write-Host ">> Compilando ShadowGBA via Docker ($Image)..." -ForegroundColor Cyan

if ($Target) {
    docker run --rm -v "${RepoRoot}:/workspace" -w /workspace/source $Image make $Target
} else {
    docker run --rm -v "${RepoRoot}:/workspace" -w /workspace/source $Image make
}

if ($LASTEXITCODE -ne 0) {
    exit $LASTEXITCODE
}

$Eboot = Join-Path $RepoRoot "source\EBOOT.PBP"
if (-not $Clean -and (Test-Path $Eboot)) {
    Write-Host ">> Build concluido: $Eboot" -ForegroundColor Green
}
