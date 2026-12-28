# Inspect and rebuild PT MD6200 Drill Controls v0.2

The [source folder](src/) contains the C code and manifest for the Windows plugin in [PT_MD6200_Controls_0.2.zip](downloads/PT_MD6200_Controls_0.2.zip). The Workshop vehicles and the third-party loader are separate projects. This repository has no added software license.

## What runs

- [md6200.c](src/md6200.c) registers the game tick and Luau callbacks and exchanges machine and HUD state.
- [cycle.h](src/cycle.h) controls drilling, placement and the mast interlock. [rock.h](src/rock.h) checks the game build and calls the game's terrain and bore functions.
- [mod.toml](src/mod.toml) raises the per-player active charge limit from 3 to 30, including hand placement.
- [test_controls.c](src/test_controls.c) and [test_rock.c](src/test_rock.c) exercise the plugin against simulated callbacks.

The DLL runs native code inside Dirt Town. It is unsigned. Matching the release confirms which bytes were built. It cannot establish that the program is safe. If security software raises a warning, leave the file blocked and report the file name, scanner and detection label in [Issues](https://github.com/PrimetimesMods/PT-CAT-MD6200-Controls/issues).

## Rebuild without launching Dirt Town

1. Obtain the repository from the **main** branch, including `downloads/`. The original v0.2 tag predates this source publication.
2. Use Windows x64, Python 3.11 or newer, the [Zig 0.14.1 Windows x64 distribution](https://ziglang.org/download/) with its adjacent `lib` folder, and [DirtTownModLoader_SDK_4.1.7.zip](https://github.com/veilednet/DirtTownModLoader/releases/tag/v4.1.7). Extract the SDK separately.
3. Review [build.py](build.py). From the repository root, adjust the two paths and run in PowerShell.

```powershell
python .\build.py "C:\tools\zig-0.14.1\zig.exe" "C:\tools\DirtTownModLoader_SDK_4.1.7\sdk"
```

The script checks the SDK header, compiles the source, fixes the link timestamp to the original release value and compares the rebuilt DLL and packaged text files byte for byte with the ZIP contents. It writes only to `build/`. The default command does not load the plugin, install files or launch the game.

| File | SHA-256 |
| --- | --- |
| PT_MD6200_Controls_0.2.zip | `35f9aaf3a8d0d214e65aff3c885e1356c4d709ac8ea7ed2394adee95ca31d25c` |
| pt_md6200_controls.dll | `e3458a3284de77ca52d5509e350e52e3aea20eb9334dcc5df218ba32099c88af` |
| SDK modloader.h | `1c7fc0f47a71bf0321b025d5f9fb16f52d8baef87dfe9e02aaaba7dc1395f6e8` |

## Optional tests

Append `--test "C:\Games\Dirt Town\dirttown.exe"` to the build command to compile and run the local test harness. The Python checks read a local copy of the matching game executable to verify its layout. They do not launch it. The suites passed 217 terrain and 390 integration assertions. Live gameplay remains unverified.
