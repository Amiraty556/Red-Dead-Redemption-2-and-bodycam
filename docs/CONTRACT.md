# Contract — Bodycam County

## Parties

- **Host:** Red Dead Redemption 2 (RAGE), story mode, one process.
- **Companion:** Bodycam (UE5), installed on the same PC. **Not running and not hooked** while the mod plays.

## What crosses

One read, at world-ready:

| Direction | What | How | When |
|---|---|---|---|
| Bodycam → RDR2 | the set of weapon folder names under `BodycamWeapons/Guns/` | open `Manifest_UFSFiles_Win64.txt` read-only, scan for the prefix, count unique names | once per RDR2 session, after the player ped exists |

Nothing crosses the other way. No files are written to the Bodycam folder. No shared memory, sockets, pipes or window messages. No process is opened for writing, and no Bodycam code runs.

## Ownership and units

- RDR2 owns the player, camera, peds, weapons and world at all times. Bodycam never owns the player because it never runs.
- The only value taken from Bodycam is a count and a list of folder names; there are no units, axes or timestamps to convert.
- The count is informational: the HUD shows it, the loadout mapping in `sheets/weapons.json` is fixed and ships with the mod.

## Failure and lifecycle

- Install not found → `NOT_FOUND`, HUD `BODYCAM LINK // OFFLINE`, everything else still runs.
- Manifest unreadable → `MANIFEST_UNREADABLE`, same fallback.
- The manifest is read once; no handle is held after the read.
- If the player uninstalls Bodycam later, the next session simply reports offline. No save data depends on it.

## Safety

- RDR2 Online: the mod checks the game's session flag and idles. It is built and supported for story mode only.
- Bodycam: never launched, never injected, never modified. Reading its manifest offline is the whole integration.
- No guest assets are copied, converted or shipped. RDR2's own models and audio are used.
