// SPDX-License-Identifier: GPL-3.0-or-later
// PC shortcuts: the [hotkeys] section of controls.ini (HotkeySettings in play_types.h) and the fast-forward state. No SDL calls and no game
// state, so the launcher, the unit tests and play mode share it. play.cpp does the work (the keys and pad buttons, the frame limiter's speed,
// the present mode); the F1 menu's Controls tab edits the settings (games/Crest/Crest_menu.cpp).
//
//   [hotkeys]
//   fast_forward_hold   = none     the game runs faster while the key is held
//   fast_forward_toggle = none     each press turns fast forward on or off
//   menu                = none     opens or closes the F1 menu (the same as F1 or Minus + Plus)
//   fps_counter         = none     shows or hides the frame rate counter (the same as [fps] key)
//   screenshot          = none     writes the next frame as a PNG to the screenshots folder next to controls.ini
//   <name>_pad          = none     the same on a controller button: left_paddle1 right_paddle1 left_paddle2 right_paddle2 misc1 touchpad
//                                  left_stick right_stick (SDL's names; a button bound here no longer reaches the game). View / Back is not
//                                  offered: it is Minus, half of the menu's pad chord.
//   fast_forward_speed  = 3        2..8 times the game's own frame rate, 0 = as fast as the PC can go
//
// Keys are SDL scancode names, as in [bindings.*] ("F9", "Keypad 7"). Fast forward works because the game steps its logic by a fixed amount for
// every frame it presents when the frame comes on time (Crest_play.cpp): presenting k times as many frames runs it k times as fast. Nothing is
// bound by default: with an untouched file nothing changes.
#pragma once
#include <string>

#include "play_types.h"

namespace nxrt::play {

const char* hot_name(Hot h);                     // the file's word: "fast_forward_hold" "fast_forward_toggle" "menu" "fps_counter" "screenshot"
const char* hot_label(Hot h);                    // the menu's row label: "Fast forward (hold)" ...

// The controller buttons a shortcut can use, by SDL gamepad button index (SDL3's SDL_GamepadButton; play.cpp checks the values).
struct HotPadButton {
    int sdl;                                     // SDL_GamepadButton
    const char* name;                            // the file's word: "left_paddle1"
    const char* label;                           // the menu's label: "Left back paddle 1 (P3 / L4)"
};
const HotPadButton* hot_pad_buttons(int* count);
const char* hot_pad_name(int sdl);               // "" for kHotPadNone or a button not in the list
bool parse_hot_pad(const std::string& name, int* sdl);   // case-insensitive, '-' and ' ' equal '_'; "none" or "" = kHotPadNone

// One `key = value` of [hotkeys]. Returns false with *msg set for a bad value of one of these keys; *known is false (and the return true) for
// a key that is not one of them.
bool hotkeys_apply(const std::string& key, const std::string& value, HotkeySettings* s, bool* known, std::string* msg);
// Appends the section's lines ("key = value\n" each, no section header).
void hotkeys_format(const HotkeySettings& s, std::string* out);
// The frame limiter's speed factor for fast_forward_speed: 1 = normal (never returned), 0 = unlimited, else 2..8.
double hot_ff_factor(int ff_speed);

// The fast-forward state: on while a hold key or hold button is down, or after an odd number of toggle presses. Plain data, one owner thread.
class FastForward {
public:
    void hold(bool down) { hold_ = down; }
    void toggle() { toggled_ = !toggled_; }
    void untoggle() { toggled_ = false; }
    void reset() { hold_ = toggled_ = false; }
    bool active() const { return hold_ || toggled_; }
private:
    bool hold_ = false, toggled_ = false;
};

}  // namespace nxrt::play
