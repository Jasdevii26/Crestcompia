/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Gift info: a code mod (docs/MODDING.md) that shows, for the character the player is talking to, the gifts that character
 * likes and dislikes and how much support each kind of gift gives with each Flame Lord. It is shown in the mod's panel (the
 * Mods window, F8, and the menu's Mods tab: on a controller the overlay chord, then the Mods tab), which follows the
 * conversation by itself, with a list of every recruitable character below it.
 *
 * Nothing from the game is in this file: every value comes from the player's own game files when the game starts (GameData
 * Person/Profile/Item/Reliance/Variable/Growth.bin and the item and character names in Msg/<language>), handed to the mod by
 * edit_file without changing them. The code knows only the table and field names it looks up, and three addresses of the build
 * it targets (checked at start: the mod declines on any other build):
 *   - 0x710225c048: the talk menu's singleton; non-zero while the player is talking to someone, cleared by its
 *     destructor;
 *   - its +0xd0: the PersonData record of the character talked to;
 *   - that record's +0x28: the character's identifier (Person.bin field 識別子), as the game's own gift check reads it.
 *
 * On a Crest that offers "crest.hud" (nxrt/mod_api.h), talking to a recruitable character also puts a card on the screen, in the
 * style of the game's achievement messages: their favourite gifts, each with the support it gives with the player's Flame Lord (as
 * a share of the first support level), any other gift, and what they dislike. The Flame Lord is picked in the panel.
 *
 * Settings, in gift_info.ini in the mod's folder (beside exefs/), also written by the panel: `language = USes` (optional: the folder
 * under Msg/ the names come from; without it the game's language, crest.system), `lord = 0..3` (Cai, Dietrich, Theodora, Leda in the game's order; -1 none), `bubble = 1|0`.
 *
 * Build: build.sh (MinGW-w64 on Linux) or build.cmd (clang on Windows). The DLL needs only the system's msvcrt.dll.
 */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <nxrt/mod_api.h>

#define EXPORT __declspec(dllexport)

static const NxModApi* g_api;
static char g_dir[512];

static void logf_(int level, const char* fmt, ...) __attribute__((format(printf, 2, 3)));
#include <stdarg.h>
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

/* ---------------------------------------------------------------- files handed over by edit_file */

typedef struct {
    const char* path;
    uint8_t* data;
    uint64_t size;
} Blob;

enum { F_PERSON, F_PROFILE, F_ITEM, F_RELIANCE, F_VARIABLE, F_GROWTH, F_MSG_ITEM, F_MSG_PERSON, F_COUNT };
static Blob g_files[F_COUNT];
static char g_msg_item_path[64], g_msg_person_path[64];

static void on_file(const NxModFile* f, void* user) {
    Blob* b = (Blob*)user;
    if (b->data || !f->data || !f->size) return;
    b->data = (uint8_t*)malloc(f->size + 1);
    if (!b->data) return;
    memcpy(b->data, f->data, f->size);
    b->data[f->size] = 0;
    b->size = f->size;
}

/* ---------------------------------------------------------------- the game's table format
 * A file starts with a 0x20-byte header; every pointer in it is an offset from the end of that header. A sheet header is a u32
 * 0x20251201 followed by its kind (1 plain, 2 grouped), then the name, record size, field count, the field descriptors (0x20 bytes
 * each: name, type, limits, size, offset), the record count at +0x32 and the first record at +0x48. A record's id is at +0x08.
 * Arrays are a u64 (count in bits 0-15, element size in bits 16-31) and a pointer; a "data" element starts with a pointer to the
 * id of the record it names. */

typedef struct {
    const Blob* f;
    uint64_t hdr;      /* file offset of the sheet header */
    uint32_t recsize, nfields, count, kind;
    uint64_t base;     /* file offset of the first record */
} Sheet;

static uint64_t get64(const Blob* f, uint64_t o) {
    uint64_t v = 0;
    if (o <= f->size && f->size - o >= 8) memcpy(&v, f->data + o, 8);
    return v;
}
static uint32_t get32(const Blob* f, uint64_t o) {
    uint32_t v = 0;
    if (o <= f->size && f->size - o >= 4) memcpy(&v, f->data + o, 4);
    return v;
}
static uint16_t get16(const Blob* f, uint64_t o) {
    uint16_t v = 0;
    if (o <= f->size && f->size - o >= 2) memcpy(&v, f->data + o, 2);
    return v;
}
static uint8_t get8(const Blob* f, uint64_t o) { return o < f->size ? f->data[o] : 0; }

/* the string a pointer names, "" when it is null or out of range */
static const char* str_at(const Blob* f, uint64_t ptr) {
    if (!ptr || ptr >= f->size || ptr + 0x20 >= f->size) return "";
    return (const char*)f->data + ptr + 0x20;   /* the copy has a terminator after the last byte */
}

static int find_sheet(const Blob* f, const char* name, Sheet* s) {
    memset(s, 0, sizeof *s);
    if (!f->data || f->size < 0x80) return 0;
    for (uint64_t o = 0x20; o + 0x50 <= f->size; o += 4) {
        if (get32(f, o) != 0x20251201u) continue;
        const uint32_t kind = get32(f, o + 4);
        if (kind != 1 && kind != 2) continue;
        if (strcmp(str_at(f, get64(f, o + 8)), name) != 0) continue;
        s->f = f;
        s->hdr = o;
        s->kind = kind;
        s->recsize = get32(f, o + 0x10);
        s->nfields = get32(f, o + 0x14);
        s->count = get16(f, o + 0x32);
        const uint64_t b = get64(f, o + 0x48);
        s->base = b + 0x20;
        /* every record inside the file */
        return s->recsize >= 0x10 && s->nfields < 1024 && b < f->size && s->base <= f->size &&
               (uint64_t)s->count * s->recsize <= f->size - s->base;
    }
    return 0;
}

