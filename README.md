# Bodycam County

**Red Dead Redemption 2 × Bodycam.** Walk RDR2's towns through a bodycam: forced first-person lens, a REC overlay, dispatch calls and a footage rating. Bodycam is the required companion; its weapon roster is read from your own install, never copied.

| | |
|---|---|
| Host game | Red Dead Redemption 2 (story mode only) |
| Companion | Bodycam (required; installed on the same PC) |
| Loader | Ultimate ASI Loader v9.7.4 (Melty installs it) |
| Targets | RDR2 1.0.1491.50, Windows |
| Built with | OpenCode + DeepSeek V4.1 Flash Free |

## What it adds

- **Bodycam lens.** While the bodycam is on, the camera is forced into RDR2's first-person view every frame, with a centre lens dot and a recording overlay.
- **REC overlay.** Blinking REC dot, camera id, in-game date and time, Bodycam link status, a slowly draining battery, and a 1080p60 label.
- **The call loop.** Press `F5` to start a shift. Dispatch sends you to one of four call types; the HUD shows the distance to the spot. Get within 18 m and two armed suspects spawn and engage. Clear them for a **footage rating**: A for fast and clean, B for slower or bloodied, C for abandoned or overlong.
- **Bodycam roster link.** The mod finds your Bodycam install through Steam and reads `Manifest_UFSFiles_Win64.txt`. It counts the weapon sets you own and shows the count in the HUD. In the build tested: 56 sets.
- **Bodycam-flavoured loadout.** Bodycam's close-quarters roster is mapped onto RDR2's closest guns: M1899 pistol (Glock 17), Lancaster repeater (M4A1), semi-auto shotgun (Benelli M2), Cattleman revolver for suspects. Slightly faster movement and a small player damage boost keep the pace close.
- **Story mode only.** The mod idles when Red Dead Online is detected.

## What it is not

- **Not a total conversion.** RDR2's world, missions, NPCs and audio are untouched. The mashup adds a bodycam layer and a dispatch loop on top of the story map.
- **No Bodycam assets are shipped or imported.** Bodycam is Unreal Engine 5; RDR2 is RAGE. Its gun models, textures, icons and audio cannot be loaded by RDR2, and none are copied. RDR2's own ped, weapon and world assets are used. The Bodycam contribution is the first-person bodycam framing, its weapon roster, and the footage-review loop.
- **No multiplayer.** Solo story mode only. Do not use it in Red Dead Online.

## Requirements

1. **Red Dead Redemption 2** for PC, story mode, build 1.0.1491.50 (the patterns are proven on this build; others may work but log a miss and idle safely).
2. **Bodycam** installed on the same PC. The mod only reads its manifest.
3. **Ultimate ASI Loader v9.7.4.** Melty installs it automatically. For a manual install, put `dinput8.dll` (Ultimate ASI Loader) in the RDR2 folder.
4. Windows 10/11, x64.

No Script Hook RDR2 is needed.

## Install

**Through Melty (recommended):** press Play on the Bodycam County page. Melty installs Ultimate ASI Loader if needed, drops `BodycamCounty.asi` into the RDR2 folder, and launches the game.

**Manual:**

1. Install Ultimate ASI Loader into your RDR2 folder (`dinput8.dll` beside `RDR2.exe`).
2. Copy `BodycamCounty.asi` into the same folder.
3. Start RDR2 in story mode.

## Controls

| Key | Action |
|---|---|
| `F5` | Start / end shift |
| `F6` | Request a call now (while on shift) |
| `F7` | Toggle bodycam lens + overlay |
| `F8` | Close the current call (counts as no footage) |

A shift starts with the Bodycam loadout granted. Dispatch sends the first call about 2.5 seconds later; later calls arrive 20 seconds after the previous one closes. The battery drains one percent every 40 seconds while a shift is active.

## The footage rating

| Rating | Condition |
|---|---|
| **A** | Call cleared in under 25 seconds with no damage taken |
| **B** | Call cleared in under 45 seconds with less than 40 damage |
| **C** | Call abandoned, timed out (3 minutes), or slower / more damaged than B |

## Troubleshooting

The mod writes `%LOCALAPPDATA%\BodycamCounty\log.txt` (also visible in DebugView). It never blocks the game: if a pattern is missing, the mod logs the miss and idles.

| Log line | Meaning |
|---|---|
| `BODYCAM LINK // OFFLINE` in the HUD | Bodycam was not found. Check that Bodycam is installed in a Steam library. |
| `NATIVE_RESOLVER_MISSING` | The native resolver pattern did not match this RDR2 build. The mod is disabled; the game is unaffected. |
| `TICK_NOT_FOUND` | The per-frame hook did not match. The mod idles. |
| `ONLINE SESSION detected` | Red Dead Online is running; the mod stays idle. Switch to story mode. |
| `call: no valid suspect model` | The ped model could not be validated; the call is skipped and retried. |

If the HUD does not appear, check that Ultimate ASI Loader is loaded and that `BodycamCounty.asi` is in the RDR2 folder (not a subfolder).

## Uninstall

Delete `BodycamCounty.asi` from the RDR2 folder. Melty's uninstall does this for you. No saves or game files are modified. The log folder `%LOCALAPPDATA%\BodycamCounty` can be deleted too.

## Compatibility

- **Story mode only.** The mod checks the game's session flag and idles online.
- **Other camera mods** that force first person or override the camera may fight the lens. Turn the bodycam off with `F7` to compare.
- **Other ped-spawning mods** can add suspects to the world; the mod only tracks the two peds it spawns.
- **No Script Hook RDR2 dependency**, so it does not conflict with Script Hook-based mods.

## Credits

- **Red Dead Redemption 2** — Rockstar Games. World, peds, weapons, audio and UI are the game's own.
- **Bodycam** — Reissad Studio. Required companion; only its manifest is read at runtime. No assets are shipped.
- **Ultimate ASI Loader** — ThirteenAG. Loader.
- **MinHook** — Tsuda Kageyu, BSD 2-Clause. Hook engine compiled into the plugin.
- **rdr2scripthook** — Tuxick and contributors, MIT. Native invocation, script-thread registration and the `scrThread` layout are ported from the public reference.
- **alloc8or's RDR2 native DB** — native hashes and signatures.
- **ArthurContracts** — a proven RDR2 ASI project; its pattern set, own-thread path and HUD stack were reused, and its log on 1.0.1491.50 is the evidence those patterns resolve.
- **AI disclosure:** the plugin, sheets, build scripts and docs were built by an AI agent (OpenCode, model DeepSeek V4.1 Flash Free) working from the creator's design, on the creator's PC. No generated art or audio is included.

## License

MIT for this project's code: use it, fork it, remix it, ship it. **If you remix or reuse it, credit Amiraty556 (the original creator), link to the original project, and keep the MIT copyright notice** - that is the one condition, and it is spelled out in `NOTICE`. Third-party notices are in `CREDITS.md`. Game assets remain their owners'; nothing from either game is redistributed.
