// SPDX-License-Identifier: GPL-3.0-or-later
// Fire Emblem: Fortune's Weave: the battery profile ([power] battery_profile, off by default). On a handheld PC (the ROG Ally X) the game
// follows the power source while it runs: unplugged, gameplay is held at [power] battery_fps (40 by default) at the right speed, dynamic
// resolution aims at that rate instead of the plugged-in one, and the render scale can drop to [power] battery_render_ratio; plugged in
// again, the EshmelWeave.ini values (fps60 / fps120, dynres_target, render_ratio) are back. Nothing in EshmelWeave.ini is written: the battery values
// are applied to the running game only, through the same live paths as the F1 menu (play_set_rate, backend_dynres_set, res_live_apply).
//
// Why 40: on a 120 Hz panel 40 fps is every third refresh (even frame times, as 30 and 60 are), it looks far closer to 60 than 30 does,
// and it cuts the GPU's frames by a third from 60. The game's rate rule is generic (the step is 60 / target, the frame-rate fixes scale by
// the step taken, Crest_frame.cpp), and Crest_play.cpp raises the game's display rate to 120 for it as fps120 does, so menus keep 60.
//
// A thread reads the power source every 2 s (GetSystemPowerStatus; on Linux /sys/class/power_supply) and a change must hold for two reads
// before it counts, so a loose plug does not flip the game back and forth; the main thread applies it at its next frame (power_frame). A
// PC without a battery, or an unknown power source, counts as plugged in.
#include "Crest_game.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>

#if defined(_WIN32)
#include <windows.h>
#else
#include <dirent.h>
#include <unistd.h>
#endif

#include "nxrt/config.h"
#include "nxrt/log.h"
#include "nxrt/nvn_backend.h"

