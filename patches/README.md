# Patches for update 131072 (main build ID DB93B0125F4850601D61C3EDDE012F8EB2ECFE77)

Each folder is a mod. Code patches: copy it into `mods\` next to the launcher (`mods\<name>\exefs\<file>.pchtxt`) and press **Set up**;
fefw_build.py applies exefs patches when it builds the game (see the README's Mods section). The same files work on
emulators that load exefs patches.

| Mod | Address | Change | Effect |
|---|---|---|---|
| `levelup_min_stats` | 0x8ce1e8, 0x8ce1f4, 0x8ce934, 0x8ce944 | `ldrb w20/w8, [x8, #0x21b]` and `[x8, #0x21a]` -> `mov w20/w8, #5` | At least 5 stats rise on every level-up (5 points with fixed growths). The game's own minimum per level-up (a byte of the character data) becomes 5: with random growths it rerolls up to 3 times and then raises the missing stats itself. Stats at their cap or with 0% growth still don't rise. The file sits outside `exefs/` here (the repo ignores `exefs/` folders): copy it to `mods\levelup_min_stats\exefs\`. The pchtxt says how to use another number. |
| `levelup_random_seed` | 0x8ce64c | `ldr w19, [x0, #0x1c0]` -> `mrs x19, cntpct_el0` | The random level-up roll is seeded from the system tick instead of the unit's saved seed, so reloading (or rewinding) before a level-up rolls new stats. Fixed growth and combat RNG are unchanged. |
| `unitinfo_animal_crashfix` | 0x1703498 | `csel x8, xzr, x22, eq` -> `mov x8, x22` | The unit detail page no longer reads through a null class pointer for a unit that has a mount while its class has no dismounted class (crash reading address 0x80, e.g. Io). |
| `exam_no_level_penalty` (`exam_no_level_penalty/exam_no_level_penalty.pchtxt`: copy it to `mods\exam_no_level_penalty\exefs\`, as the mods package does) | 0x96a708, 0x96a740 | `sub w1, w0, w8` -> `mov w1, wzr` (both) | Class exams (certification) ignore the unit's level: the pass rate no longer drops when the unit is below the exam's ideal level (x0.5 at 1 level short down to x0 at 6 or more). The rate then depends only on skill ranks and luck, as for a unit at the ideal level. A unit 6 or more levels short used to get 0% (the exam greyed out); it now gets its skill-and-luck rate too. The shown rate and the roll use the same function, so they still match. The file sits outside an `exefs/` folder because the repo ignores `exefs/` folders. |

The same changes as `recomp/games/fefw/main.sites` lines, for a build without exefs patch support:

```
patch 0x71008ce1e8 39486d14 528000b4
patch 0x71008ce1f4 39486914 528000b4
patch 0x71008ce934 39486d08 528000a8
patch 0x71008ce944 39486908 528000a8
patch 0x71008ce64c b941c013 d53be033
patch 0x7101703498 9a9603e8 aa1603e8
patch 0x710096a708 4b080001 2a1f03e1
patch 0x710096a740 4b080001 2a1f03e1
```

## Data patches

Data patches change game files, not code, and are read at each start (no Set up). None ships game data: each is built from
the player's own files.

| Mod | File | Effect |
|---|---|---|
| `scout_requirements_80` | `romfs_ext/GameData/Reliance.bin.ips` | Recruitment (scout) requirements cut by 80%: support level, fame level and the gold or item count each recruitable asks for keep 20%, rounded up. The player builds it from their own file with `make_ips.py`; no Set up needed. See its README. |
