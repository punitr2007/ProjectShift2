# Launches the Windows build. Extra arguments are passed to the game.
#   powershell -ExecutionPolicy Bypass -File tools\run.ps1
# DLC packages you own go in .\dlc (folders named 00000002 are picked up).
$root = Split-Path $PSScriptRoot -Parent
$dir = Join-Path $root "project\out\build\win-amd64\Release"
$exe = Join-Path $dir "nfs_shift2.exe"
if (-not (Test-Path $exe)) { throw "Build the game first (see README): $exe" }
$argList = @(
  "--title.game_root=`"$root\game`"",
  "--title.update_root=`"$root\update`"",
  "--app.user_root=`"$root\user`"",
  "--shift2_input.dlc_dir=`"$root\dlc`""
) + $args
Start-Process -FilePath $exe -WorkingDirectory $dir -ArgumentList $argList