/* offset of a field inside a record, -1 when the sheet has no field of that name (names may continue with a newline and notes) */
static int field(const Sheet* s, const char* name) {
    const uint64_t fp = get64(s->f, s->hdr + 0x18) + 0x20;
    if (fp > s->f->size || (uint64_t)s->nfields * 0x20 > s->f->size - fp) return -1;
    const size_t n = strlen(name);
    for (uint32_t i = 0; i < s->nfields; ++i) {
        const uint64_t d = fp + (uint64_t)i * 0x20;
        const char* nm = str_at(s->f, get64(s->f, d));
        if (strncmp(nm, name, n) == 0 && (nm[n] == 0 || nm[n] == '\n')) return (int)get32(s->f, d + 0x1c);
    }
    return -1;
}

static uint64_t rec(const Sheet* s, uint32_t i) { return s->base + (uint64_t)i * s->recsize; }
static const char* rec_id(const Sheet* s, uint32_t i) { return str_at(s->f, get64(s->f, rec(s, i) + 8)); }

/* array field: count, element size and the file offset of the first element */
static uint32_t arr(const Blob* f, uint64_t o, uint32_t* es, uint64_t* first) {
    const uint64_t h = get64(f, o);
    *es = (uint32_t)((h >> 16) & 0xffff);
    const uint64_t p = get64(f, o + 8);
    *first = p + 0x20;
    const uint32_t n = (uint32_t)(h & 0xffff);
    if (!*es || p >= f->size || *first > f->size || (uint64_t)n * *es > f->size - *first) return 0;
    return n;
}
/* the id the i-th element of a data[] field names */
static const char* data_elem(const Blob* f, uint64_t o, uint32_t i) {
    uint32_t es;
    uint64_t first;
    const uint32_t n = arr(f, o, &es, &first);
    return i < n ? str_at(f, get64(f, first + (uint64_t)i * es)) : "";
}
static uint32_t data_count(const Blob* f, uint64_t o) {
    uint32_t es;
    uint64_t first;
    return arr(f, o, &es, &first);
}

/* ---------------------------------------------------------------- MSBT text (the .msbt.zst files under Msg/<lang>) */

typedef struct {
    uint8_t* data;
    uint64_t size;
    int enc;                /* 0 UTF-8, 1 UTF-16 */
    uint64_t lbl, txt;      /* section bodies */
    uint32_t lbl_size, txt_size;
} Msbt;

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
            if (w + 1 < cap) out[w++] = (char)c;
            ++i;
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

/* ---------------------------------------------------------------- what the panel shows */

/* The Flame Lords, by their Reliance and Person ids (the player picks one; the mod cannot tell which, so it shows all four). */
static const char* const LORDS[4] = {"カイ", "ディートリヒ", "セオドラ", "レダ"};

typedef struct {
    char text[256];
    uint32_t color;   /* 0: plain */
} Line;

typedef struct {
    char ident[24];
    char name[64];
    int recruit_lv;   /* support level the scout needs, 0: not recruitable */
    int lord_mult[4]; /* affinity multiplier (percent) with each Flame Lord, 0: none */
    int nfav, ndis;   /* the base profile's favourite and disliked gifts, for the card */
    char fav[12][64], dis[6][64];
    int nlines;
    Line* lines;
} Char;

static Char* g_chars;
/* what the card needs once the files are gone */
static int g_pts_best, g_pts_normal, g_pts_worst, g_first_step;
static char g_lord_names[4][64];
static int g_lord = -1;            /* the player's Flame Lord (0..3, gift_info.ini lord =), -1: not chosen */
static int g_bubble = 1;           /* show the card while talking (gift_info.ini bubble =) */
static int g_settings_changed;     /* the panel changed a setting: show the card again */
static const NxModHudApi* g_hud;   /* "crest.hud", NULL on a Crest without it */
static void save_settings(void);
static int g_nchars;
static int g_ready;          /* 1 once the tables are read, -1 when they could not be (written on the main thread, read by the panel) */
static char g_error[256];

static volatile int g_talk = -1;       /* index in g_chars of the character being talked to, -1: none */
static volatile int g_last = -1;       /* the last one talked to */
static volatile int g_talk_unknown;    /* talking to someone the tables don't have a profile for */

static void add_line(Char* c, uint32_t color, const char* fmt, ...) __attribute__((format(printf, 3, 4)));
static void add_line(Char* c, uint32_t color, const char* fmt, ...) {
    Line* l = (Line*)realloc(c->lines, sizeof(Line) * (size_t)(c->nlines + 1));
    if (!l) return;
    c->lines = l;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(l[c->nlines].text, sizeof l[c->nlines].text, fmt, ap);
    va_end(ap);
    l[c->nlines].color = color;
    c->nlines++;
}

/* A list of names as lines of at most `per` names, the first one starting with `head`. */
static void add_list(Char* c, uint32_t color, const char* head, const char* const* names, int n, int per) {
    if (n == 0) {
        add_line(c, color, "%s -", head);
        return;
    }
    /* a long heading gets a line of its own, so the first names don't run off the panel */
    const int own_line = strlen(head) > 40;
    if (own_line) add_line(c, color, "%s", head);
    for (int i = 0; i < n; i += per) {
        char buf[256];
        size_t w = (size_t)snprintf(buf, sizeof buf, "%s", i == 0 && !own_line ? head : "   ");
        for (int k = i; k < n && k < i + per && w < sizeof buf; ++k)
            w += (size_t)snprintf(buf + w, sizeof buf - w, "%s%s", k == i ? " " : ", ", names[k]);
        add_line(c, color, "%s", buf);
    }
}

/* ---------------------------------------------------------------- reading the tables */

typedef struct {
    Sheet person, profile, item, rel, scout, var;
    int p_name, p_ident, p_rel, p_prof;
    int f_cond, f_month, f_day, f_glike, f_gdis, f_clike, f_cdis;
    int i_name, i_kind, i_use, i_cls;
    int gift_kind, gift_use;     /* 種類 / 用途 of the items on the favourites lists, -1: unknown */
    int r_row, s_lv;
    int v_name, v_init;
    Msbt mitem, mperson;
    /* support numbers */
    int pts_best, pts_normal, pts_worst, pts_birthday;
    int mult[5];             /* by affinity 1..4 */
    int step[8], nsteps;     /* points from level n+1 to n+2 */
    int lord_rid[4];
    char lord_name[4][64];
} Tables;

