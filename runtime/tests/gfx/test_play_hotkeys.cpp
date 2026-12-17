// SPDX-License-Identifier: GPL-3.0-or-later
// The [hotkeys] section of controls.ini (src/gfx/play/play_hotkeys.cpp): defaults (nothing bound), reading, writing, bad values, the
// fast-forward state.
#include <string>
#include <vector>

#include "play/play_hotkeys.h"
#include "play/play_types.h"
#include "test_framework.h"
NXTEST_GROUP(play_hotkeys)

namespace {
using namespace nxrt::play;
}

NXTEST(defaults_bind_nothing) {
    const Settings s = default_settings();
    for (int i = 0; i < kHotCount; ++i) {
        CHECK(s.hotkeys.key[i].kind == InKind::None);
        CHECK_EQ(s.hotkeys.pad[i], kHotPadNone);
    }
    CHECK_EQ(s.hotkeys.ff_speed, 3);
}

NXTEST(read_and_write) {
    Settings s;
    std::string err;
    REQUIRE(parse_settings("[hotkeys]\nfast_forward_hold = F9\nFast_Forward_Toggle_Pad = Left-Paddle1\nmenu = F10\nscreenshot_pad = misc1\n"
                           "fast_forward_speed = 0\n",
                           &s, &err));
    CHECK(s.hotkeys.key[static_cast<int>(Hot::FastForwardHold)].kind == InKind::Key);
    CHECK_EQ(input_name(s.hotkeys.key[static_cast<int>(Hot::FastForwardHold)]), std::string("F9"));
    CHECK_EQ(input_name(s.hotkeys.key[static_cast<int>(Hot::Menu)]), std::string("F10"));
    CHECK_EQ(s.hotkeys.pad[static_cast<int>(Hot::FastForwardToggle)], 17);   // SDL_GAMEPAD_BUTTON_LEFT_PADDLE1
    CHECK_EQ(s.hotkeys.pad[static_cast<int>(Hot::Screenshot)], 15);          // SDL_GAMEPAD_BUTTON_MISC1
    CHECK_EQ(s.hotkeys.ff_speed, 0);
    const std::string text = format_settings(s);
    CHECK(text.find("[hotkeys]\nfast_forward_hold = F9\nfast_forward_hold_pad = none\nfast_forward_toggle = none\n"
                    "fast_forward_toggle_pad = left_paddle1\n") != std::string::npos);
    CHECK(text.find("fast_forward_speed = 0\n") != std::string::npos);
    Settings back;
    REQUIRE(parse_settings(text, &back, &err));
    for (int i = 0; i < kHotCount; ++i) {
        CHECK(back.hotkeys.key[i] == s.hotkeys.key[i]);
        CHECK_EQ(back.hotkeys.pad[i], s.hotkeys.pad[i]);
    }
    CHECK_EQ(back.hotkeys.ff_speed, 0);
}

NXTEST(bad_values) {
    Settings s;
    std::string err;
    CHECK(!parse_settings("[hotkeys]\nmenu = Mouse1\n", &s, &err));             // keys only
    CHECK(!parse_settings("[hotkeys]\nmenu_pad = guide\n", &s, &err));           // not offered
    CHECK(!parse_settings("[hotkeys]\nmenu_pad = back\n", &s, &err));            // half of the menu's pad chord
    CHECK(!parse_settings("[hotkeys]\nfast_forward_speed = 1\n", &s, &err));
    CHECK(!parse_settings("[hotkeys]\nfast_forward_speed = 9\n", &s, &err));
    std::vector<std::string> warnings;
    REQUIRE(parse_settings("[hotkeys]\nrewind = F5\n", &s, &err, &warnings));   // an unknown key is a warning
    CHECK(!warnings.empty());
}

NXTEST(fast_forward_state) {
    FastForward f;
    CHECK(!f.active());
    f.hold(true);
    CHECK(f.active());
    f.hold(false);
    CHECK(!f.active());
    f.toggle();
    CHECK(f.active());
    f.hold(true);
    f.hold(false);
    CHECK(f.active());   // a hold does not end a toggle
    f.untoggle();
    CHECK(!f.active());
    CHECK_EQ(hot_ff_factor(0), 0.0);
    CHECK_EQ(hot_ff_factor(4), 4.0);
    CHECK_EQ(hot_ff_factor(20), 8.0);
}
