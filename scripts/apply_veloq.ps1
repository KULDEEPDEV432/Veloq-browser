param(
    [string]$ChromiumSrc = "C:\chromium\src"
)

$ErrorActionPreference = "Stop"
$RepoRoot = Split-Path -Parent $PSScriptRoot

if (-not (Test-Path "$ChromiumSrc\.git")) {
    Write-Error "Chromium source not found at $ChromiumSrc. Pass -ChromiumSrc <path>."
    exit 1
}

Write-Host "[1/3] Copying Veloq overlay files..." -ForegroundColor Cyan
Copy-Item "$RepoRoot\overlay\*" "$ChromiumSrc\" -Recurse -Force

Write-Host "[2/3] Applying Veloq branding & strings patch..." -ForegroundColor Cyan
git -C $ChromiumSrc apply --3way --ignore-space-change "$RepoRoot\patches\01-branding-strings.patch"

Write-Host "[3/3] Applying Veloq core C++/UI patch..." -ForegroundColor Cyan
git -C $ChromiumSrc apply --3way --ignore-space-change "$RepoRoot\patches\02-veloq-core.patch"

Write-Host "`nDone! Veloq overlay and patches applied cleanly to $ChromiumSrc" -ForegroundColor Green