static int var_value(const Tables* t, const char* name, int fallback_missing) {
    for (uint32_t i = 0; i < t->var.count; ++i) {
        const uint64_t r = rec(&t->var, i);
        if (!strcmp(str_at(t->var.f, get64(t->var.f, r + (uint64_t)t->v_name)), name)) return (int)get32(t->var.f, r + (uint64_t)t->v_init);
    }
    return fallback_missing;
}

static int rid_index(const Tables* t, const char* rid) {
    for (uint32_t i = 0; i < t->rel.count; ++i)
        if (!strcmp(rec_id(&t->rel, i), rid)) return (int)i;
    return -1;
}

static int affinity(const Tables* t, int a, int b) {
    if (a < 0 || b < 0) return 0;
    if (a > b) { const int x = a; a = b; b = x; }
    uint32_t es;
    uint64_t first;
    const uint32_t n = arr(t->rel.f, rec(&t->rel, (uint32_t)a) + (uint64_t)t->r_row, &es, &first);
    if ((uint32_t)b >= n || es != 1) return 0;
    return get8(t->rel.f, first + (uint64_t)b);
}

/* display name of a Person record */
static void person_name(const Tables* t, uint32_t i, char* out, size_t cap) {
    const char* label = str_at(t->person.f, get64(t->person.f, rec(&t->person, i) + (uint64_t)t->p_name));
    if (!msbt_get(&t->mperson, label, out, cap) || !out[0]) {
        const char* id = rec_id(&t->person, i);
        snprintf(out, cap, "%s", strncmp(id, "PID_", 4) ? id : id + 4);
    }
}

static int person_by_id(const Tables* t, const char* pid) {
    for (uint32_t i = 0; i < t->person.count; ++i)
        if (!strcmp(rec_id(&t->person, i), pid)) return (int)i;
    return -1;
}

/* the item's display name; its id without the prefix when the text is missing */
static void item_name(const Tables* t, const char* iid, char* out, size_t cap) {
    for (uint32_t i = 0; i < t->item.count; ++i) {
        if (strcmp(rec_id(&t->item, i), iid) != 0) continue;
        const char* label = str_at(t->item.f, get64(t->item.f, rec(&t->item, i) + (uint64_t)t->i_name));
        if (msbt_get(&t->mitem, label, out, cap) && out[0]) return;
        break;
    }
    snprintf(out, cap, "%s", strncmp(iid, "IID_", 4) ? iid : iid + 4);
}

/* names of the ids in a data[] field, without repeats (pointers into one buffer of `cap` bytes) */
static int add_name(const char* nm, char* buf, size_t cap, size_t* w, const char** names, int k) {
    for (int j = 0; j < k; ++j)
        if (!strcmp(names[j], nm)) return k;
    const size_t l = strlen(nm) + 1;
    if (*w + l > cap) return k;
    memcpy(buf + *w, nm, l);
    names[k] = buf + *w;
    *w += l;
    return k + 1;
}

static int data_names(const Tables* t, const Blob* f, uint64_t o, char* buf, size_t cap, const char** names, int max) {
    const uint32_t n = data_count(f, o);
    int k = 0;
    size_t w = 0;
    for (uint32_t i = 0; i < n && k < max; ++i) {
        const char* id = data_elem(f, o, i);
        if (!id[0]) continue;
        char nm[96];
        item_name(t, id, nm, sizeof nm);
        k = add_name(nm, buf, cap, &w, names, k);
    }
    return k;
}

/* Gifts (items of the kind the favourites lists use) whose categories include one of the category ids in data[] field o of
 * the profile, without the gifts on the profile's own lists. */
static int category_gifts(const Tables* t, const Blob* f, uint64_t o, uint64_t r, char* buf, size_t cap, const char** names, int max) {
    const uint32_t nc = data_count(f, o);
    if (!nc || t->gift_kind < 0) return 0;
    const Blob* fi = t->item.f;
    int k = 0;
    size_t w = 0;
    for (uint32_t i = 0; i < t->item.count && k < max; ++i) {
        const uint64_t ir = rec(&t->item, i);
        if (get8(fi, ir + (uint64_t)t->i_kind) != t->gift_kind || get8(fi, ir + (uint64_t)t->i_use) != t->gift_use) continue;
        const char* iid = rec_id(&t->item, i);
        int listed = 0;
        const int own[2] = {t->f_glike, t->f_gdis};
        for (int l = 0; l < 2 && !listed; ++l)
            for (uint32_t e = 0; e < data_count(f, r + (uint64_t)own[l]) && !listed; ++e)
                if (!strcmp(data_elem(f, r + (uint64_t)own[l], e), iid)) listed = 1;
        if (listed) continue;
        int hit = 0;
        const uint32_t ni = data_count(fi, ir + (uint64_t)t->i_cls);
        for (uint32_t a = 0; a < ni && !hit; ++a) {
            const char* cls = data_elem(fi, ir + (uint64_t)t->i_cls, a);
            for (uint32_t b = 0; b < nc && !hit; ++b)
                if (cls[0] && !strcmp(cls, data_elem(f, o, b))) hit = 1;
        }
        if (!hit) continue;
        char nm[96];
        item_name(t, iid, nm, sizeof nm);
        k = add_name(nm, buf, cap, &w, names, k);
    }
    return k;
}

/* "+130 (33% Nv1->2, 13% Nv2->3 y Nv3->4, 16% Nv4->5)": levels that need the same points share an entry */
static void pct_text(const Tables* t, int pts, char* out, size_t cap) {
    size_t w = (size_t)snprintf(out, cap, "+%d", pts);
    for (int s = 0; s < t->nsteps && w < cap; ++s) {
        if (s > 0 && t->step[s] == t->step[s - 1]) continue;
        const int pct = (pts * 100 + t->step[s] / 2) / t->step[s];
        w += (size_t)snprintf(out + w, cap - w, TR("%s%d%% Nv%d->%d", "%s%d%% Lv%d->%d"), s ? ", " : " (", pct, s + 1, s + 2);
        for (int e = s + 1; e < t->nsteps && t->step[e] == t->step[s] && w < cap; ++e)
            w += (size_t)snprintf(out + w, cap - w, TR(" y Nv%d->%d", " and Lv%d->%d"), e + 1, e + 2);
    }
    if (t->nsteps && w < cap) snprintf(out + w, cap - w, ")");
}

