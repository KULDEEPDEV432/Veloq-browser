param(
    [string]$ChromiumSrc = "C:\chromium\src",
    [string]$OutDirName  = "VeloqRelease",
    [switch]$SkipRustBuild
)

$ErrorActionPreference = "Stop"
$RepoRoot = Split-Path -Parent $PSScriptRoot
$OutPath  = Join-Path $ChromiumSrc "out\$OutDirName"

if (-not (Test-Path "$ChromiumSrc\.git")) {
    Write-Error "Chromium source not found at $ChromiumSrc. Pass -ChromiumSrc <path>."
    exit 1
}

Write-Host "[1/5] Copying Veloq overlay files..." -ForegroundColor Cyan
Copy-Item "$RepoRoot\overlay\*" "$ChromiumSrc\" -Recurse -Force

Write-Host "[2/5] Applying branding & strings patch..." -ForegroundColor Cyan
git -C $ChromiumSrc apply --3way --ignore-space-change "$RepoRoot\patches\01-branding-strings.patch"

Write-Host "[3/5] Applying Veloq core C++/UI patch..." -ForegroundColor Cyan
git -C $ChromiumSrc apply --3way --ignore-space-change "$RepoRoot\patches\02-veloq-core.patch"

Write-Host "[4/5] Copying exact release args.gn and Shield filters..." -ForegroundColor Cyan
New-Item -ItemType Directory -Path $OutPath -Force | Out-Null
Copy-Item "$RepoRoot\build\args.gn" "$OutPath\args.gn" -Force
if (Test-Path "$RepoRoot\rust_shield\filters") {
    Copy-Item "$RepoRoot\rust_shield\filters\*" "$OutPath\" -Force
}

if (-not $SkipRustBuild) {
    Write-Host "[5/5] Building rust_shield.dll via Cargo..." -ForegroundColor Cyan
    Push-Location "$RepoRoot\rust_shield"
    cargo build --release
    Copy-Item "target\release\rust_shield.dll" "$OutPath\" -Force
    Pop-Location
}

Write-Host "`nAll set! Next run:" -ForegroundColor Green
Write-Host "  cd $ChromiumSrc"
Write-Host "  gn gen out\$OutDirName"
Write-Host "  autoninja -C out\$OutDirName chrome"
