# Eshmel Weave mods 0.2.1

Five mods for Fire Emblem: Fortune's Weave (update 131072), in one zip: `EshmelWeave-mods-0.2.1.zip`. They contain no game files:
the code patches are addresses with our own instructions, the gift-info and growth-info DLLs are built from `mods/` in this repository, and the
recruitment patch is built on your PC from your own game file.

| Mod | What it does | After installing |
|---|---|---|
| `levelup_min_stats` | At least 5 stats rise on every level-up. | Set up |
| `exam_no_level_penalty` | Class exams ignore the unit's level: no lower pass rate below the ideal level. | Set up |
| `gift-info` | Favourite gifts and support gain for the character you talk to, on an on-screen card (needs Eshmel Weave 0.2.0; on Crest only in the F8 Mods panel). | Restart the game |
| `growth-info` | Growth rates in the unit's class and in the class under the cursor, on the class change and class exam screens, on an on-screen card (same runtime note as gift-info); and in the character window, stats coloured by the class (green: it raises that growth, red: it lowers it). | Set up (for the colours) |
| `scout_requirements_80` | Recruitment requirements (support, fame, gold, items) cut by 80%. | Run `make_ips.cmd` once |

## Changes since 0.2.0
The mods are the same as in 0.2.0. The package README now asks you to delete copies of these mods kept under other folder
names (for example `Exam No Level Penalty`), so no patch loads twice.

## Install
1. Extract the zip into the folder with `EshmelWeave-launcher.exe`, so the mods land in its `mods\` folder.
2. For the recruitment mod, double-click `mods\scout_requirements_80\make_ips.cmd` once (or drag your `romfs\GameData\Reliance.bin`
   onto it). It reads the file the game uses (`[fs] romfs` in EshmelWeave.ini) and writes `romfs_ext\GameData\Reliance.bin.ips` next to
   itself. On Linux or the Steam Deck: `tools/python/bin/python3 mods/scout_requirements_80/build_patch.py`.
3. Press Set up in the launcher.
4. Switch mods on or off on the launcher's Mods page or in the game's DLC / Mods menu.

## Notes
- The recruitment patch writes at fixed offsets: don't combine it with another mod that replaces `Reliance.bin`.
- gift-info and growth-info follow the game's language: English text and names in an English game, Spanish in a Spanish one
  (`language = USes` in their ini picks one by hand).
- A DLL mod runs with the same rights as the game. Get it only from this repository's releases.
- Source: `patches/` and `mods/` at the tag `mods-v0.2.1`. GPL-3.0.

---

# Mods de Eshmel Weave 0.2.1 (español)

Cinco mods en un zip. No contienen archivos del juego.

Los mods son los mismos que en 0.2.0. Si tenías copias en carpetas con otro nombre (por ejemplo `Exam No Level Penalty`), bórralas.

- `levelup_min_stats`: al menos 5 estadísticas suben en cada nivel (requiere Set up).
- `exam_no_level_penalty`: los exámenes de clase ignoran el nivel de la unidad (requiere Set up).
- `gift-info`: regalos favoritos y apoyo del personaje con el que hablas, en una tarjeta en pantalla (requiere Eshmel Weave 0.2.0).
- `growth-info`: ritmo de mejora de la unidad en su clase y en la clase del cursor, en las pantallas de cambio de clase y examen (requiere Eshmel Weave 0.2.0 para la tarjeta), y estadísticas coloreadas por la clase en la ventana del personaje (requiere Set up).
- `scout_requirements_80`: requisitos de reclutamiento -80%. Ejecuta `make_ips.cmd` una vez; genera el parche desde tu propio archivo.

Instalación: extrae el zip en la carpeta de `EshmelWeave-launcher.exe`, ejecuta `make_ips.cmd` para el reclutamiento y pulsa Set up.