namespace nxrt::games::Crest {
namespace {

constexpr const char* kTag = "power";

enum Source { kUnknown = -1, kMains = 0, kBattery = 1 };

struct State {
    bool on = false;               // [power] battery_profile
    bool always = false;           // battery_profile = always
    int battery_fps = 40;          // [power] battery_fps: 30, 40 or 60
    double battery_ratio = 0.0;    // [power] battery_render_ratio: 0 keeps the render scale
    std::atomic<int> want{kMains};       // the power source the thread settled on
    std::atomic<bool> battery{false};    // the battery values are in force (main thread writes)
    std::atomic<bool> run{false};
    std::string ratio_before;      // render_ratio as it was when the battery values went in (main thread)
    bool ratio_changed = false;
};

State& st() {
    static State s;
    return s;
}

int read_source() {
#if defined(_WIN32)
    SYSTEM_POWER_STATUS ps{};
    if (!GetSystemPowerStatus(&ps)) return kUnknown;
    if (ps.BatteryFlag == 128) return kMains;   // no system battery: a desktop
    return ps.ACLineStatus == 0 ? kBattery : ps.ACLineStatus == 1 ? kMains : kUnknown;
#else
    // /sys/class/power_supply/<name>/type is "Mains" for the charger; its "online" is 1 while plugged in
    DIR* d = opendir("/sys/class/power_supply");
    if (!d) return kUnknown;
    int found = kUnknown;
    while (dirent* e = readdir(d)) {
        if (e->d_name[0] == '.') continue;
        const std::string dir = std::string("/sys/class/power_supply/") + e->d_name;
        char type[32] = {}, online[8] = {};
        if (FILE* f = std::fopen((dir + "/type").c_str(), "r")) {
            if (!std::fgets(type, sizeof type, f)) type[0] = 0;
            std::fclose(f);
        }
        if (std::string(type).rfind("Mains", 0) != 0) continue;
        if (FILE* f = std::fopen((dir + "/online").c_str(), "r")) {
            if (std::fgets(online, sizeof online, f)) found = online[0] == '1' ? kMains : (found == kMains ? kMains : kBattery);
            std::fclose(f);
        }
    }
    closedir(d);
    return found;
#endif
}

void power_thread() {
    State& s = st();
    int last = kUnknown;
    while (s.run.load(std::memory_order_relaxed)) {
        int now = read_source();
        if (now == kUnknown) now = kMains;
        if (now == last && s.want.load(std::memory_order_relaxed) != now) s.want.store(now, std::memory_order_relaxed);
        last = now;
#if defined(_WIN32)
        Sleep(2000);
#else
        usleep(2000 * 1000);
#endif
    }
}

// The gameplay rate EshmelWeave.ini asks for (as the menu's live_rate reads it).
int ini_rate() {
    return config_get_bool("fefw", "fps240", false) ? 240 : config_get_bool("fefw", "fps120", false) ? 120 : config_get_bool("fefw", "fps60", false) ? 60 : 30;
}

void apply(bool battery) {
    State& s = st();
    const int ini = ini_rate();
    s.battery.store(battery, std::memory_order_relaxed);
    const int r = power_rate(ini);   // reads s.battery
    // written into the running game only in gameplay (the game's own target there is 30): menus and the title keep 60, and gameplay takes
    // the new rate when it stores its target again (Crest_play.cpp hook_gameplay_target)
    play_set_rate(r, frame_info().native == 30);
    // dynamic resolution aims at the rate the game runs at: on battery a target above it would only cut the picture
    const double target = config_get_double("nvn", "dynres_target", 0.0);
    double dyn = target;
    if (target > 0.0) {
        dyn = battery ? std::min(target, static_cast<double>(r)) : target;
        nxrt::nvn::backend_dynres_set(dyn, 0.0, -1.0);   // 0 / -1: the lowest scale and the least gain as they are
    }
    // the render scale: only lowered, and put back to the value it had (the one a player may have chosen in the menu meanwhile wins).
    // [fefw] render = WxH wins over render_ratio: nothing to lower then.
    const char* scale_note = "";
    if (s.battery_ratio > 0.0 && config_get_str("fefw", "render", "").empty()) {
        if (battery) {
            const std::string now = config_get_str("fefw", "render_ratio", "0");
            const double v = std::atof(now.c_str());
            const double cur = v > 0.0 ? v : 0.5;   // 0: each render config's own, 0.5 per side
            scale_note = ", render scale kept (already at or under the battery one)";
            if (s.battery_ratio < cur - 0.005) {
                scale_note = ", render scale lowered";
                s.ratio_before = now;
                char v[32];
                std::snprintf(v, sizeof v, "%.2f", s.battery_ratio);
                config_set("fefw", "render_ratio", v);   // in memory only: EshmelWeave.ini keeps the player's value
                s.ratio_changed = true;
                res_live_apply(false);
            }
        } else if (s.ratio_changed) {
            char v[32];
            std::snprintf(v, sizeof v, "%.2f", s.battery_ratio);
            scale_note = ", render scale left as the menu set it";
            if (std::abs(config_get_double("fefw", "render_ratio", 0.0) - s.battery_ratio) < 0.005) {   // not changed in the menu since
                config_set("fefw", "render_ratio", s.ratio_before.c_str());
                res_live_apply(false);
                scale_note = ", render scale back";
            }
            s.ratio_changed = false;
        }
    }
    NXLOG_I(kTag, "%s: gameplay at %d fps (EshmelWeave.ini %d)%s%s", battery ? "on battery" : "plugged in", r, ini,
            target > 0.0 ? (std::string(", dynamic resolution target ") + std::to_string(static_cast<int>(dyn))).c_str() : "", scale_note);
}

}  // namespace

void power_install() {
    State& s = st();
    // `always`: the battery values all the time, plugged in or not (the launcher's Medium profile, for a quiet low-power mode such as
    // Armoury Crate's Silent, which can't hold 60). The power source is not read then.
    std::string mode = config_get_str("power", "battery_profile", "");
    for (char& c : mode) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    const bool always = mode == "always";
    s.always = always;
    s.on = always || config_get_bool("power", "battery_profile", false);
    const int64_t fps = config_get_int("power", "battery_fps", 40);
    s.battery_fps = fps < 40 ? 30 : fps < 60 ? 40 : 60;   // rounded down to a rate the game paces evenly
    s.battery_ratio = std::clamp(config_get_double("power", "battery_render_ratio", 0.0), 0.0, 1.0);
    if (s.battery_ratio > 0.0 && s.battery_ratio < 0.5) s.battery_ratio = 0.5;
    if (!s.on) return;
    if (always) {
        s.want.store(kBattery);
        NXLOG_I(kTag, "battery profile always on: gameplay at %d fps%s, plugged in or not", s.battery_fps,
                s.battery_ratio > 0.0 ? (std::string(", render scale ") + std::to_string(static_cast<int>(std::lround(s.battery_ratio * 100))) + "%").c_str() : "");
        return;
    }
    const int first = read_source();
    s.want.store(first == kBattery ? kBattery : kMains);
    NXLOG_I(kTag, "battery profile on: unplugged, gameplay at %d fps%s; now %s", s.battery_fps,
            s.battery_ratio > 0.0 ? (std::string(", render scale ") + std::to_string(static_cast<int>(std::lround(s.battery_ratio * 100))) + "%").c_str() : "",
            first == kBattery ? "on battery" : first == kMains ? "plugged in" : "power source unknown (taken as plugged in)");
    if (!s.run.exchange(true)) std::thread(power_thread).detach();
}

void power_remove() { st().run.store(false); }

// Main thread, once per presented frame: a settled change of the power source is applied here.
void power_frame() {
    State& s = st();
    if (!s.on) return;
    const bool want = s.want.load(std::memory_order_relaxed) == kBattery;
    if (want != s.battery.load(std::memory_order_relaxed)) apply(want);
}

int power_rate(int ini_rate) {
    const State& s = st();
    if (!s.on || !s.battery.load(std::memory_order_relaxed)) return ini_rate;
    return std::min(ini_rate, s.battery_fps);
}

PowerInfo power_info() {
    const State& s = st();
    PowerInfo i;
    i.on = s.on;
    i.battery = s.on && s.battery.load(std::memory_order_relaxed);
    i.battery_fps = s.battery_fps;
    i.always = s.on && s.always;
    return i;
}

}  // namespace nxrt::games::Crest
