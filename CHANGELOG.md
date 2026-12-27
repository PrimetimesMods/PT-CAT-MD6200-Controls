# PT MD6200 Controls release notes

## v0.2 · Single-player test build

**Compatibility** — MD6200 vehicle v0.2 (manifest 2), Windows x64, Dirt Town `8bc760ee0dcf`, Mod Loader 4.1.7 with extended Luau.

- The active charge limit rises from 15 to 30 per player, including hand placement. The drill's `armed_limit` setting accepts 3–30.
- Drilling and placement stay locked out while the mast folds, travels or rises. Wait for the bit to return to working height, then press **J** again.
- The matching vehicle uses **J** for both drilling and placement. **B** stays available for the beacon, **O** moves the mast and **4** opens the stock dynamite menu on foot.
- The game’s remote and blast effects are unchanged.

### Upgrading from v0.1

Clear active charges, return the old vehicle, save and close the game. Back up your profile. Move the old Controls ZIP out of the game’s `mods` directory and install v0.2 with the matching vehicle. Avoid duplicate vehicle installs. The old plugin and new vehicle use different control messages.
