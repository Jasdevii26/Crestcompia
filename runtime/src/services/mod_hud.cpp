// SPDX-License-Identifier: GPL-3.0-or-later
// The code mods' info cards, "crest.hud" version 1 (nxrt/mod_api.h NxModHudApi, docs/MOD_INTERFACES.md): each mod keeps one card,
// identified by its own NxModApi table, and the overlay draws them (gfx/overlay.cpp draw_hud_card). show() and hide() may come from
// any thread; the overlay reads a copy each frame it draws.
#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstring>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "nxrt/mod_api.h"
#include "nxrt/mod_panels.h"

namespace nxrt::services::modapi {
namespace {

constexpr int kMaxRows = 16;
// version 1's NxModHudCard: the size a mod built for it passes (the struct may grow; older cards stay valid)
constexpr uint32_t kCardV1 = static_cast<uint32_t>(offsetof(NxModHudCard, footer) + sizeof(const char*));
constexpr size_t kMaxText = 200;   // bytes per text: a card is a few short lines

struct Entry {
    const NxModApi* api;
    HudCard card;
};

std::mutex g_mu;
std::vector<Entry> g_cards;
std::atomic<size_t> g_count{0};
uint64_t g_serial = 0;

std::string clip(const char* s) {
    if (!s) return {};
    std::string t(s, strnlen(s, kMaxText));
    if (t.size() == kMaxText) {   // cut: drop the last character, which may be half a UTF-8 sequence
        while (!t.empty() && (static_cast<unsigned char>(t.back()) & 0xC0) == 0x80) t.pop_back();
        if (!t.empty() && (static_cast<unsigned char>(t.back()) & 0x80)) t.pop_back();
    }
    return t;
}

int show(const NxModApi* api, const NxModHudCard* c) {
    if (!api || !c || c->size < kCardV1 || c->rows < 0 || (c->rows > 0 && !c->labels)) return 0;
    HudCard card;
    card.title = clip(c->title);
    card.footer = clip(c->footer);
    for (int i = 0; i < c->rows && i < kMaxRows; ++i)
        card.rows.emplace_back(clip(c->labels[i]), clip(c->values ? c->values[i] : nullptr));
    std::lock_guard<std::mutex> lk(g_mu);
    auto it = std::find_if(g_cards.begin(), g_cards.end(), [api](const Entry& e) { return e.api == api; });
    if (it != g_cards.end()) {
        // the same content again keeps its serial, so a mod that shows its card every frame doesn't restart the fade-in
        if (it->card.title == card.title && it->card.footer == card.footer && it->card.rows == card.rows) return 1;
        card.serial = ++g_serial;
        it->card = std::move(card);
    } else {
        card.serial = ++g_serial;
        g_cards.push_back({api, std::move(card)});
    }
    g_count.store(g_cards.size(), std::memory_order_relaxed);
    return 1;
}

void hide(const NxModApi* api) {
    std::lock_guard<std::mutex> lk(g_mu);
    std::erase_if(g_cards, [api](const Entry& e) { return e.api == api; });
    g_count.store(g_cards.size(), std::memory_order_relaxed);
}

const NxModHudApi kHud = {sizeof(NxModHudApi), 1, &show, &hide};

}  // namespace

std::vector<HudCard> hud_cards() {
    std::lock_guard<std::mutex> lk(g_mu);
    std::vector<HudCard> out;
    out.reserve(g_cards.size());
    for (const Entry& e : g_cards) out.push_back(e.card);
    return out;
}
bool has_hud() { return g_count.load(std::memory_order_relaxed) != 0; }
const NxModHudApi* hud_api() { return &kHud; }
void hud_forget(const NxModApi* api) { hide(api); }

}  // namespace nxrt::services::modapi