/* The profile records of one character: the one Person names and the later ones, whose ids add a story tag in brackets. */
static void build_char(Tables* t, Char* c, uint32_t person_i, const char* prf, int rid, int recruit_lv) {
    person_name(t, person_i, c->name, sizeof c->name);
    c->recruit_lv = recruit_lv;
    int base = -1;
    for (uint32_t i = 0; i < t->profile.count; ++i)
        if (!strcmp(rec_id(&t->profile, i), prf)) base = (int)i;
    if (recruit_lv > 0) add_line(c, 0xE6C27AFFu, TR("%s: reclutable con support nivel %d", "%s: recruitable at support level %d"), c->name, recruit_lv);
    else add_line(c, 0xE6C27AFFu, "%s", c->name);
    if (base < 0) {
        add_line(c, 0, TR("Sin perfil de regalos en los datos del juego.", "No gift profile in the game data."));
        return;
    }
    const Blob* f = t->profile.f;
    const uint64_t r = rec(&t->profile, (uint32_t)base);
    char buf[4096];
    const char* names[64];
    int n;
    if (t->f_month >= 0 && t->f_day >= 0 && get8(f, r + (uint64_t)t->f_month))
        add_line(c, 0, TR("Cumpleaños: día %d del mes %d (ese día un regalo da %d puntos base)", "Birthday: day %d of month %d (a gift that day gives %d base points)"), get8(f, r + (uint64_t)t->f_day),
                 get8(f, r + (uint64_t)t->f_month), t->pts_birthday);
    char head[256];
    snprintf(head, sizeof head, TR("Favoritos (%d base):", "Favourites (%d base):"), t->pts_best);
    n = data_names(t, f, r + (uint64_t)t->f_glike, buf, sizeof buf, names, 64);
    add_list(c, 0x8FE08FFFu, head, names, n, 4);
    for (int k = 0; k < n && c->nfav < 12; ++k) snprintf(c->fav[c->nfav++], sizeof c->fav[0], "%s", names[k]);
    snprintf(head, sizeof head, TR("Odiados (%d base):", "Disliked (%d base):"), t->pts_worst);
    n = data_names(t, f, r + (uint64_t)t->f_gdis, buf, sizeof buf, names, 64);
    add_list(c, 0xE08F8FFFu, head, names, n, 4);
    for (int k = 0; k < n && c->ndis < 6; ++k) snprintf(c->dis[c->ndis++], sizeof c->dis[0], "%s", names[k]);
    /* gifts of the categories the profile likes or dislikes: how they count is not confirmed, so no number */
    n = category_gifts(t, f, r + (uint64_t)t->f_clike, r, buf, sizeof buf, names, 64);
    if (n) add_list(c, 0xB8D8B8FFu, TR("De categorías que le gustan (sin confirmar si cuentan como favorito):", "From categories they like (not confirmed to count as favourites):"), names, n, 4);
    n = category_gifts(t, f, r + (uint64_t)t->f_cdis, r, buf, sizeof buf, names, 64);
    if (n) add_list(c, 0xD8B8B8FFu, TR("De categorías que no le gustan (efecto sin confirmar):", "From categories they dislike (effect not confirmed):"), names, n, 4);
    add_line(c, 0x9A9A9AFFu, TR("Cualquier otro regalo cuenta como normal (%d base).", "Any other gift counts as normal (%d base)."), t->pts_normal);

    /* support per gift with each Flame Lord: base points times the affinity multiplier, as a share of each level's points */
    int header = 0;
    for (int l = 0; l < 4 && t->nsteps; ++l) {
        if (t->lord_rid[l] < 0) continue;
        const int a = rid == t->lord_rid[l] ? 0 : affinity(t, t->lord_rid[l], rid);
        if (a < 1 || a > 4) continue;
        if (!header++) add_line(c, 0xE6C27AFFu, TR("Support por regalo con cada Flame Lord:", "Support per gift with each Flame Lord:"));
        const int m = t->mult[a];
        c->lord_mult[l] = m;
        char fav[160], nor[160];
        pct_text(t, t->pts_best * m / 100, fav, sizeof fav);
        pct_text(t, t->pts_normal * m / 100, nor, sizeof nor);
        add_line(c, 0, TR("  %s (afinidad x%d.%d):", "  %s (affinity x%d.%d):"), t->lord_name[l], m / 100, (m % 100) / 10);
        add_line(c, 0, TR("     favorito %s", "     favourite %s"), fav);
        add_line(c, 0, "     normal %s", nor);
    }

    /* later profiles whose gifts differ */
    static char seen_lists[8][256];
    int nseen = 0;
    for (uint32_t i = 0; i < t->profile.count; ++i) {
        const char* id = rec_id(&t->profile, i);
        const size_t pl = strlen(prf);
        if ((int)i == base || strncmp(id, prf, pl) != 0 || strncmp(id + pl, "（", strlen("（")) != 0) continue;
        const uint64_t q = rec(&t->profile, i);
        /* the same lists as the base profile: nothing to show */
        int same = 1;
        const int fields[3] = {t->f_glike, t->f_gdis, t->f_clike};
        for (int k = 0; k < 3 && same; ++k) {
            const uint32_t na = data_count(f, r + (uint64_t)fields[k]), nb = data_count(f, q + (uint64_t)fields[k]);
            if (na != nb) same = 0;
            for (uint32_t e = 0; e < na && same; ++e)
                if (strcmp(data_elem(f, r + (uint64_t)fields[k], e), data_elem(f, q + (uint64_t)fields[k], e)) != 0) same = 0;
        }
        if (same) continue;
        /* the same favourites as a later profile already listed: one line is enough */
        n = data_names(t, f, q + (uint64_t)t->f_glike, buf, sizeof buf, names, 64);
        char joined[256];
        size_t w = 0;
        joined[0] = 0;
        for (int k = 0; k < n && w < sizeof joined; ++k) w += (size_t)snprintf(joined + w, sizeof joined - w, "%s|", names[k]);
        int seen = 0;
        for (int k = 0; k < nseen; ++k)
            if (!strcmp(seen_lists[k], joined)) seen = 1;
        if (seen) continue;
        if (nseen < 8) snprintf(seen_lists[nseen++], sizeof seen_lists[0], "%s", joined);
        add_list(c, 0x9A9A9AFFu, TR("Más adelante en la historia, favoritos:", "Later in the story, favourites:"), names, n, 4);
    }
}

