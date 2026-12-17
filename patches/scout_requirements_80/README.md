# scout_requirements_80: recruitment requirements cut by 80%

A data patch for update 131072, built on the player's PC from their own game files. Every row of the recruitment table
(`GameData/Reliance.bin`, sheet スカウト: one row per recruitable and story route) asks for a support level with the
leader, a fame level and, for some recruitables, an amount of gold or of an item. The patch keeps 20% of each, rounded up,
and never lowers a requirement that was not 0 below 1:

| Requirement | After the patch |
|---|---|
| Support level (支援レベル) | 1, the starting level (0 support points), for every recruitable |
| Fame level (名声レベル) | 1 or 2 |
| Gold (必要数, money recruitments) | a fifth, rounded up |
| Item count (必要数, item recruitments) | 1 or 2 |

Not changed: which item is asked for, the story flags that make a character recruitable, and the negotiation difficulty
(交渉難易度).

## Build and install
No game data is kept in this repo, so build the patch from your own file (Python 3):

```
python make_ips.py <crest>\game\nup_dump\base\romfs\GameData\Reliance.bin
```

Use the RomFS folder your game reads (`[fs] romfs` in `EshmelWeave.ini`; for a `.nup` with the update that is
`nup_dump/updates/131072/romfs`). The mods package's `build_patch.py` (`make_ips.cmd`) finds it by itself. The script
checks the table's layout and its row count for update 131072, and writes `romfs_ext\GameData\Reliance.bin.ips` next to
itself. `--percent N` cuts by another amount.

Copy that `romfs_ext` folder into `mods\scout_requirements_80\` next to the launcher, so the patch sits at
`mods\scout_requirements_80\romfs_ext\GameData\Reliance.bin.ips`. It is read at each start: no Set up needed. To turn it off,
rename the folder to start with `-` or switch it off in the launcher's Mods page.

An IPS writes at fixed offsets and has no version check: don't combine it with a mod that replaces `Reliance.bin`, and
rebuild it for another game version.
