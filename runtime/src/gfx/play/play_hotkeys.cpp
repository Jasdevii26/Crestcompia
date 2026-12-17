// SPDX-License-Identifier: GPL-3.0-or-later
// The [hotkeys] section of controls.ini and the fast-forward state (play_hotkeys.h).
#include "play_hotkeys.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdlib>

namespace nxrt::play {

namespace {

std::string lower_trim(const std::string& v) {
    size_t a = 0, b = v.size();
    while (a < b && std::isspace(static_cast<unsigned char>(v[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(v[b - 1]))) --b;
    std::string s = v.substr(a, b - a);
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

constexpr const char* kNames[kHotCount] = {"fast_forward_hold", "fast_forward_toggle", "menu", "fps_counter", "screenshot"};
constexpr const char* kLabels[kHotCount] = {"Fast forward (hold)", "Fast forward (on / off)", "Open or close this menu", "Frame rate counter",
                                            "Screenshot"};

// SDL3 SDL_GamepadButton values (play.cpp static_asserts them against SDL's header). The face buttons, shoulders, triggers, Start and the
// d-pad are left out: the game needs them all. Guide is left out too: Windows and the handheld's software take it. So is View / Back: it is
// Minus, half of the F1 menu's pad chord (Minus + Plus), the only way into the menu on a handheld without a keyboard.
constexpr HotPadButton kPad[] = {
    {17, "left_paddle1", "Left back paddle 1 (Elite P3, Edge LB, L4)"},
    {16, "right_paddle1", "Right back paddle 1 (Elite P1, Edge RB, R4)"},
    {19, "left_paddle2", "Left back paddle 2 (Elite P4, L5)"},
    {18, "right_paddle2", "Right back paddle 2 (Elite P2, R5)"},
    {15, "misc1", "Share / capture / mic button"},
    {20, "touchpad", "Touchpad click"},
    {7, "left_stick", "Left stick click"},
    {8, "right_stick", "Right stick click"},
};
constexpr int kPadCount = static_cast<int>(sizeof kPad / sizeof kPad[0]);

}  // namespace

const char* hot_name(Hot h) { return static_cast<int>(h) < kHotCount ? kNames[static_cast<int>(h)] : ""; }
const char* hot_label(Hot h) { return static_cast<int>(h) < kHotCount ? kLabels[static_cast<int>(h)] : ""; }

const HotPadButton* hot_pad_buttons(int* count) {
    if (count) *count = kPadCount;
    return kPad;
}

const char* hot_pad_name(int sdl) {
    for (const HotPadButton& b : kPad)
        if (b.sdl == sdl) return b.name;
    return "";
}

bool parse_hot_pad(const std::string& name, int* sdl) {
    std::string n = lower_trim(name);
    for (char& c : n)
        if (c == '-' || c == ' ') c = '_';
    if (n.empty() || n == "none") {
        *sdl = kHotPadNone;
        return true;
    }
    for (const HotPadButton& b : kPad) {
        if (n == b.name) {
            *sdl = b.sdl;
            return true;
        }
    }
    return false;
}

bool hotkeys_apply(const std::string& key, const std::string& value, HotkeySettings* s, bool* known, std::string* msg) {
    *known = true;
    const std::string k = lower_trim(key);
    const std::string v = lower_trim(value);
    if (k == "fast_forward_speed") {
        errno = 0;
        char* end = nullptr;
        const long long x = v.empty() ? -1 : std::strtoll(v.c_str(), &end, 10);
        if (v.empty() || errno != 0 || end != v.c_str() + v.size() || !(x == 0 || (x >= 2 && x <= 8))) {
            *msg = "fast_forward_speed must be 0 (unlimited) or 2..8, got '" + value + "'";
            return false;
        }
        s->ff_speed = static_cast<int>(x);
        return true;
    }
    for (int i = 0; i < kHotCount; ++i) {
        const std::string name = kNames[i];
        if (k == name) {
            if (v.empty() || v == "none") {
                s->key[i] = InputId{};
                return true;
            }
            InputId id;
            if (!parse_input(value, &id) || id.kind != InKind::Key) {
                *msg = k + " must be a keyboard key or none, got '" + value + "'";
                return false;
            }
            s->key[i] = id;
            return true;
        }
        if (k == name + "_pad") {
            int b = kHotPadNone;
            if (!parse_hot_pad(value, &b)) {
                *msg = k + " must be none or a controller button (left_paddle1, right_paddle1, left_paddle2, right_paddle2, misc1, touchpad, left_stick, "
                       "right_stick), got '" + value + "'";
                return false;
            }
            s->pad[i] = b;
            return true;
        }
    }
    *known = false;
    return true;
}

void hotkeys_format(const HotkeySettings& s, std::string* out) {
    auto kv = [out](const std::string& k, const std::string& v) { *out += k + " = " + v + "\n"; };
    for (int i = 0; i < kHotCount; ++i) {
        const std::string key = s.key[i].kind == InKind::Key ? input_name(s.key[i]) : std::string();
        kv(kNames[i], key.empty() ? "none" : key);
        const char* pad = hot_pad_name(s.pad[i]);
        kv(std::string(kNames[i]) + "_pad", *pad ? pad : "none");
    }
    kv("fast_forward_speed", std::to_string(s.ff_speed == 0 ? 0 : std::clamp(s.ff_speed, 2, 8)));
}

double hot_ff_factor(int ff_speed) { return ff_speed == 0 ? 0.0 : static_cast<double>(std::clamp(ff_speed, 2, 8)); }

}  // namespace nxrt::play
