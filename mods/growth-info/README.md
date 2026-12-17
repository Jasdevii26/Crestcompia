# Growth info (code mod)

Shows a unit's growth rates (the chance that each stat rises on a level-up) on the temple's class screens, **Cambiar de clase**
(class change) and **Examen de aptitud** (class exam). While the cursor is on a class, a card on the game's screen lists every stat
with the rate in the unit's current class, the rate in the class under the cursor and the difference:

```
Ritmo de mejora - <unit>
PV    45% -> 55%   +10
Fue   35% -> 45%   +10
Mag   20% -> 15%   -5
...   (all nine stats)
<current class> -> <class under the cursor>
```
(The numbers are only an example of the layout.)

On the unit's own class the card shows the current rates only. The same table is in the mod's panel: open the Mods window (F8), or
on a controller the overlay (`[gfx] overlay_pad`, default Minus+Plus, on an Xbox pad View+Menu) and its **Mods** tab. The panel
keeps the last class you looked at, and has the switch for the card. The mod changes nothing in the game.

The rates are the game's own: the mod asks the function the game's level-up uses (the character's personal rate, or the class's base
rate when the character has none, plus the class's modifier, plus skills and mount), for the unit and for the copy of the unit in
the new class that the class screen builds for its preview. The game's unit details also have a "Ritmo de mejora" view for the
current class; this mod adds the comparison while choosing a class.

The card needs a Crest with the `crest.hud` interface (runtime/docs/MOD_INTERFACES.md); on an older Crest there is only the panel.
It works only on the build Crest targets (update 131072): on any other it declines, and the log says so.

## Build

- Linux or MSYS2 with MinGW-w64: `bash mods/growth-info/build.sh` (needs `x86_64-w64-mingw32-gcc`; `CC=` picks another compiler).
- Windows with LLVM and the Visual Studio build tools (the tools Set up uses), from a developer prompt: `mods\growth-info\build.cmd`.

Both write `out/growth-info/exefs/growth_info.dll`.

## Install

Copy the `growth-info` folder from `out/` into the game's `mods` folder, so that the DLL is at
`mods/growth-info/exefs/growth_info.dll`. No Set up is needed: the mod uses no hook sites. Code mods must be allowed
(`[fs] dll_mods`, on by default).

Names come from `Msg/USes` (Latin American Spanish). For another language, put a `growth_info.ini` in `mods/growth-info/` with, for
example, `lang = USen`. The panel writes the same file when you switch the card off (`card = 0`).

## How it follows the class screens

The class list of both screens is one menu class of the game (the exam's list is derived from the class change list). Its function
that updates the info window for the item under the cursor sits in a vtable slot; the mod puts a function of its own in that slot
of both vtables (`make_function`, `make_writable`), which notes the menu and calls the game's function. Once per frame, on the main
thread, it checks that the menu still exists (its vtable is unchanged), reads the unit and the class under the cursor, and asks the
game's growth function for the rates when either changed. It never writes game memory besides those two vtable slots. Every
address it uses is checked against the build's code at start (`growth_info.c` lists them).

Nothing from the game is in this folder: the numbers are computed by the game at run time and the names are read from your own
`Msg/<language>` files (Job, Person, System) when the game starts.
