// SPDX-License-Identifier: GPL-3.0-or-later
// The code mods' panels (mod API version 5, nxrt/mod_api.h add_panel; EmblemWeave's version 4): services/mods_dll.cpp keeps them, the
// overlay draws them in its Mods window ([gfx] mods_key) and the menu on its Mods tab (gfx/overlay.cpp draw_mod_panels).
#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "nxrt/mod_api.h"

namespace nxrt::services::modapi {

struct PanelInfo {
    std::string title;           // as the mod gave it
    std::string mod;             // the mod that added it (folder/dll), for the tooltip
    NxModPanelFn fn = nullptr;
    void* user = nullptr;
};

// The panels of the mods that started, in the order added (a copy: any thread)
std::vector<PanelInfo> panels();
// Whether there is any (cheap: the menu asks every frame)
bool has_panels();

// The NxModApi member after free_mem (open_list here, add_panel in EmblemWeave; mod_api.h "Two version 4s"): open_list when a is the
// calling game thread's Ctx, add_panel otherwise. What every mod's api->open_list / api->add_panel points to.
int list_or_panel(void* a, void* b, void* c);

// This runtime's named interfaces (version 6): crest.list, crest.hud. load_dll_mods calls it before any mod loads; any later call does nothing.
void register_interfaces();

// The mods' info cards ("crest.hud", services/mod_hud.cpp): one per mod, drawn by the overlay (gfx/overlay.cpp draw_hud_card)
struct HudCard {
    std::string title, footer;
    std::vector<std::pair<std::string, std::string>> rows;   // label, value
    uint64_t serial = 0;         // changes with every show(), so the overlay restarts its fade-in
};
std::vector<HudCard> hud_cards();     // the cards on screen, oldest first (a copy: any thread)
bool has_hud();                       // whether there is any (cheap: the overlay asks every frame)
const NxModHudApi* hud_api();         // the table "crest.hud" answers
void hud_forget(const NxModApi* api); // a declining mod's card goes with it

// The overlay says whether a panel is on screen (api->panel_visible)
void set_panel_visible(bool visible);

}  // namespace nxrt::services::modapi
