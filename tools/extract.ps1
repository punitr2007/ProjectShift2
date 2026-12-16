# Unpacks your own Need for Speed: SHIFT 2 Unleashed (Xbox 360) disc image and title update.
#   powershell -ExecutionPolicy Bypass -File tools\extract.ps1 -Iso "D:\dumps\shift2.iso" -TitleUpdate "D:\dumps\TU_12K229K_000000G000000.00000000000G4"
# Result: .\game (disc, plus the update's default.xexp) and .\update (the whole title update).
param(
  [Parameter(Mandatory)][string]$Iso,
  [Parameter(Mandatory)][string]$TitleUpdate,
  [string]$Rexglue
)
$ErrorActionPreference = "Stop"
$root = Split-Path $PSScriptRoot -Parent
if (-not $Rexglue) { $Rexglue = Join-Path $root "rexglue-sdk\out\install\win-amd64\bin\rexglue.exe" }
if (-not (Test-Path -LiteralPath $Rexglue)) { throw "rexglue.exe not found at $Rexglue. Build the SDK first (see README) or pass -Rexglue." }
foreach ($f in $Iso, $TitleUpdate) { if (-not (Test-Path -LiteralPath $f)) { throw "File not found: $f" } }
$game = Join-Path $root "game"
$update = Join-Path $root "update"
foreach ($d in $game, $update) { if ((Test-Path $d) -and (Get-ChildItem $d -Force)) { throw "$d is not empty. Move it away first." } }

& $Rexglue vfs dump $Iso $game
if ($LASTEXITCODE -ne 0) { throw "Disc extraction failed (exit $LASTEXITCODE)." }
& $Rexglue vfs dump $TitleUpdate $update
if ($LASTEXITCODE -ne 0) { throw "Title update extraction failed (exit $LASTEXITCODE)." }

$patch = Join-Path $update "default.xexp"
if (-not (Test-Path $patch)) { throw "No default.xexp in the title update. Is this the right file?" }
if (-not (Test-Path (Join-Path $game "default.xex"))) { throw "No default.xex in the disc dump. Is this the right disc image?" }
# Codegen applies the patch when it sits next to default.xex.
Copy-Item $patch $game
"Done: $game and $update"