static void free_files(void) {
    for (int i = 0; i < F_COUNT; ++i) {
        free(g_files[i].data);
        g_files[i].data = NULL;
    }
}

static int load_tables(void) {
    static Tables T;
    Tables* t = &T;
    for (int i = 0; i < F_MSG_ITEM; ++i)
        if (!g_files[i].data) {
            snprintf(g_error, sizeof g_error, TR("No se pudo leer %s del juego.", "Could not read %s from the game."), g_files[i].path);
            return 0;
        }
    if (!find_sheet(&g_files[F_PERSON], "個人", &t->person) || !find_sheet(&g_files[F_PROFILE], "プロフィール", &t->profile) ||
        !find_sheet(&g_files[F_ITEM], "アイテム", &t->item) || !find_sheet(&g_files[F_RELIANCE], "支援一覧", &t->rel) ||
        !find_sheet(&g_files[F_RELIANCE], "スカウト", &t->scout) || !find_sheet(&g_files[F_VARIABLE], "変数", &t->var)) {
        snprintf(g_error, sizeof g_error, TR("Las tablas del juego no tienen el formato esperado.", "The game tables are not in the expected format."));
        return 0;
    }
    t->p_name = field(&t->person, "名前");
    t->p_ident = field(&t->person, "識別子");
    t->p_rel = field(&t->person, "支援関係");
    t->p_prof = field(&t->person, "プロフィール");
    t->f_month = field(&t->profile, "月");
    t->f_day = field(&t->profile, "日");
    t->f_glike = field(&t->profile, "贈り物_好");
    t->f_gdis = field(&t->profile, "贈り物_嫌");
    t->f_clike = field(&t->profile, "分類_好");
    t->f_cdis = field(&t->profile, "分類_嫌");
    t->i_name = field(&t->item, "名前");
    t->i_kind = field(&t->item, "種類");
    t->i_use = field(&t->item, "用途");
    t->i_cls = field(&t->item, "分類");
    t->r_row = t->rel.nfields == 1 ? (int)get32(t->rel.f, get64(t->rel.f, t->rel.hdr + 0x18) + 0x20 + 0x1c) : -1;
    t->s_lv = field(&t->scout, "支援レベル");
    t->v_name = field(&t->var, "変数名");
    t->v_init = field(&t->var, "初期値");
    if (t->p_name < 0 || t->p_ident < 0 || t->p_rel < 0 || t->p_prof < 0 || t->f_glike < 0 || t->f_gdis < 0 || t->f_clike < 0 ||
        t->f_cdis < 0 || t->i_name < 0 || t->i_kind < 0 || t->i_use < 0 || t->i_cls < 0 || t->r_row < 0 || t->s_lv < 0 || t->v_name < 0 || t->v_init < 0) {
        snprintf(g_error, sizeof g_error, TR("A las tablas del juego les falta un campo esperado.", "The game tables lack an expected field."));
        return 0;
    }
    if (!msbt_open(&g_files[F_MSG_ITEM], &t->mitem) || !msbt_open(&g_files[F_MSG_PERSON], &t->mperson))
        logf_(1, "names in Msg/%s not found: ids are shown instead (set lang in gift_info.ini)", g_lang);

    t->pts_best = var_value(t, "支援_贈答_最良", 0);
    t->pts_normal = var_value(t, "支援_贈答_普通", 0);
    t->pts_worst = var_value(t, "支援_贈答_最悪", 0);
    t->pts_birthday = var_value(t, "支援_贈答_誕生日", 0);
    t->mult[1] = var_value(t, "支援_相性倍率_普通", 100);
    t->mult[2] = var_value(t, "支援_相性倍率_微良", 100);
    t->mult[3] = var_value(t, "支援_相性倍率_良好", 100);
    t->mult[4] = var_value(t, "支援_相性倍率_最良", 100);

    /* support level requirements: the records of group EID_支援レベル in Growth.bin's grouped sheet 経験値 */
    Sheet exp;
    if (find_sheet(&g_files[F_GROWTH], "経験値", &exp)) {
        const int f_lv = field(&exp, "LV"), f_need = field(&exp, "必要経験");
        const Blob* g = &g_files[F_GROWTH];
        const char* want = "EID_支援レベル";
        const char* s = NULL;
        for (uint64_t o = 0x20; o + strlen(want) < g->size && !s; ++o)
            if (!memcmp(g->data + o, want, strlen(want) + 1) && g->data[o - 1] == 0) s = (const char*)g->data + o;
        if (s && f_lv >= 0 && f_need >= 0) {
            const uint64_t ptr = (uint64_t)((const uint8_t*)s - g->data) - 0x20;
            for (uint64_t o = 8; o + exp.recsize <= g->size && t->nsteps < 8; o += 8) {
                if (get64(g, o) != ptr) continue;
                const uint64_t r = o - 8;
                const int lv = get8(g, r + (uint64_t)f_lv), need = get16(g, r + (uint64_t)f_need);
                if (lv == t->nsteps + 2 && need > 0) t->step[t->nsteps++] = need;
            }
        }
    }
    logf_(2, "gift points %d/%d/%d (birthday %d), affinity x%d/%d/%d/%d, %d support levels", t->pts_best, t->pts_normal, t->pts_worst,
          t->pts_birthday, t->mult[1], t->mult[2], t->mult[3], t->mult[4], t->nsteps);

    /* what kind of item a gift is: the kind of the first item on any favourites list */
    t->gift_kind = t->gift_use = -1;
    for (uint32_t i = 0; i < t->profile.count && t->gift_kind < 0; ++i) {
        const char* iid = data_elem(t->profile.f, rec(&t->profile, i) + (uint64_t)t->f_glike, 0);
        for (uint32_t k = 0; iid[0] && k < t->item.count; ++k)
            if (!strcmp(rec_id(&t->item, k), iid)) {
                t->gift_kind = get8(t->item.f, rec(&t->item, k) + (uint64_t)t->i_kind);
                t->gift_use = get8(t->item.f, rec(&t->item, k) + (uint64_t)t->i_use);
                break;
            }
    }

    for (int l = 0; l < 4; ++l) {
        char id[64];
        snprintf(id, sizeof id, "RID_%s", LORDS[l]);
        t->lord_rid[l] = rid_index(t, id);
        snprintf(id, sizeof id, "PID_%s", LORDS[l]);
        const int p = person_by_id(t, id);
        if (p >= 0) person_name(t, (uint32_t)p, t->lord_name[l], sizeof t->lord_name[l]);
        else snprintf(t->lord_name[l], sizeof t->lord_name[l], "%s", LORDS[l]);
        snprintf(g_lord_names[l], sizeof g_lord_names[l], "%s", t->lord_name[l]);
    }
    g_pts_best = t->pts_best;
    g_pts_normal = t->pts_normal;
    g_pts_worst = t->pts_worst;
    g_first_step = t->nsteps ? t->step[0] : 0;

    /* the identifiers of the recruitable characters, with the support level their scout needs */
    const char** scout_ident = (const char**)calloc(t->scout.count + 1, sizeof(char*));
    if (!scout_ident) {
        snprintf(g_error, sizeof g_error, TR("Sin memoria para leer las tablas.", "Out of memory reading the tables."));
        return 0;
    }
    for (uint32_t s = 0; s < t->scout.count; ++s) {
        const int p = person_by_id(t, rec_id(&t->scout, s));
        scout_ident[s] = p >= 0 ? str_at(t->person.f, get64(t->person.f, rec(&t->person, (uint32_t)p) + (uint64_t)t->p_ident)) : "";
    }

    /* one entry per character identifier that has a profile and a support relation: the first Person record that names both */
    g_chars = (Char*)calloc(t->person.count, sizeof(Char));
    if (!g_chars) {
        free(scout_ident);
        snprintf(g_error, sizeof g_error, TR("Sin memoria para leer las tablas.", "Out of memory reading the tables."));
        return 0;
    }
    for (uint32_t i = 0; i < t->person.count; ++i) {
        const uint64_t r = rec(&t->person, i);
        const char* ident = str_at(t->person.f, get64(t->person.f, r + (uint64_t)t->p_ident));
        const char* rid = str_at(t->person.f, get64(t->person.f, r + (uint64_t)t->p_rel));
        const char* prf = str_at(t->person.f, get64(t->person.f, r + (uint64_t)t->p_prof));
        if (!ident[0] || !rid[0] || !prf[0] || strlen(ident) >= sizeof g_chars[0].ident) continue;
        int dup = 0;
        for (int k = 0; k < g_nchars; ++k)
            if (!strcmp(g_chars[k].ident, ident)) dup = 1;
        if (dup) continue;
        /* recruitable: a scout record for any Person record with this identifier */
        int lv = 0;
        for (uint32_t s = 0; s < t->scout.count && !lv; ++s)
            if (!strcmp(scout_ident[s], ident)) lv = get8(t->scout.f, rec(&t->scout, s) + (uint64_t)t->s_lv);
        Char* c = &g_chars[g_nchars++];
        snprintf(c->ident, sizeof c->ident, "%s", ident);
        build_char(t, c, i, prf, rid_index(t, rid), lv);
    }
    free(scout_ident);
    int recruitable = 0;
    for (int k = 0; k < g_nchars; ++k) recruitable += g_chars[k].recruit_lv > 0;
    logf_(2, "%d characters with gift profiles, %d recruitable", g_nchars, recruitable);
    free(t->mitem.data);
    free(t->mperson.data);
    t->mitem.data = t->mperson.data = NULL;
    return 1;
}

