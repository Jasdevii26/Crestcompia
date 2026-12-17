# Gift info (code mod)

Shows, for the character you are talking to, the gifts they like and dislike, the other gifts of the categories they like and
dislike, their birthday, the support level their scout needs, and how many support points a favourite or a normal gift gives with each Flame
Lord, also as a share of the points each support level needs. A list of every recruitable character is below it.

On a Crest with the `crest.hud` interface (runtime/docs/MOD_INTERFACES.md), talking to a recruitable character also puts a card
on the screen in the style of the game's achievement messages: their favourite gifts, each with the support it gives with your
Flame Lord as a share of the first support level, any other gift, and what they dislike. Pick your Flame Lord once in the panel
(the mod can't tell which one you chose); the card can be switched off there. On an older Crest there is only the panel.

The panel: open the Mods window (F8), or on a controller the overlay (`[gfx] overlay_pad`, default Minus+Plus, on an Xbox
pad View+Menu) and its **Mods** tab. While you are in a conversation the panel shows that character; afterwards it keeps the
last one. The mod changes nothing in the game.

Everything it shows is read from your own game files when the game starts (GameData Person, Profile, Item, Reliance, Variable
and Growth, and the names in `Msg/<language>`); nothing from the game is in this folder. It works only on the build Crest
targets (update 131072): on any other it declines, and the log says so.

## Build

- Linux or MSYS2 with MinGW-w64: `bash mods/gift-info/build.sh` (needs `x86_64-w64-mingw32-gcc`; `CC=` picks another compiler).
- Windows with LLVM and the Visual Studio build tools (the tools Set up uses), from a developer prompt: `mods\gift-info\build.cmd`.

Both write `out/gift-info/exefs/gift_info.dll`.

## Install

Copy the `gift-info` folder from `out/` into the game's `mods` folder, so that the DLL is at
`mods/gift-info/exefs/gift_info.dll`. No Set up is needed: the mod uses no hook sites. Code mods must be allowed
(`[fs] dll_mods`, on by default).

Names and the mod's own text follow the game's language (English for an English game, Spanish for a Spanish one; other languages
get English text and, where the mod knows the game's folder for them, the game's names). That needs a Crest with the `crest.system` interface (Eshmel Weave 0.2.0); on an older one
the mod uses English. To choose another, put a `gift_info.ini` in `mods/gift-info/` with, for example, `language = USes` (the
folder under `Msg/`; a `lang` line from an earlier version is ignored). The panel writes the same file when you pick a Flame Lord (`lord = 0` to `3`) or switch the card off
(`bubble = 0`).

## What the numbers mean

- Base points per gift (Variable.bin): favourite, normal, disliked and birthday.
- Times the affinity between the Flame Lord and the character (Reliance.bin), using the game's multipliers for affinity 1 to 4.
  The game's support function applies that multiplier when its caller asks for it; that the gift path asks is likely but not
  confirmed.
- Shares are of the points each level needs (Growth.bin, group of the support levels).
- Whether a gift from a liked category (not on the favourites list) counts as a favourite is not confirmed, so the panel lists
  those gifts without a number.
- Later in the story some characters' favourites change; the panel lists those lists too.

## How it follows the conversation

`gift_info.c` reads three places of the game's memory, checked against the build's code at start: the talk menu's singleton
(set while the talk menu exists, cleared by its destructor), the character record it holds, and that record's identifier, the
same field the game's own gift check reads. It reads them once per frame on the main thread and never writes game memory.
