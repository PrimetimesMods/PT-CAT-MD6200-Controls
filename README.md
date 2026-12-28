# CAT MD6200 Drill Controls

[Inspect plugin source](src/) · [Rebuild and verify the DLL](BUILD.md) · [Release v0.2](https://github.com/PrimetimesMods/PT-CAT-MD6200-Controls/releases/tag/v0.2)

**Dirt Town** · PrimetimesMods · Windows x64 · Single player

[**Download PT MD6200 Controls v0.2 (.zip)**](https://github.com/PrimetimesMods/PT-CAT-MD6200-Controls/raw/refs/heads/main/downloads/PT_MD6200_Controls_0.2.zip) &nbsp; · &nbsp; [Get Mod Loader 4.1.7](https://github.com/veilednet/DirtTownModLoader/releases/tag/v4.1.7) &nbsp; · &nbsp; [Report a problem](https://github.com/PrimetimesMods/PT-CAT-MD6200-Controls/issues)

Already have the **CAT MD6200** from the Steam Workshop? This companion adds ground targeting, in-cab drilling and planting, a live bit-depth display and up to **30 active charges**. The vehicle itself comes separately.

> [!IMPORTANT]
> **v0.2 is a test build.** Use the MD6200 v0.2 vehicle (game manifest version 2), Dirt Town build `8bc760ee0dcf` and Mod Loader 4.1.7. The plugin is tied to this game build. Back up your save and try it on a test site first.

![Model preview showing the MD6200 top drive descending, the cab instruments updating and the bit reaching grade](preview/MD6200_cycle.webp)

*Animated model preview with simulated instrument readings.*

## Install

1. **Get the vehicle.** Enable the PrimetimesMods CAT MD6200 in Dirt Town. If you're subscribed through Steam Workshop, keep just that copy of the machine.
2. **Close the game.** In Steam, right-click Dirt Town and choose **Manage → Browse local files**. The folder containing `dirttown.exe` is the game folder.
3. **Extract the loader.** Download [`DirtTownModLoader_4.1.7.zip`](https://github.com/veilednet/DirtTownModLoader/releases/tag/v4.1.7) and extract it into the game folder. Check that `version.dll` sits beside `dirttown.exe`. Skip this step if 4.1.7 is already installed.
4. **Keep the controls ZIP closed.** Move older copies of PT MD6200 Controls out of the game's `mods` folder. Put the [v0.2 ZIP](https://github.com/PrimetimesMods/PT-CAT-MD6200-Controls/raw/refs/heads/main/downloads/PT_MD6200_Controls_0.2.zip) directly in that folder. GitHub's green **Code** button downloads the entire project, so use the download link above.
5. **Enable extended Luau.** If the config file is missing, start Dirt Town once and close it. In `mod_configs/mod_loader.ini`, set `extended luau = true`. This enables additional APIs for all mod scripts. Use only mods you trust.
6. **Restart in single player.** Order a fresh MD6200 at the forward station. Start the engine and look for the drill HUD.

```text
Dirt Town/
├── dirttown.exe
├── version.dll
├── mod_configs/
│   └── mod_loader.ini
└── mods/
    └── PT_MD6200_Controls_0.2.zip
```

## Work from the cab

Stop on clear, dry, nearly level ground with the mast upright. Center the marker under the bit and follow the display.

| Display | What to do |
| --- | --- |
| **READY** | Tap **J** once. The stabilizers lower and the head starts drilling. |
| **DRILLING** | Keep still while the bit travels down and retracts. Press **K** to cancel. |
| **INSERT** | Release **J**, then tap it again to place one game charge. |
| **ARMED** | Check that the counter increased before moving to the next hole. |

The bit gauge reads positive above ground, zero at contact and negative below ground. The limit of **30** is shared across your active holes, including charges placed by hand. Blast strength and the game's remote controls stay unchanged.

| Default key | Action |
| --- | --- |
| **O** | Fold or raise the mast while stopped. Drilling locks out until the mast is upright and the bit returns. |
| **1** / **2** / **3** | Select climbing, site travel or transport (4.5 / 9 / 20 km/h). |
| **B** | Beacon |
| **4**, then **G** | Move clear and exit. Open the stock Dynamite menu, select Remote and use the game's detonation control. |

## Troubleshooting

- **The machine drives but the display says OFFLINE.** Check the game build, single-player mode and extended Luau setting. In `mods/modloader.log`, look for `Drill controls ready` at startup and `Drill seat linked` after boarding.
- **The limit is 3 or 15.** Check for an older controls package or another mod editing `max_charges` in `rock.toml`. Restart after changing mods.
- **The Workshop update seems missing.** A local copy of the same vehicle can take priority over the Workshop copy. Back up any local changes before moving the duplicate out of the mods folder.
- **To uninstall**, clear active charges in game, save and close Dirt Town. Move the controls ZIP out of `mods` and restart. The vehicle can still drive and fold without this plugin.

For help, [open an issue](https://github.com/PrimetimesMods/PT-CAT-MD6200-Controls/issues) with your game build, loader version, HUD message and the relevant MD6200 log lines. Remove personal information before posting.

<details>
<summary>Verify the v0.2 download</summary>

The 7,744-byte ZIP contains `mods/pt_md6200_controls/mod.toml` and `mods/pt_md6200_controls/pt_md6200_controls.dll`. The DLL runs native Windows code. The manifest raises the game's per-player charge limit from 3 to 30.

SHA-256 for `PT_MD6200_Controls_0.2.zip`

```text
35f9aaf3a8d0d214e65aff3c885e1356c4d709ac8ea7ed2394adee95ca31d25c
```

Offline tests covered the 30-hole sequence and mast interlocks. Live v0.2 gameplay remains unverified.

</details>

---

A community mod by **PrimetimesMods**. Unaffiliated with Caterpillar or the developers of Dirt Town.
