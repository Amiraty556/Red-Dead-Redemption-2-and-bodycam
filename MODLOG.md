# MODLOG — Bodycam County

## 2026-12-01 — route and first slice

**Idea.** Walk Red Dead Redemption 2's towns through a bodycam: Bodycam's first-person framing and weapon roster, RDR2's world and guns.

**Route.** Pattern 1 (port the look and the mechanic as host content) with the guest-roster read from the user's install, rather than Pattern 2 (passthrough). Bodycam is Unreal Engine 5 and RDR2 is RAGE: its gun meshes, textures, icons and audio cannot be loaded into RDR2, and running Bodycam alongside would add a second process and anti-cheat surface for no visual gain. The bodycam framing and the footage-review loop are reimplemented in RDR2; Bodycam contributes its weapon names and its close-quarters feel, read from the manifest the player already owns.

**Why not the heavier routes.** No decompilation or asset extraction is needed. No Bodycam runtime is hooked. The mod stays one ASI inside RDR2, offline, story mode only.

**Contract.** One-way, read-only link: at world-ready the mod finds the Bodycam install through Steam and reads `Manifest_UFSFiles_Win64.txt` for the `BodycamWeapons/Guns/` folder names. No writes, no IPC, no process injection into Bodycam, no assets copied. If the link fails, the mod still runs and the HUD shows `BODYCAM LINK // OFFLINE`. See `docs/CONTRACT.md`.

**First slice.** Forced first-person lens + REC overlay in RDR2 story mode, driven by the proven native-resolver and own-script-thread path. Then the dispatch loop: marker, two armed suspects, footage rating.

## Evidence so far

- ArthurContracts' log on RDR2 1.0.1491.50 proves the native resolver, own-thread registration, ticking, drawing and HUD stack resolve and run in story mode.
- Bodycam's manifest was found at `D:\SteamLibrary\steamapps\common\Bodycam\Manifest_UFSFiles_Win64.txt`; 56 weapon folders were parsed. The runtime reads the player's own count.
- `BodycamCounty.asi` builds clean with MinGW-w64 + static MinHook (1.3 MB).
- In-game test of **this** plugin: pending (`test_release`). Until it passes, the README says "targets 1.0.1491.50", not "tested".

## Decisions

- RDR2 is the host; Bodycam is a required companion, read from the player's install.
- Story mode only; the mod idles when Red Dead Online is detected.
- Ultimate ASI Loader; no Script Hook RDR2 dependency.
- RDR2's own peds, weapons and audio; no Bodycam assets shipped.
- Keys: `F5` shift, `F6` request call, `F7` bodycam toggle, `F8` close call.

## Known limits

- No Bodycam gun models, icons or audio: UE5 assets cannot load in RAGE, and extracting them would violate the "no guest assets" rule.
- No multiplayer and no Red Dead Online support.
- The encounter is a v1 loop, not a mission pack: two suspects near the call point, one rating, no voice acting.
- Pattern set is proven on 1.0.1491.50; other builds log a miss and idle rather than crash.

## Next

1. `test_release` on the creator's PC (needs approval to launch RDR2).
2. Fix anything the test finds; update this log and the README with the real build tested.
3. Capture a real screenshot/clip, add it to the Melty listing.
4. Ask the creator for the license/remix choice, then publish.
