/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Growth info: a code mod (docs/MODDING.md) that shows a unit's growth rates (the chance of each stat rising on a level-up) on the
 * class screens of the temple: "Cambiar de clase" and "Examen de aptitud". While the cursor is on a class, a card on the game's screen
 * (crest.hud, runtime/docs/MOD_INTERFACES.md) lists every stat with the rate in the unit's current class, the rate in the class under
 * the cursor and the difference. The same table is in the mod's panel (the Mods window, F8, or the menu's Mods tab), which keeps the
 * last one shown. In the character window (and wherever the game shows the same block of stats, such as the recruitment card),
 * the value of each stat is coloured by the unit's current class: green when the class raises that stat's growth, red when it
 * lowers it, the game's own colour when it leaves it alone. No numbers there.
 *
 * Nothing from the game is in this file. The rates are the game's own: the mod calls the function the game's level-up uses
 * (personal rate, or the class's base rate when the character has none, plus the class's modifier, plus skills and mount), on the
 * game's main thread, for the unit and for the copy of the unit in the new class that the class screen builds for its preview. The
 * names come from the player's own Msg/<language> files (Job, Person and System), handed to the mod by edit_file without changing
 * them. The code knows these places of the build it targets (update 131072; checked at start, the mod declines on any other build):
 *   - 0x71006d77c0: the growth rate of one stat (unit, &stat, PersonData*, JobData*, with skills = 1);
 *   - the class list menu (game::facility::ClassChangeJobMenu, vtable 0x71020c98a8) and the exam's list, derived from it
 *     (ProcClassTrialJobMenu, vtable 0x71020ca690): slot 88 updates the info window for the item under the cursor (0x71016e98b0 and
 *     0x71016ecf00); the menu keeps the item under the cursor at +0x150, the unit at +0x428 and the preview copy of the unit in
 *     the new class at +0xce0;
 *   - the list items (ClassChangeJobMenuItem, vtable 0x71020c9658, and the exam's ClassTrialJobMenuItem, vtable 0x71020cae68)
 *     keep the class at +0x60;
 *   - a unit keeps its PersonData at +0x188 and its JobData at +0x190; a JobData's name label (MJID_...) is at +0x20 and a
 *     PersonData's (MPID_...) at +0x20, both as the game's data tables lay them out.
 * The mod finds the menu by putting a function of its own (make_function) in slot 88 of both vtables: it notes the menu and calls
 * the game's function. Everything else is read once per frame on the main thread. The colours come from three inline hooks
 * (growth_info.sites, so the game needs Set up after installing) described at SITE_ROWS_BEGIN below; they write the colour of
 * the stat value's text, as the game does for a raised or lowered value. Besides those slots and colours the mod never writes
 * game memory.
 *
 * Settings, in growth_info.ini in the mod's folder (beside exefs/), also written by the panel: `language = USes` (optional: the folder
 * under Msg/ the names come from; without it the game's language, crest.system), `card = 1|0`, `colors = 1|0`.
 *
 * Build: build.sh (MinGW-w64 on Linux) or build.cmd (clang on Windows). The DLL needs only the system's msvcrt.dll.
 */
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <nxrt/mod_api.h>

#define EXPORT __declspec(dllexport)

static const NxModApi* g_api;
static char g_dir[512];
static int g_card = 1;   /* show the card on the class screens (growth_info.ini card =) */
static int g_colors = 1; /* colour the character window's stat values by the class (growth_info.ini colors =) */
static const NxModHudApi* g_hud;

static void logf_(int level, const char* fmt, ...) __attribute__((format(printf, 2, 3)));
static void logf_(int level, const char* fmt, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (g_api) g_api->log(g_api, level, buf);
}

/* The game's language: names come from Msg/<g_lang> and the mod's own text is Spanish for a Spanish game, else English. g_lang
 * follows the game (crest.system, docs/MOD_INTERFACES.md) unless the ini names one (`language = USes`); on a Crest without crest.system
 * it is English. */
static char g_lang[16] = "USen";
static int g_lang_from_ini;
static int g_es;
#define TR(es, en) (g_es ? (es) : (en))

/* The console language code ("en-US", "es-419", ...) as the game's Msg folder (Msg/USen, Msg/USes, ...) */
static const char* msg_folder(const char* code) {
    static const struct { const char* code; const char* folder; } map[] = {
        {"en-US", "USen"}, {"es-419", "USes"}, {"fr-CA", "USfr"}, {"en-GB", "EUen"}, {"es", "EUes"}, {"fr", "EUfr"},
        {"de", "EUde"},    {"it", "EUit"},     {"nl", "EUnl"},    {"ru", "EUru"},    {"ja", "JPja"}, {"ko", "KRko"},
        {"zh-CN", "CNzh"}, {"zh-Hans", "CNzh"}, {"zh-TW", "TWzh"}, {"zh-Hant", "TWzh"},
    };
    for (size_t i = 0; code && i < sizeof map / sizeof map[0]; ++i)
        if (!strcmp(code, map[i].code)) return map[i].folder;
    return "USen";
}

static void pick_language(const NxModApi* api) {
    const char* code = NULL;
    if (!g_lang_from_ini && api->version >= 6 && api->size >= offsetof(NxModApi, get_interface) + sizeof(api->get_interface)) {
        const NxModSystemApi* sys = (const NxModSystemApi*)api->get_interface(api, NXMOD_SYSTEM_INTERFACE, 1);
        if (sys && sys->size >= sizeof(NxModSystemApi) && sys->language) code = sys->language();
        snprintf(g_lang, sizeof g_lang, "%s", msg_folder(code));
    }
    g_es = (g_lang[2] == 'e' || g_lang[2] == 'E') && (g_lang[3] == 's' || g_lang[3] == 'S');
    logf_(2, "game text from Msg/%s (%s)", g_lang, g_lang_from_ini ? "language in the ini" : code ? code : "no crest.system: English");
}

/* ---------------------------------------------------------------- the build's places (offsets from main's base) */

#define GROWTH_FN 0x6d77c0ull          /* int growth(Unit*, const u8* stat, PersonData*, JobData*, bool with_skills) */
#define UNIT_PERSON 0x188
#define UNIT_JOB 0x190
#define DATA_NAME 0x20                 /* const char* label of a PersonData / JobData */
#define MENU_ITEM 0x150                /* the item under the cursor */
#define MENU_UNIT 0x428                /* Unit* */
#define MENU_PREVIEW 0xce0             /* Unit: the unit in the item's class, built by slot 88 */
#define ITEM_JOB 0x60                  /* JobData* */
#define UPDATE_SLOT 88

static const struct {
    uint64_t vtable, update;
} MENUS[2] = {
    {0x20c98a8, 0x16e98b0},   /* ClassChangeJobMenu */
    {0x20ca690, 0x16ecf00},   /* ProcClassTrialJobMenu */
};
/* The stat numbers of the character window, coloured by the unit's class (green: the class raises that stat's growth, red: it
 * lowers it). These need the hook sites in growth_info.sites (so Set up after installing):
 *   - 0x71015b9e48 / 0x71015b9e4c: the basic-status update (0x71015b9dd0, used by the character window's page 0) before and
 *     after it fills its rows; x7 is the unit there;
 *   - 0x71015b9d2c: in the row loop (0x71015b9bc0), right after a row was filled (0x71018c2810): x22 is the row's control and
 *     the row's stat info is at sp+0x20, its first word the stat's display id (0x1c + the stat's index, the game's table at
 *     0x7101c1a1a8 maps 0x1c..0x24 to 0..8);
 * and colour the row's value as the game colours a raised or lowered value (0x71018c4680): the control's child named "Text"
 * (0x71018bab50), checked to be a text pane (its type at vtable +0x10, compared with 0x71022818f0 and its parents), then
 * 0x710058f8a0 gives the object whose colour is at +0xc. The game's own colour table (0x71022995e0) has the normal colour at
 * +0x24 and the raised / lowered colours at +0x34 / +0x38. */
#define SITE_ROWS_BEGIN 0x15b9e48ull
#define SITE_ROWS_END 0x15b9e4cull
#define SITE_ROW_DONE 0x15b9d2cull
#define FIND_CHILD_FN 0x18bab50ull
#define TEXT_TYPE 0x22818f0ull
#define TEXT_TYPE_GUARD 0x22818f8ull
#define COLOR_OBJ_FN 0x58f8a0ull
#define PALETTE 0x22995e0ull
#define JOB_GROWTH_MOD 0x178          /* s16[stat]: the class's growth modifier (Job.bin column group after the base growths) */
static const uint64_t ITEM_VTABLES[2] = {0x20c9658, 0x20cae68};   /* ClassChangeJobMenuItem, ClassTrialJobMenuItem */

/* the code these offsets were read from: growth's reads of the two tables, the info update's reads of the menu and the item */
static const struct {
    uint64_t at;
    uint32_t insn;
} SIG[] = {
    {0x6d77e8, 0x8b080449u},  /* add x9, x2, x8, lsl #1 */
    {0x6d77ec, 0x79443929u},  /* ldrh w9, [x9, #0x21c] */
    {0x6d77f8, 0x7942c529u},  /* ldrh w9, [x9, #0x162] */
    {0x6d7800, 0x79c2f14au},  /* ldrsh w10, [x10, #0x178] */
    {0x16e98d0, 0xf940a800u}, /* ldr x0, [x0, #0x150] */
    {0x16e9954, 0xf94032d7u}, /* ldr x23, [x22, #0x60] */
    {0x16e9978, 0x91338261u}, /* add x1, x19, #0xce0 */
    {0x16e9a54, 0xf9421660u}, /* ldr x0, [x19, #0x428] */
    {0x16ecf1c, 0xf940aa60u}, /* ldr x0, [x19, #0x150] (the exam's override) */
    {0x16ecf40, 0xf9421661u}, /* ldr x1, [x19, #0x428] */
    {0x15b9dfc, 0xaa0103e7u}, /* mov x7, x1 (the basic-status update keeps the unit in x7) */
    {0x15b9e48, 0x97ffff5eu}, /* bl 0x15b9bc0 (its row loop) */
    {0x15b9d28, 0x940c22bau}, /* bl 0x18c2810 (fill one row) */
    {0x15b9d2c, 0xf94023e1u}, /* ldr x1, [sp, #0x40] */
    {0x18c4700, 0x97ffd914u}, /* bl 0x18bab50 (the game's own colouring: find "Text") */
    {0x18c4734, 0xf9477108u}, /* ldr x8, [x8, #0xee0] (the text pane type) */
    {0x18c4794, 0x97b32c43u}, /* bl 0x58f8a0 */
    {0x18c47a4, 0xb9000c08u}, /* str w8, [x0, #0xc] (the colour) */
};

static uint64_t peek64(uint64_t a) { return g_api->is_mapped(a, 8) ? *(volatile const uint64_t*)a : 0; }

/* ---------------------------------------------------------------- files handed over by edit_file */

typedef struct {
    char path[64];
    uint8_t* data;
    uint64_t size;
} Blob;

enum { F_JOB, F_PERSON, F_SYSTEM, F_COUNT };
static Blob g_files[F_COUNT];

static void on_file(const NxModFile* f, void* user) {
    Blob* b = (Blob*)user;
    if (b->data || !f->data || !f->size) return;
    b->data = (uint8_t*)malloc(f->size);
    if (!b->data) return;
    memcpy(b->data, f->data, f->size);
    b->size = f->size;
}

/* ---------------------------------------------------------------- MSBT text (the .msbt.zst files under Msg/<lang>), as in gift-info */

typedef struct {
    uint8_t* data;
    uint64_t size;
    int enc;                /* 0 UTF-8, 1 UTF-16 */
    uint64_t lbl, txt;      /* section bodies */
    uint32_t lbl_size, txt_size;
} Msbt;

static Msbt g_msg[F_COUNT];

static int msbt_open(const Blob* z, Msbt* m) {
    memset(m, 0, sizeof *m);
    if (!z->data || !g_api || g_api->version < 3) return 0;
    const int64_t n = g_api->zstd_decompress(z->data, z->size, NULL, 0);
    if (n <= 0x20 || n > (64 << 20)) return 0;
    m->data = (uint8_t*)malloc((size_t)n);
    if (!m->data) return 0;
    if (g_api->zstd_decompress(z->data, z->size, m->data, (uint64_t)n) != n || memcmp(m->data, "MsgStdBn", 8) != 0) {
        free(m->data);
        m->data = NULL;
        return 0;
    }
    m->size = (uint64_t)n;
    m->enc = m->data[0xc];
    uint16_t nsec;
    memcpy(&nsec, m->data + 0xe, 2);
    uint64_t o = 0x20;
    for (uint16_t i = 0; i < nsec && o + 0x10 <= m->size; ++i) {
        uint32_t sz;
        memcpy(&sz, m->data + o + 4, 4);
        if (sz > m->size - o - 0x10) break;
        if (!memcmp(m->data + o, "LBL1", 4)) m->lbl = o + 0x10, m->lbl_size = sz;
        if (!memcmp(m->data + o, "TXT2", 4)) m->txt = o + 0x10, m->txt_size = sz;
        o = (o + 0x10 + sz + 15) & ~(uint64_t)15;
    }
    return m->lbl && m->txt && m->lbl_size >= 4 && m->txt_size >= 4;
}

/* the text of label `label` as UTF-8 without control tags, into out; 0 when the label is missing */
static int msbt_get(const Msbt* m, const char* label, char* out, size_t cap) {
    if (!m->data || !cap) return 0;
    out[0] = 0;
    const uint8_t* L = m->data + m->lbl;
    uint32_t buckets;
    memcpy(&buckets, L, 4);
    const size_t ln = strlen(label);
    int64_t idx = -1;
    for (uint32_t b = 0; b < buckets && idx < 0 && 4 + (uint64_t)b * 8 + 8 <= m->lbl_size; ++b) {
        uint32_t cnt, off;
        memcpy(&cnt, L + 4 + b * 8, 4);
        memcpy(&off, L + 8 + b * 8, 4);
        uint64_t p = off;
        for (uint32_t k = 0; k < cnt && p < m->lbl_size; ++k) {
            const uint8_t l = L[p];
            if (p + 1 + l + 4 > m->lbl_size) break;
            if (l == ln && !memcmp(L + p + 1, label, ln)) {
                uint32_t v;
                memcpy(&v, L + p + 1 + l, 4);
                idx = v;
                break;
            }
            p += 1 + l + 4;
        }
    }
    if (idx < 0) return 0;
    const uint8_t* T = m->data + m->txt;
    uint32_t count;
    memcpy(&count, T, 4);
    if ((uint64_t)idx >= count || 4 + (uint64_t)count * 4 > m->txt_size) return 0;
    uint32_t a, e;
    memcpy(&a, T + 4 + idx * 4, 4);
    if ((uint64_t)idx + 1 < count) memcpy(&e, T + 8 + idx * 4, 4);
    else e = m->txt_size;
    if (a > e || e > m->txt_size) return 0;
    size_t w = 0;
    if (m->enc == 0) {
        for (uint32_t i = a; i < e;) {
            const uint8_t c = T[i];
            if (!c) break;
            if (c == 0x0e && i + 7 <= e) {
                uint16_t sz;
                memcpy(&sz, T + i + 5, 2);
                i += 7 + sz;
                continue;
            }
            if (c == 0x0f) { i += 5; continue; }
            /* a whole character or nothing, so a cut never leaves half of one */
            const int k = c < 0x80 ? 1 : c >= 0xf0 ? 4 : c >= 0xe0 ? 3 : 2;
            if (i + (uint32_t)k > e) break;
            if (w + (size_t)k < cap) memcpy(out + w, T + i, (size_t)k), w += (size_t)k;
            i += (uint32_t)k;
        }
    } else {
        for (uint32_t i = a; i + 1 < e;) {
            uint16_t c;
            memcpy(&c, T + i, 2);
            if (!c) break;
            if (c == 0x0e && i + 8 <= e) {
                uint16_t sz;
                memcpy(&sz, T + i + 6, 2);
                i += 8 + sz;
                continue;
            }
            if (c == 0x0f) { i += 6; continue; }
            i += 2;
            char u[3];
            int k = 0;
            if (c < 0x80) u[k++] = (char)c;
            else if (c < 0x800) u[k++] = (char)(0xc0 | (c >> 6)), u[k++] = (char)(0x80 | (c & 0x3f));
            else u[k++] = (char)(0xe0 | (c >> 12)), u[k++] = (char)(0x80 | ((c >> 6) & 0x3f)), u[k++] = (char)(0x80 | (c & 0x3f));
            if (w + (size_t)k < cap) memcpy(out + w, u, (size_t)k), w += (size_t)k;
        }
    }
    out[w] = 0;
    return 1;
}

/* ---------------------------------------------------------------- what is shown */

#define NSTATS 9
/* the nine stats in the game's order (the order of the growth columns) and their short names */
static const char* const STAT_LABEL[NSTATS] = {"MID_Sys_Hp", "MID_Sys_Str", "MID_Sys_Mag", "MID_Sys_Tec", "MID_Sys_Spd",
                                               "MID_Sys_Lck", "MID_Sys_Def", "MID_Sys_Res", "MID_Sys_Cha"};
static const char* const STAT_FALLBACK[NSTATS] = {"HP", "Str", "Mag", "Skl", "Spd", "Lck", "Def", "Res", "Cha"};
static char g_stat_name[NSTATS][32];
static char g_title_word[64];   /* the game's own word (MID_Sys_GrowthRate); until it is read, the mod's */
#define TITLE_WORD (g_title_word[0] ? g_title_word : TR("Crecimientos", "Growth rates"))

typedef struct {
    int valid;
    char unit[64], from[64], to[64];
    int same;                 /* the class under the cursor is the unit's own */
    int cur[NSTATS], next[NSTATS];
} Table;

/* the panel (another thread) reads the published copy: two buffers and an index */
static Table g_tables[2];
static volatile int g_pub = -1;      /* index of the last published table, -1: none yet */
static volatile int g_on_screen;     /* a class screen is open now */
static int g_ready;                  /* 1 once the names are read (main thread) */
static int g_settings_changed;

static volatile uint64_t g_menu;     /* the class list menu noted by the slot-88 function, 0: none */
static uint64_t g_orig[2];           /* the game's slot-88 functions (absolute) */
static uint8_t g_stat_arg;           /* the stat index handed to the game's growth function (guest memory is host memory) */

/* display name of a PersonData / JobData from its label, the label without its prefix when the text is missing */
static void data_name(uint64_t data, const Msbt* m, const char* prefix, char* out, size_t cap) {
    snprintf(out, cap, "?");
    const uint64_t p = peek64(data + DATA_NAME);
    if (!p || !g_api->is_mapped(p, 8)) return;
    char label[64];
    size_t n = 0;
    while (n + 1 < sizeof label && g_api->is_mapped(p + n, 1) && ((const char*)p)[n]) {
        label[n] = ((const char*)p)[n];
        ++n;
    }
    label[n] = 0;
    if (msbt_get(m, label, out, cap) && out[0]) return;
    const size_t pl = strlen(prefix);
    snprintf(out, cap, "%s", strncmp(label, prefix, pl) ? label : label + pl);
}

/* the game's growth rate of stat s for unit u in class job */
static int growth(Ctx* c, uint64_t unit, uint64_t person, uint64_t job, int s) {
    g_stat_arg = (uint8_t)s;
    const uint64_t args[5] = {unit, (uint64_t)(uintptr_t)&g_stat_arg, person, job, 1};
    return (int)(int32_t)g_api->call_guest(c, g_api->main_base + GROWTH_FN, args, 5);
}

/* the table for unit with job under the cursor; preview = the menu's copy of the unit in that class (used when it is up to date) */
static void build(Ctx* c, Table* t, uint64_t unit, uint64_t job, uint64_t preview) {
    memset(t, 0, sizeof *t);
    const uint64_t person = peek64(unit + UNIT_PERSON), cur_job = peek64(unit + UNIT_JOB);
    if (!person || !cur_job) return;
    uint64_t pu = unit, pp = person;
    if (preview && peek64(preview + UNIT_JOB) == job && peek64(preview + UNIT_PERSON)) {
        pu = preview;
        pp = peek64(preview + UNIT_PERSON);
    }
    t->same = job == cur_job;
    for (int s = 0; s < NSTATS; ++s) {
        t->cur[s] = growth(c, unit, person, cur_job, s);
        t->next[s] = t->same ? t->cur[s] : growth(c, pu, pp, job, s);
    }
    data_name(person, &g_msg[F_PERSON], "MPID_", t->unit, sizeof t->unit);
    data_name(cur_job, &g_msg[F_JOB], "MJID_", t->from, sizeof t->from);
    data_name(job, &g_msg[F_JOB], "MJID_", t->to, sizeof t->to);
    t->valid = 1;
}

static void row_text(const Table* t, int s, char* out, size_t cap) {
    if (t->same) snprintf(out, cap, "%d%%", t->cur[s]);
    else {
        const int d = t->next[s] - t->cur[s];
        if (d) snprintf(out, cap, "%d%% -> %d%%   %+d", t->cur[s], t->next[s], d);
        else snprintf(out, cap, "%d%% -> %d%%   =", t->cur[s], t->next[s]);
    }
}

static void show_card(const Table* t) {
    static char lbuf[NSTATS][32], vbuf[NSTATS][48];
    const char* labels[NSTATS];
    const char* values[NSTATS];
    for (int s = 0; s < NSTATS; ++s) {
        snprintf(lbuf[s], sizeof lbuf[s], "%s", g_stat_name[s]);
        row_text(t, s, vbuf[s], sizeof vbuf[s]);
        labels[s] = lbuf[s];
        values[s] = vbuf[s];
    }
    char title[160], footer[200];
    snprintf(title, sizeof title, "%s - %s", TITLE_WORD, t->unit);
    if (t->same) snprintf(footer, sizeof footer, TR("%s (clase actual)", "%s (current class)"), t->from);
    else snprintf(footer, sizeof footer, "%s -> %s", t->from, t->to);
    NxModHudCard card = {sizeof(NxModHudCard), title, NSTATS, labels, values, footer};
    g_hud->show(g_api, &card);
}

/* the class list menu under the cursor, 0 when none is open; *item_job = the class of the item under the cursor */
static uint64_t open_menu(uint64_t* unit, uint64_t* item_job) {
    *unit = *item_job = 0;
    const uint64_t menu = g_menu;
    if (!menu || !g_api->is_mapped(menu, MENU_PREVIEW + 0x200)) return 0;
    const uint64_t vt = *(volatile const uint64_t*)menu;
    if (vt != g_api->main_base + MENUS[0].vtable && vt != g_api->main_base + MENUS[1].vtable) {
        g_menu = 0;   /* destroyed: its destructors replaced the vtable */
        return 0;
    }
    *unit = peek64(menu + MENU_UNIT);
    const uint64_t item = peek64(menu + MENU_ITEM);
    const uint64_t ivt = item ? peek64(item) : 0;
    if (ivt == g_api->main_base + ITEM_VTABLES[0] || ivt == g_api->main_base + ITEM_VTABLES[1]) *item_job = peek64(item + ITEM_JOB);
    return menu;
}

static void load_names(void) {
    for (int i = 0; i < F_COUNT; ++i) {
        if (!msbt_open(&g_files[i], &g_msg[i])) logf_(1, "could not read %s: names shown as their labels", g_files[i].path);
        free(g_files[i].data);
        g_files[i].data = NULL;
    }
    for (int s = 0; s < NSTATS; ++s)
        if (!msbt_get(&g_msg[F_SYSTEM], STAT_LABEL[s], g_stat_name[s], sizeof g_stat_name[s]) || !g_stat_name[s][0])
            snprintf(g_stat_name[s], sizeof g_stat_name[s], "%s", STAT_FALLBACK[s]);
    char w[64];
    if (msbt_get(&g_msg[F_SYSTEM], "MID_Sys_GrowthRate", w, sizeof w) && w[0]) snprintf(g_title_word, sizeof g_title_word, "%s", w);
    free(g_msg[F_SYSTEM].data);   /* the stat names are copied; Job and Person stay for the units met later */
    g_msg[F_SYSTEM].data = NULL;
}

static void on_frame(Ctx* c, void* user) {
    (void)user;
    if (!g_ready) {
        load_names();
        g_ready = 1;
    }
    static uint64_t last_unit, last_job, last_cur, last_prev;
    static int shown;
    uint64_t unit, job;
    const uint64_t menu = open_menu(&unit, &job);
    const int now = menu && unit && job;
    g_on_screen = menu != 0;
    if (!now) {
        last_unit = last_job = last_cur = last_prev = 0;
        if (shown && g_hud) g_hud->hide(g_api);
        shown = 0;
        return;
    }
    const uint64_t cur = peek64(unit + UNIT_JOB);
    const uint64_t prev = peek64(menu + MENU_PREVIEW + UNIT_JOB);   /* the preview catching up is a change too */
    const int changed = __atomic_exchange_n(&g_settings_changed, 0, __ATOMIC_RELAXED);
    if (unit == last_unit && job == last_job && cur == last_cur && prev == last_prev && !changed) return;
    last_unit = unit;
    last_job = job;
    last_cur = cur;
    last_prev = prev;
    const int slot = g_pub == 0 ? 1 : 0;
    build(c, &g_tables[slot], unit, job, menu + MENU_PREVIEW);
    if (g_tables[slot].valid) {   /* an empty table is not published: the panel keeps the last one */
        __atomic_store_n(&g_pub, slot, __ATOMIC_RELEASE);
        if (!changed) logf_(3, "%s: %s -> %s", g_tables[slot].unit, g_tables[slot].from, g_tables[slot].to);
    }
    if (!g_hud) return;
    if (g_card && g_tables[slot].valid) {
        show_card(&g_tables[slot]);
        shown = 1;
    } else if (shown) {
        g_hud->hide(g_api);
        shown = 0;
    }
}

/* slot 88 of the class list menus: note the menu, then the game's own function */
static void on_update_info(Ctx* c, void* user) {
    const int which = (int)(intptr_t)user;
    g_menu = c->x[0];
    const uint64_t args[1] = {c->x[0]};
    c->x[0] = g_api->call_guest(c, g_orig[which], args, 1);
}

/* ---------------------------------------------------------------- colouring the character window's stat values */

/* the unit whose basic status rows are being filled, and the guest thread's Ctx doing it (no thread-local storage: with some MinGW
 * toolchains it would need libwinpthread) */
static Ctx* volatile g_rows_ctx;
static volatile uint64_t g_rows_unit;

static void on_rows_begin(Ctx* c, uint64_t addr, void* user) {
    (void)addr;
    (void)user;
    g_rows_unit = __atomic_load_n(&g_colors, __ATOMIC_RELAXED) ? c->x[7] : 0;
    g_rows_ctx = c;
}

static void on_rows_end(Ctx* c, uint64_t addr, void* user) {
    (void)addr;
    (void)user;
    if (g_rows_ctx == c) g_rows_ctx = NULL;
}

static void on_row_done(Ctx* c, uint64_t addr, void* user) {
    (void)addr;
    (void)user;
    const uint64_t unit = g_rows_unit;
    if (g_rows_ctx != c || !unit) return;
    const uint64_t ctrl = c->x[22], sp = c->x[31];
    if (!ctrl || !g_api->is_mapped(sp + 0x20, 4)) return;
    const int s = (int)*(volatile const uint32_t*)(sp + 0x20) - 0x1c;
    if (s < 0 || s >= NSTATS) return;
    const uint64_t job = peek64(unit + UNIT_JOB);
    if (!job || !g_api->is_mapped(job + JOB_GROWTH_MOD, 2 * NSTATS)) return;
    const int16_t mod = *(volatile const int16_t*)(job + JOB_GROWTH_MOD + 2 * (uint64_t)s);
    const uint64_t base = g_api->main_base;
    /* the game's colour table and the text pane type, only once the game has set them up */
    if (!g_api->is_mapped(base + TEXT_TYPE_GUARD, 1) || !(*(volatile const uint8_t*)(base + TEXT_TYPE_GUARD) & 1)) return;
    const uint64_t pal = base + PALETTE;
    if (!g_api->is_mapped(pal + 0x24, 0x18)) return;
    if (mod == 0) return;   /* neutral: the game's own colour stays (white, or its colour for a stat raised or lowered for now) */
    /* the game's colours are r g b a bytes (the layout library's colour type); red is its own colour for a lowered value, green a
     * fixed one with the normal colour's alpha. Not set up yet (zero, or no alpha): leave the game's colour. */
    const uint32_t normal = *(volatile const uint32_t*)(pal + 0x24), red = *(volatile const uint32_t*)(pal + 0x38);
    if (!(normal >> 24) || !(red >> 24)) return;
    const uint32_t color = mod < 0 ? red : (normal & 0xff000000u) | 0x70e060u;   /* r 0x60, g 0xe0, b 0x70 */
    static const char text_name[] = "Text";
    const uint64_t name_arg[2] = {(uint64_t)(uintptr_t)text_name, 4};
    const uint64_t args1[2] = {ctrl, (uint64_t)(uintptr_t)name_arg};
    const uint64_t pane = g_api->call_guest(c, base + FIND_CHILD_FN, args1, 2);
    if (!pane || !g_api->is_mapped(pane, 8)) return;
    const uint64_t vt = peek64(pane);
    const uint64_t type_fn = vt ? peek64(vt + 0x10) : 0;
    if (!type_fn || !g_api->is_function(type_fn)) return;
    const uint64_t a0[1] = {pane};
    uint64_t t = g_api->call_guest(c, type_fn, a0, 1);
    for (int depth = 0; t && t != base + TEXT_TYPE && depth < 16; ++depth) t = peek64(t);
    if (t != base + TEXT_TYPE) return;
    const uint64_t obj = g_api->call_guest(c, base + COLOR_OBJ_FN, a0, 1);
    if (!obj || !g_api->is_mapped(obj + 0xc, 4)) return;
    *(volatile uint32_t*)(obj + 0xc) = color;
}

/* ---------------------------------------------------------------- panel and settings */

static void save_settings(void);

static void panel(const NxModUi* ui, void* user) {
    (void)user;
    if (g_hud) {
        int card = __atomic_load_n(&g_card, __ATOMIC_RELAXED);
        if (ui->checkbox(TR("Mostrar la tarjeta en Cambiar de clase y Examen de aptitud", "Show the card on the class change and class exam screens"), &card)) {
            __atomic_store_n(&g_card, card, __ATOMIC_RELAXED);
            save_settings();
        }
    } else {
        ui->text_disabled(TR("La tarjeta en pantalla necesita un Crest con crest.hud; aquí solo está este panel.", "The on-screen card needs a Crest with crest.hud; here there is only this panel."));
    }
    int colors = __atomic_load_n(&g_colors, __ATOMIC_RELAXED);
    if (ui->checkbox(TR("Colorear los atributos en la ventana del personaje (verde: la clase los sube más, rojo: menos)", "Colour the stats in the character window (green: the class raises their growth, red: lowers it)"), &colors)) {
        __atomic_store_n(&g_colors, colors, __ATOMIC_RELAXED);
        save_settings();
    }
    const int pub = __atomic_load_n(&g_pub, __ATOMIC_ACQUIRE);
    if (pub < 0 || !g_tables[pub].valid) {
        ui->text_disabled(TR("Abre Cambiar de clase o Examen de aptitud en el templo y pon el cursor en una clase.", "Open class change or the class exam at the temple and put the cursor on a class."));
        return;
    }
    const Table* t = &g_tables[pub];
    char line[200];
    snprintf(line, sizeof line, "%s - %s", TITLE_WORD, t->unit);
    ui->separator(g_on_screen ? TR("En pantalla", "On screen") : TR("Última clase vista", "Last class looked at"));
    ui->text(line);
    if (t->same) snprintf(line, sizeof line, TR("%s (clase actual)", "%s (current class)"), t->from);
    else snprintf(line, sizeof line, "%s -> %s", t->from, t->to);
    ui->text_disabled(line);
    for (int s = 0; s < NSTATS; ++s) {
        char v[48];
        row_text(t, s, v, sizeof v);
        snprintf(line, sizeof line, "%-4s %s", g_stat_name[s], v);
        const int d = t->next[s] - t->cur[s];
        if (t->same || d == 0) ui->text(line);
        else ui->text_colored(d > 0 ? 0x8FE08FFFu : 0xE08F8FFFu, line);
    }
    ui->text_disabled(TR("La probabilidad de que suba cada atributo al subir de nivel, como la calcula el juego (personaje + clase,", "The chance that each stat rises on a level-up, as the game works it out (character + class,"));
    ui->text_disabled(TR("con habilidades y montura).", "with skills and mount)."));
}

static void save_settings(void) {
    char path[600], text[96];
    snprintf(path, sizeof path, "%s/growth_info.ini", g_dir);
    /* lang only when the player set it: otherwise the mod keeps following the game */
    const int n = snprintf(text, sizeof text, "%s%s%scard = %d\ncolors = %d\n", g_lang_from_ini ? "language = " : "", g_lang_from_ini ? g_lang : "",
                           g_lang_from_ini ? "\n" : "", g_card, g_colors);
    if (!g_api->write_file(path, text, (uint64_t)n)) logf_(1, "could not write %s", path);
    __atomic_store_n(&g_settings_changed, 1, __ATOMIC_RELAXED);
}

static void read_settings(const char* mod_dir) {
    snprintf(g_dir, sizeof g_dir, "%s", mod_dir ? mod_dir : "");
    char path[600], buf[1024];
    snprintf(path, sizeof path, "%s/growth_info.ini", g_dir);
    const int64_t n = g_api->read_file(path, buf, sizeof buf - 1);
    if (n <= 0) return;
    buf[n < (int64_t)sizeof buf - 1 ? n : (int64_t)sizeof buf - 1] = 0;
    for (char* line = strtok(buf, "\r\n"); line; line = strtok(NULL, "\r\n")) {
        char key[32], val[16];
        if (sscanf(line, " %31[a-z_] = %15[A-Za-z0-9-]", key, val) != 2) continue;
        /* `language`: the player's choice. The old `lang` key is ignored: earlier versions wrote lang = USes on every save */
        if (!strcmp(key, "language")) snprintf(g_lang, sizeof g_lang, "%s", val), g_lang_from_ini = 1;
        if (!strcmp(key, "card")) g_card = atoi(val) != 0;
        if (!strcmp(key, "colors")) g_colors = atoi(val) != 0;
    }
}

/* ---------------------------------------------------------------- start */

static void free_files(void) {
    for (int i = 0; i < F_COUNT; ++i) {
        free(g_files[i].data);
        g_files[i].data = NULL;
    }
}

EXPORT int nxmod_early(const NxModApi* api, const char* mod_dir) {
    g_api = api;
    if (api->version < 5) return 1;   /* panels */
    read_settings(mod_dir);
    pick_language(api);
    static const char* const names[F_COUNT] = {"Job", "Person", "System"};
    for (int i = 0; i < F_COUNT; ++i) {
        snprintf(g_files[i].path, sizeof g_files[i].path, "Msg/%s/%s.msbt.zst", g_lang, names[i]);
        if (!api->edit_file(g_files[i].path, on_file, &g_files[i])) return 2;
    }
    return 0;
}

EXPORT int nxmod_init(const NxModApi* api, const char* mod_dir) {
    (void)mod_dir;
    g_api = api;
    if (api->version < 5 || strcmp(api->game_id, "fefw") != 0) {
        free_files();
        return 1;
    }
    for (size_t i = 0; i < sizeof SIG / sizeof SIG[0]; ++i) {
        const uint64_t a = api->main_base + SIG[i].at;
        if (!api->is_mapped(a, 4) || *(const uint32_t*)a != SIG[i].insn) {
            logf_(0, "not the game build this mod was made for (update 131072): not started");
            free_files();
            return 3;
        }
    }
    if (!api->is_function(api->main_base + GROWTH_FN)) {
        logf_(0, "the growth function is not a lifted function in this build: not started");
        free_files();
        return 3;
    }
    /* both vtables must still hold the game's functions before either is changed */
    for (int m = 0; m < 2; ++m) {
        const uint64_t slot = api->main_base + MENUS[m].vtable + UPDATE_SLOT * 8;
        if (!api->is_mapped(slot, 8) || *(const uint64_t*)slot != api->main_base + MENUS[m].update) {
            logf_(0, "the class menu's vtable is not as expected (another mod changed it?): not started");
            free_files();
            return 3;
        }
    }
    uint64_t fn[2];
    for (int m = 0; m < 2; ++m) {
        fn[m] = api->make_function(on_update_info, (void*)(intptr_t)m);
        if (!fn[m] || !api->make_writable(api->main_base + MENUS[m].vtable + UPDATE_SLOT * 8, 8)) {
            logf_(0, "could not attach to the class menus: not started");
            free_files();
            return 4;
        }
    }
    for (int m = 0; m < 2; ++m) {
        uint64_t* slot = (uint64_t*)(uintptr_t)(api->main_base + MENUS[m].vtable + UPDATE_SLOT * 8);
        g_orig[m] = *slot;
        *slot = fn[m];
    }
    if (api->version >= 6 && api->size >= offsetof(NxModApi, get_interface) + sizeof(api->get_interface))
        g_hud = (const NxModHudApi*)api->get_interface(api, NXMOD_HUD_INTERFACE, 1);
    logf_(2, g_hud ? "on-screen card available (crest.hud)" : "no crest.hud in this Crest: panel only");
    /* the colours in the character window: sites of growth_info.sites, built in by Set up (without them these hooks never run, and
     * Crest marks the mod "needs Set up") */
    if (!api->hook_inline(api->main_base + SITE_ROWS_BEGIN, on_rows_begin, NULL) ||
        !api->hook_inline(api->main_base + SITE_ROWS_END, on_rows_end, NULL) ||
        !api->hook_inline(api->main_base + SITE_ROW_DONE, on_row_done, NULL))
        logf_(1, "could not attach to the character window: no colours there");   /* (sites missing only warn, in the runtime) */
    api->on_frame(on_frame, NULL);
    api->add_panel(TR("Crecimientos por clase (growth info)", "Growth by class (growth info)"), panel, NULL);
    return 0;
}