/* ---------------------------------------------------------------- following the conversation */

#define TALK_SINGLETON 0x225c048ull   /* the talk menu's singleton pointer (bss) */
#define TALK_TARGET 0xd0              /* PersonData* in it */
#define PERSON_IDENT 0x28             /* const char* 識別子 in PersonData */

static int find_char(const char* ident) {
    for (int k = 0; k < g_nchars; ++k)
        if (!strcmp(g_chars[k].ident, ident)) return k;
    return -1;
}

/* "+16%  (+65)": the points of a gift with the chosen Flame Lord, as a share of the first support level */
static void card_value(int base, int mult, char* out, size_t cap) {
    const int pts = base * mult / 100;
    if (g_first_step > 0) snprintf(out, cap, "%d%%  (+%d)", (pts * 100 + g_first_step / 2) / g_first_step, pts);
    else snprintf(out, cap, "+%d", pts);
}

/* The card on screen ("crest.hud"): while talking to a recruitable character, their favourite gifts with the support each gives */
static void update_card(int now) {
    static int shown = -1, shown_lord = -2;
    if (!g_hud) return;
    const int lord = __atomic_load_n(&g_lord, __ATOMIC_RELAXED), bubble = __atomic_load_n(&g_bubble, __ATOMIC_RELAXED);
    const int want = bubble && now >= 0 && g_chars[now].recruit_lv > 0 ? now : -1;
    if (want == shown && lord == shown_lord && !__atomic_exchange_n(&g_settings_changed, 0, __ATOMIC_RELAXED)) return;
    shown = want;
    shown_lord = lord;
    if (want < 0) {
        g_hud->hide(g_api);
        return;
    }
    const Char* c = &g_chars[want];
    const int mult = lord >= 0 ? c->lord_mult[lord] : 0;
    const char* labels[16];
    const char* values[16];
    static char vbuf[16][48], lbuf[16][96];
    int n = 0;
    for (int k = 0; k < c->nfav && n < 13; ++k, ++n) {
        snprintf(lbuf[n], sizeof lbuf[n], "%s", c->fav[k]);
        if (mult) card_value(g_pts_best, mult, vbuf[n], sizeof vbuf[n]);
        else snprintf(vbuf[n], sizeof vbuf[n], "+%d base", g_pts_best);
        labels[n] = lbuf[n];
        values[n] = vbuf[n];
    }
    snprintf(lbuf[n], sizeof lbuf[n], TR("Otro regalo", "Other gift"));
    if (mult) card_value(g_pts_normal, mult, vbuf[n], sizeof vbuf[n]);
    else snprintf(vbuf[n], sizeof vbuf[n], "+%d base", g_pts_normal);
    labels[n] = lbuf[n];
    values[n] = vbuf[n];
    ++n;
    if (c->ndis > 0 && n < 16) {
        size_t w = (size_t)snprintf(lbuf[n], sizeof lbuf[n], TR("Odia: %s", "Dislikes: %s"), c->dis[0]);
        if (c->ndis > 1 && w < sizeof lbuf[n]) snprintf(lbuf[n] + w, sizeof lbuf[n] - w, TR(" y %d más", " and %d more"), c->ndis - 1);
        if (mult) card_value(g_pts_worst, mult, vbuf[n], sizeof vbuf[n]);
        else snprintf(vbuf[n], sizeof vbuf[n], "+%d base", g_pts_worst);
        labels[n] = lbuf[n];
        values[n] = vbuf[n];
        ++n;
    }
    char title[128], footer[160];
    snprintf(title, sizeof title, TR("%s - regalos favoritos", "%s - favourite gifts"), c->name);
    if (mult && g_first_step > 0)
        snprintf(footer, sizeof footer, TR("Con %s (x%d.%d), %% del support Nv1->2 (%d pts)", "With %s (x%d.%d), %% of support Lv1->2 (%d pts)"), g_lord_names[lord], mult / 100, (mult % 100) / 10, g_first_step);
    else if (lord >= 0)
        snprintf(footer, sizeof footer, TR("Sin afinidad con %s en los datos", "No affinity with %s in the data"), g_lord_names[lord]);
    else
        snprintf(footer, sizeof footer, TR("Elige tu Flame Lord en el panel del mod para ver el %%", "Pick your Flame Lord in the mod's panel to see the %%"));
    NxModHudCard card = {sizeof(NxModHudCard), title, n, labels, values, footer};
    g_hud->show(g_api, &card);
}

