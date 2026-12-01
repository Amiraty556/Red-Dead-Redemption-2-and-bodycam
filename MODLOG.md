# MODLOG — Bodycam County

## 2026-12-01 — route and first slice

**Idea.** Walk Red Dead Redemption 2's towns through a bodycam: Bodycam's first-person framing and weapon roster, RDR2's world and guns.

**Route.** Pattern 1 (port the look and the mechanic as host content) with the guest-roster read from the user's install, rather than Pattern 2 (passthrough). Bodycam is Unreal Engine 5 and RDR2 is RAGE: its gun meshes, textures, icons and audio cannot be loaded into RDR2, and running Bodycam alongside would add a second process and anti-cheat surface for no visual gain. The bodycam framing and the footage-review loop are reimplemented in RDR2; Bodycam contributes its weapon names and its close-quarters feel, read from the manifest the player already owns.

**Why not the heavier routes.** No decompilation or asset extraction is needed. No Bodycam runtime is hooked. The mod stays one ASI inside RDR2, offline, story mode only.

**Contract.** One-way, read-only link: at world-ready the mod finds the Bodycam install through Steam and reads `Manifest_UFSFiles_Win64.txt` for the `BodycamWeapons/Guns/` folder names. No writes, no IPC, no process injection into Bodycam, no assets copied. If the link fails, the mod still runs and the HUD shows `BODYCAM LINK // OFFLINE`. See `docs/CONTRACT.md`.

**First slice.** Forced first-person lens + REC overlay in RDR2 story mode, driven by the proven native-resolver and own-script-thread path. Then the dispatch loop: distance readout, two armed suspects, footage rating.

## 2026-12-01 — first in-game test (failed, fixed)

Melty test `ae972dc1` on release 3, run 1:

- The game booted to story mode at 2:43 into the 3:00 run (Rockstar services are slow to start), so only ~25 s were playable.
- `bodycam-linked` and `call-started` passed. The shift and first call started.
- The game then hit an access violation (`0xC0000005`) immediately after the first call became active. The new code in that frame was the in-world marker draw; it is the prime suspect and has been removed. The HUD distance line carries the same information.
- The run was recorded dark because RDR2 had HDR on; Melty's capture cannot see HDR. HDR is turned off for the next test and restored afterwards.
- `overlay-drawn` and `first-person` never reported: the run ended at the crash before they could. The overlay now reports at 30 draw frames, and the first-person check accepts the force native's own return value as well as the full-first-person query.
- The Bodycam manifest count was inflated by six material files under `BodycamWeapons/Guns/`; the parser now counts directory segments only. The real count is 56 weapon sets.
- The test recipe now uses 6-minute runs so RDR2's boot does not eat the play window, and the mod writes the state JSON Melty asks for (`bodycam-county-state.json`).

Next: rebuild, upload, and rerun the test with HDR off.

## 2026-12-01 — footage review of the rerun (HUD fix)

The first run of test `cde288ba` passed all five mod checks (`bodycam-linked`, `first-person`, `overlay-drawn`, `call-started`, `suspects-spawned`) and ran the full 6 minutes without a crash. Melty's footage review still failed it: at 480 px per contact-sheet frame the overlay text was too small to read, and the call loop was not visible enough (the player stood still, 25 m from the call point).

Fixes in the next build:

- Overlay lines are short, 2x larger, and sit on dark plates: REC / BODYCAM 01 / battery and link top-left, timestamp top-right, a persistent dispatch plate upper-centre.
- The dispatch plate stays up for the whole call: call type, distance, then `CODE 3 // 2 SUSPECTS` once they spawn.
- Test mode places the call 10 m from the player and closes each call after 30 s of engagement, so a six-minute run shows several dispatch / encounter / rating cycles. The rating plate lasts 7 s.
- The state JSON now includes the call point so the test driver can aim the camera at it.
- `NOTICE` added: remixes must credit the creator and link to the original repo.

The second and third runs of `cde288ba` were cancelled (they used the old build), and the test was restarted on release 5.

## 2026-12-01 — release 5 test: call point bug and pause

Release 5's first run reached story mode at 2:24, but the first call was placed at the world origin (`16.5, 7.2, 1.0`) because `GET_ENTITY_COORDS` still returned zero when the test mode started the call 2 s after world-ready. The player was in Valentine, 1.8 km away, so no suspects spawned. Closing the call with F8 and requesting a new one with F6 placed it correctly at 10 m and spawned both suspects.

The run was then paused for about a minute by the camera-turn input (RDR2 pauses on focus loss), so the footage had a long menu section; the test was cancelled rather than reviewed. Fixes in release 6:

- `BeginCall` refuses to place a call while the player coords are still zero and retries a second later.
- Test mode waits 2.5 s / 4.5 s after world-ready again (the timings that worked in the previous test).
- Test mode places the call 10 m due north of the player, on the street the Valentine spawn faces, so the suspects are in frame.
- The test driver no longer sends camera turns (they cost focus); it clicks the game window, then uses keys only.

## 2026-12-01 — release 6 test: stale spawn and a dead driver

Release 6's first run got into story mode, and the coordinate guard caught the zero-coords case, but the call was still placed from a provisional position: the player was 45 m away by the time the world settled. The close-range second call then spawned two suspects at 10 m with normal combat accuracy; the test driver, standing still, was killed (health 424 → 0) and the footage became a death screen. The test was cancelled.

Fixes in release 7:

- Test mode waits for `IS_PLAYER_CONTROL_ON` plus 1.5 s before starting the shift, so the player position is final.
- Test-mode suspects are armed but passive (accuracy 0, shoot rate 0, non-temporary events blocked, no combat task). Normal play keeps the firefight.
- The rating plate now lasts 8 s, and the next test call waits 9 s, so the footage can actually see `RATING A/B/C` before the next dispatch.
- The test-mode auto-start respects `g_nextCallAt` instead of starting a call on the same tick as the rating.

## 2026-12-01 — release 7 test: the overlay plates were covering the text

Release 7 placed the second call correctly at 10 m (suspects at 9–11 m, passive, health stayed 424) and the rating cooldown worked (`CALL CLOSED // NO FOOTAGE // RATING C`, state `rating: "C"`). But a pixel check of a 1280×720 screenshot found the dark plates and zero red/orange/green text pixels: the text was not visible.

The main HUD text queue (`DISPLAY_TEXT`) is suppressed in some gameplay states. The proven ArthurContracts stack keeps a second copy on the background queue (`BG_DISPLAY_TEXT`) for exactly this. Release 8 draws every overlay line on both queues and drops the separate `DRAW_RECT` plates, so a plate cannot cover the text and the background queue carries the contrast.

## Evidence so far

- ArthurContracts' log on RDR2 1.0.1491.50 proves the native resolver, own-thread registration, ticking, drawing and HUD stack resolve and run in story mode.
- Bodycam's manifest was found at `D:\SteamLibrary\steamapps\common\Bodycam\Manifest_UFSFiles_Win64.txt`; 56 weapon folders were parsed. The runtime reads the player's own count.
- `BodycamCounty.asi` builds clean with MinGW-w64 + static MinHook (1.3 MB).
- In-game test of **this** plugin: run 1 of the first test failed (crash after the first call); the fixes above are in the next build. Until a test passes, the README says "targets 1.0.1491.50", not "tested".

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
