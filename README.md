<div align="center">

# 🏎️ ProjectShift2

**Need for Speed: SHIFT 2 Unleashed (Xbox 360), statically recompiled to native Windows**

![Windows](https://img.shields.io/badge/Windows-work%20in%20progress-orange)
![Lighting](https://img.shields.io/badge/3D%20lighting-broken-red)
![SDK](https://img.shields.io/badge/ReXGlue-v0.15.0-blue)
![Assets](https://img.shields.io/badge/game%20files-not%20included-lightgrey)

</div>

> [!IMPORTANT]
> This repository has **no game files, game code or keys**. You need your own copy of the disc and title update. The recompiled C++ is generated on your machine and is never committed.
> Unofficial fan project, not affiliated with or endorsed by Electronic Arts or Slightly Mad Studios. "Need for Speed" is a trademark of Electronic Arts.

> [!WARNING]
> **Not playable yet in any normal sense:** 3D scenes render almost black. The HUD, menus and sky are visible. Details: [docs/lighting-investigation.md](docs/lighting-investigation.md).

## Status

| Feature | State |
|---|---|
| Boot, menus, racing logic, HUD | ✅ |
| Title update v2 applied (version 0.0.2.4) | ✅ |
| DLC packages installed at boot | ✅ |
| Intro videos skipped, menu backgrounds kept | ✅ |
| Keyboard | ✅ |
| Gamepad (SDL3 + XInput) | Configured, not verified with hardware |
| 3D lighting | ❌ |

| | |
|---|---|
| Title ID | `45410934` |
| Media ID | `739C7DC0` |
| Renderer | Direct3D 12 (default) or `--gpu.driver=vulkan` |

## Build on Windows

**Requirements:** Windows 10/11 x64, Git, CMake 3.25+, Ninja, LLVM/Clang 20+ (tested with 23), Visual Studio Build Tools (Windows SDK), Python 3. About 15 GB free.

From the repository root, in PowerShell with `clang` on `PATH`:

```powershell
# 1. The SDK
git clone --recursive --branch v0.15.0 https://github.com/rexglue/rexglue-sdk.git
cmake -S rexglue-sdk --preset win-amd64
cmake --build rexglue-sdk/out/build/win-amd64 --config Release --target install

# 2. Your disc image and title update v2
powershell -ExecutionPolicy Bypass -File tools\extract.ps1 -Iso "D:\dumps\shift2.iso" -TitleUpdate "D:\dumps\TU_12K229K_000000G000000.00000000000G4"

# 3. Recompile and build
$sdk = "$PWD\rexglue-sdk\out\install\win-amd64"
& "$sdk\bin\rexglue.exe" codegen project\nfs_shift2_manifest.toml
cd project
cmake --preset win-amd64 "-DCMAKE_PREFIX_PATH=$sdk"
cmake --build out/build/win-amd64 --config Release
cd ..

# 4. Run
powershell -ExecutionPolicy Bypass -File tools\run.ps1
```

> These steps are written from a working local setup; they have not been re-run from a fresh clone. Please open an issue if one fails.

**DLC (optional):** put the packages you own under `dlc\`, keeping their `00000002` folders.

## Controls

| Action | Keys |
|---|---|
| Throttle / brake | `W` `↑` / `S` `↓` |
| Steer | `A` `←` / `D` `→` |
| A / B / X / Y | `Space` / `Backspace` / `Q` / `E` |
| LB / RB | `C` / `V` |
| Start / Back | `P` `Esc` / `Tab` |

### Useful options

| Option | Effect |
|---|---|
| `--shift2_input.script="6:start,12:start,18:a,24:a,30-90:rt"` | Timed button presses, for hands-free runs |
| `--shift2_input.skip_intro_movies=false` | Play the intro videos |

## Layout

| Path | Contents |
|---|---|
| `project/` | Manifest, function overrides, host source and hooks |
| `tools/` | Extraction and launch scripts |
| `docs/` | Porting notes and the lighting investigation |

## Related

[ProjectShift](https://github.com/punitr2007/ProjectShift) is the first game. Built on the [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk).

## License

[MIT](LICENSE) for the code and documentation in this repository. It grants no rights to the game.