static void on_frame(Ctx* c, void* user) {
    (void)c;
    (void)user;
    if (!__atomic_load_n(&g_ready, __ATOMIC_ACQUIRE)) {
        const int ok = load_tables();
        free_files();
        __atomic_store_n(&g_ready, ok ? 1 : -1, __ATOMIC_RELEASE);
    }
    if (__atomic_load_n(&g_ready, __ATOMIC_ACQUIRE) != 1) return;
    const uint64_t slot = g_api->main_base + TALK_SINGLETON;
    uint64_t proc = 0, person = 0, ident = 0;
    if (g_api->is_mapped(slot, 8)) proc = *(volatile uint64_t*)slot;
    if (proc && g_api->is_mapped(proc + TALK_TARGET, 8)) person = *(volatile uint64_t*)(proc + TALK_TARGET);
    if (person && g_api->is_mapped(person + PERSON_IDENT, 8)) ident = *(volatile uint64_t*)(person + PERSON_IDENT);
    int now = -1, unknown = 0;
    if (ident && g_api->is_mapped(ident, 24)) {
        char id[24];
        memcpy(id, (const void*)ident, sizeof id);
        id[sizeof id - 1] = 0;
        now = find_char(id);
        unknown = now < 0;
    }
    if (now != g_talk && now >= 0) logf_(3, "talking to %s", g_chars[now].ident);
    g_talk = now;
    g_talk_unknown = unknown;
    if (now >= 0) g_last = now;
    update_card(now);
}

static void draw_char(const NxModUi* ui, const Char* c) {
    for (int i = 0; i < c->nlines; ++i) {
        if (c->lines[i].color) ui->text_colored(c->lines[i].color, c->lines[i].text);
        else ui->text(c->lines[i].text);
    }
}

static void panel(const NxModUi* ui, void* user) {
    (void)user;
    const int ready = __atomic_load_n(&g_ready, __ATOMIC_ACQUIRE);
    if (ready == 0) {
        ui->text_disabled(TR("Cargando los datos del juego...", "Loading the game data..."));
        return;
    }
    if (ready < 0) {
        ui->text_colored(0xE08F8FFFu, g_error);
        return;
    }
    char lord_line[96];
    const int lord = __atomic_load_n(&g_lord, __ATOMIC_RELAXED);
    snprintf(lord_line, sizeof lord_line, TR("Tu Flame Lord: %s", "Your Flame Lord: %s"), lord >= 0 ? g_lord_names[lord] : TR("sin elegir", "not chosen"));
    ui->text(lord_line);
    for (int l = 0; l < 4; ++l) {
        char label[96];
        snprintf(label, sizeof label, "%s##lord%d", g_lord_names[l], l);
        ui->same_line();
        if (ui->button(label)) {
            __atomic_store_n(&g_lord, l, __ATOMIC_RELAXED);
            save_settings();
        }
    }
    ui->same_line();
    if (ui->button(TR("Ninguno##lord", "None##lord"))) {
        __atomic_store_n(&g_lord, -1, __ATOMIC_RELAXED);
        save_settings();
    }
    if (g_hud) {
        int bubble = __atomic_load_n(&g_bubble, __ATOMIC_RELAXED);
        if (ui->checkbox(TR("Mostrar la burbuja al hablar con un reclutable", "Show the card when talking to a recruitable character"), &bubble)) {
            __atomic_store_n(&g_bubble, bubble, __ATOMIC_RELAXED);
            save_settings();
        }
    } else {
        ui->text_disabled(TR("La burbuja en pantalla necesita un Crest con crest.hud; aquí solo está este panel.", "The on-screen card needs a Crest with crest.hud; here there is only this panel."));
    }
    const int talk = g_talk, last = g_last;
    if (talk >= 0) {
        ui->separator(TR("Hablando con", "Talking to"));
        draw_char(ui, &g_chars[talk]);
    } else if (g_talk_unknown) {
        ui->text_disabled(TR("Este personaje no tiene perfil de regalos.", "This character has no gift profile."));
    } else if (last >= 0) {
        ui->separator(TR("Último personaje con el que hablaste", "Last character you talked to"));
        draw_char(ui, &g_chars[last]);
    } else {
        ui->text_disabled(TR("Habla con un personaje y abre este panel para ver sus regalos.", "Talk to a character and open this panel to see their gifts."));
    }
    ui->text_disabled(TR("Puntos base x afinidad con el Flame Lord; % sobre los puntos que pide cada nivel de support.", "Base points x affinity with the Flame Lord; % of the points each support level needs."));
    ui->separator(NULL);
    if (ui->tree_node(TR("Todos los reclutables", "All recruitable characters"), 0)) {
        for (int k = 0; k < g_nchars; ++k) {
            const Char* c = &g_chars[k];
            if (c->recruit_lv <= 0) continue;
            char label[96];
            snprintf(label, sizeof label, "%s##%s", c->name, c->ident);
            if (ui->tree_node(label, 0)) {
                draw_char(ui, c);
                ui->tree_pop();
            }
        }
        ui->tree_pop();
    }
}

/* ---------------------------------------------------------------- start */

/* gift_info.ini: what read_settings reads. From the panel (the present thread): a host file, no game state. */
static void save_settings(void) {
    char path[600], text[128];
    snprintf(path, sizeof path, "%s/gift_info.ini", g_dir);
    /* lang only when the player set it: otherwise the mod keeps following the game */
    const int n = snprintf(text, sizeof text, "%s%s%slord = %d\nbubble = %d\n", g_lang_from_ini ? "language = " : "", g_lang_from_ini ? g_lang : "",
                           g_lang_from_ini ? "\n" : "", g_lord, g_bubble);
    if (!g_api->write_file(path, text, (uint64_t)n)) logf_(1, "could not write %s", path);
    __atomic_store_n(&g_settings_changed, 1, __ATOMIC_RELAXED);
}

static void read_settings(const char* mod_dir) {
    snprintf(g_dir, sizeof g_dir, "%s", mod_dir ? mod_dir : "");
    char path[600], buf[1024];
    snprintf(path, sizeof path, "%s/gift_info.ini", g_dir);
    const int64_t n = g_api->read_file(path, buf, sizeof buf - 1);
    if (n <= 0) return;
    buf[n < (int64_t)sizeof buf - 1 ? n : (int64_t)sizeof buf - 1] = 0;
    for (char* line = strtok(buf, "\r\n"); line; line = strtok(NULL, "\r\n")) {
        char key[32], val[16];
        if (sscanf(line, " %31[a-z_] = %15[A-Za-z0-9-]", key, val) != 2) continue;
        /* `language`: the player's choice. The old `lang` key is ignored: earlier versions wrote lang = USes on every save */
        if (!strcmp(key, "language")) snprintf(g_lang, sizeof g_lang, "%s", val), g_lang_from_ini = 1;
        if (!strcmp(key, "lord")) g_lord = atoi(val) >= 0 && atoi(val) <= 3 && val[0] != '-' ? atoi(val) : -1;
        if (!strcmp(key, "bubble")) g_bubble = atoi(val) != 0;
    }
}

EXPORT int nxmod_early(const NxModApi* api, const char* mod_dir) {
    g_api = api;
    if (api->version < 5) return 1;   /* panels */
    read_settings(mod_dir);
    pick_language(api);
    static const char* const paths[F_MSG_ITEM] = {"GameData/Person.bin", "GameData/Profile.bin", "GameData/Item.bin",
                                                  "GameData/Reliance.bin", "GameData/Variable.bin", "GameData/Growth.bin"};
    for (int i = 0; i < F_MSG_ITEM; ++i) g_files[i].path = paths[i];
    snprintf(g_msg_item_path, sizeof g_msg_item_path, "Msg/%s/Item.msbt.zst", g_lang);
    snprintf(g_msg_person_path, sizeof g_msg_person_path, "Msg/%s/Person.msbt.zst", g_lang);
    g_files[F_MSG_ITEM].path = g_msg_item_path;
    g_files[F_MSG_PERSON].path = g_msg_person_path;
    for (int i = 0; i < F_COUNT; ++i)
        if (!api->edit_file(g_files[i].path, on_file, &g_files[i])) return 2;
    return 0;
}

EXPORT int nxmod_init(const NxModApi* api, const char* mod_dir) {
    (void)mod_dir;
    g_api = api;
    if (api->version < 5 || strcmp(api->game_id, "fefw") != 0) {
        free_files();
        return 1;
    }
    /* the build this mod reads: the talk menu code that loads the singleton and its target (adrp x8 / ldr x8,[x8,#0x48] /
     * ldr x0,[x8,#0xd0]) and the gift check's read of the identifier (ldr x8,[x0,#0x28]) */
    static const struct { uint64_t at; uint32_t insn; } sig[] = {
        {0xeb467c, 0x90009d48u}, {0xeb468c, 0xf9402508u}, {0xeb4690, 0xf9406900u}, {0xeb03d8, 0xf9401408u},
    };
    for (size_t i = 0; i < sizeof sig / sizeof sig[0]; ++i) {
        const uint64_t a = api->main_base + sig[i].at;
        if (!api->is_mapped(a, 4) || *(const uint32_t*)a != sig[i].insn) {
            logf_(0, "not the game build this mod was made for (update 131072): not started");
            free_files();
            return 3;
        }
    }
    if (api->version >= 6 && api->size >= offsetof(NxModApi, get_interface) + sizeof(api->get_interface))
        g_hud = (const NxModHudApi*)api->get_interface(api, NXMOD_HUD_INTERFACE, 1);
    logf_(2, g_hud ? "on-screen card available (crest.hud)" : "no crest.hud in this Crest: panel only");
    api->on_frame(on_frame, NULL);
    api->add_panel(TR("Regalos (gift info)", "Gift info"), panel, NULL);
    return 0;
}
