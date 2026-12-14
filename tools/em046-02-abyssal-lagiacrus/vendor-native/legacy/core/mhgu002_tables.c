/* MHGU002Core: 7-monster data pack loader + all fnhook_set chained guest hooks.
 * Strictly zero exefs/ files, zero shared ARC overrides, auto-padding fixed high-band IDs
 * so 001 can freely grow without ever breaking 002. */
#include "mhgu002_core.h"
#ifdef MHGU_GUEST_NRO
#include "../nro_port/build/mhgu002_guest_helpers.h"
#else
#include "mhgu002_arm_blob.h"
#endif
#include <stdio.h>
#include <stdlib.h>

/* ---- Loaded 002 data pack (host memory + guest arena staged strings/BUI) ---- */
typedef struct BinFile {
    uint8_t *raw;
    uint32_t size;
    const uint8_t *sec_file; uint32_t sec_file_sz;
    const uint8_t *sec_bui[3]; uint32_t sec_bui_sz[3]; /* [0]=BUI , [1]=BUI2, [2]=BUI4 */
    const uint8_t *sec_kirx; uint32_t sec_kirx_sz;
    const uint8_t *sec_tbla; uint32_t sec_tbla_sz;
    const uint8_t *sec_txta; uint32_t sec_txta_sz;
    uint32_t bui_guest_va[3]; /* 468-byte native rBui records in guest arena */
    uint32_t txta_guest_va;   /* copy of TXTA section in guest arena (for char* pointers!) */
} BinFile;

static BinFile g_bins[MG006_MONSTER_COUNT];
static float   g_nando_row141[8];
static uint8_t g_insect_row32[47];
static bool    g_extras_loaded;
static uint32_t g_scratch_va;     /* 16 KiB guest buffer for buffered reader & temp strings */
uint32_t        g_empty_str_va;   /* guest "" pointer for GMD auto-padding & no-CRO rows */
static uint32_t g_stage_qmsg_base = 125u;

static inline uint32_t rd_u32(const uint8_t *p, uint32_t off) {
    uint32_t v; memcpy(&v, p + off, 4); return v;
}
static inline uint16_t rd_u16(const uint8_t *p, uint32_t off) {
    uint16_t v; memcpy(&v, p + off, 2); return v;
}

static bool load_file_alloc(const char *path, uint8_t **out_buf, uint32_t *out_sz) {
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    if (sz <= 0 || sz > 16 * 1024 * 1024) { fclose(f); return false; }
    fseek(f, 0, SEEK_SET);
    uint8_t *b = (uint8_t *)malloc((size_t)sz);
    if (!b || fread(b, 1, (size_t)sz, f) != (size_t)sz) { free(b); fclose(f); return false; }
    fclose(f);
    *out_buf = b;
    *out_sz = (uint32_t)sz;
    return true;
}

static uint32_t build_guest_bui(uint16_t em_id, const uint8_t *sec, uint32_t sz) {
    if (!sec || sz < 8u) return 0;
    uint32_t va = arena_alloc(468u, 4u);
    if (!va) return 0;
    uint8_t *dst = (uint8_t *)g_ptr(va);
    uint32_t g = rd_u32(sec, 0), e = rd_u32(sec, 4);
    if (g > 18u) g = 18u;
    uint32_t o = 8u + ((2u * g + 3u) & ~3u);
    if (o + 4u * e > sz) e = (sz > o) ? (sz - o) / 4u : 0u;
    if (e > 106u) e = 106u;
    memcpy(dst + 4, &em_id, 2);
    memcpy(dst + 6, sec + 8, g);
    memcpy(dst + 0x18, sec + 8 + g, g);
    memcpy(dst + 0x2a, sec + o, 4u * e);
    return va;
}

bool mhgu002_load_data_pack(void) {
    if (!g_scratch_va) g_scratch_va = arena_alloc(16384u, 16u);
    if (!g_empty_str_va) g_empty_str_va = arena_alloc(4u, 4u);
    if (!g_scratch_va || !g_empty_str_va) return false;

    /* 1. Load core_extras.bin (em_nando_tbl[141] + insectData[32]) */
    char path[MAX_PATH * 2];
    snprintf(path, sizeof(path), "%s\\core_extras.bin", g_romfs_002_dir);
    uint8_t *eb = NULL; uint32_t esz = 0;
    if (load_file_alloc(path, &eb, &esz) && esz >= 96u && memcmp(eb, "M002", 4) == 0) {
        memcpy(g_nando_row141, eb + 16, 32);
        memcpy(g_insect_row32, eb + 48, 47);
        g_extras_loaded = true;
    }
    free(eb);

    /* 2. Load all 7 monster .bin files from mhgu_002/ */
    uint32_t loaded = 0;
    for (uint32_t m = 0; m < MG006_MONSTER_COUNT; m++) {
        BinFile *bf = &g_bins[m];
        memset(bf, 0, sizeof(*bf));
        snprintf(path, sizeof(path), "%s\\%s.bin", g_romfs_002_dir, k_monsters[m].key);
        if (!load_file_alloc(path, &bf->raw, &bf->size) || bf->size < 32u || memcmp(bf->raw, "MH4P", 4) != 0) {
            if (g_rt.log) g_rt.log("[MHGU002Core] WARN: missing %s\n", path);
            continue;
        }
        uint16_t nsec = rd_u16(bf->raw, 6);
        for (uint16_t i = 0; i < nsec; i++) {
            uint32_t doff = 32u + 12u * i;
            if (doff + 12u > bf->size) break;
            const char *tag = (const char *)(bf->raw + doff);
            uint32_t off = rd_u32(bf->raw, doff + 4);
            uint32_t sz = rd_u32(bf->raw, doff + 8);
            if (off + sz > bf->size) continue;
            const uint8_t *sec = bf->raw + off;
            if (memcmp(tag, "FILE", 4) == 0) { bf->sec_file = sec; bf->sec_file_sz = sz; }
            else if (memcmp(tag, "BUI ", 4) == 0) { bf->sec_bui[0] = sec; bf->sec_bui_sz[0] = sz; bf->bui_guest_va[0] = build_guest_bui(k_monsters[m].em_id, sec, sz); }
            else if (memcmp(tag, "BUI2", 4) == 0) { bf->sec_bui[1] = sec; bf->sec_bui_sz[1] = sz; bf->bui_guest_va[1] = build_guest_bui(k_monsters[m].em_id, sec, sz); }
            else if (memcmp(tag, "BUI4", 4) == 0) { bf->sec_bui[2] = sec; bf->sec_bui_sz[2] = sz; bf->bui_guest_va[2] = build_guest_bui(k_monsters[m].em_id, sec, sz); }
            else if (memcmp(tag, "KIRX", 4) == 0) { bf->sec_kirx = sec; bf->sec_kirx_sz = sz; }
            else if (memcmp(tag, "TBLA", 4) == 0) { bf->sec_tbla = sec; bf->sec_tbla_sz = sz; }
            else if (memcmp(tag, "TXTA", 4) == 0) {
                bf->sec_txta = sec; bf->sec_txta_sz = sz;
                bf->txta_guest_va = arena_alloc(sz, 4u);
                if (bf->txta_guest_va) memcpy(g_ptr(bf->txta_guest_va), sec, sz);
            }
        }
        loaded++;
    }
    if (g_rt.log)
        g_rt.log("[MHGU002Core] data pack loaded: %u/7 monster .bins, extras=%d\n", loaded, (int)g_extras_loaded);
    return loaded > 0;
}

void mhgu002_apply_file_manifests(uint32_t new_files_va) {
    if (!new_files_va) return;
    for (uint32_t m = 0; m < MG006_MONSTER_COUNT; m++) {
        const uint8_t *sf = g_bins[m].sec_file;
        if (!sf || g_bins[m].sec_file_sz < 212u) continue;
        uint32_t man_va = g_rd32(new_files_va + 4u * k_monsters[m].reg_idx);
        if (!man_va) continue;
        for (uint32_t k = 0; k < 51u; k++) {
            int32_t v = (int32_t)rd_u32(sf, 8u + 4u * k);
            if (v >= 0) g_wr32(man_va + 4u * k, (uint32_t)v);
        }
    }
}

/* ---- Guest call & hook chain utilities ---- */
uint32_t core_guest_call(Cpu *c, uint32_t target_va, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3) {
    uint32_t saved_r[16];
    uint32_t saved_pc = c->pc;
    memcpy(saved_r, c->r, sizeof(saved_r));
    c->r[0] = a0; c->r[1] = a1; c->r[2] = a2; c->r[3] = a3;
    c->r[14] = 0u; /* return sentinel */
    c->pc = target_va;
    GuestFn fn = g_rt.dispatch_lookup ? g_rt.dispatch_lookup(target_va) : NULL;
    if (fn) fn(c);
    else if (g_rt.rt_dispatch) g_rt.rt_dispatch(c);
    uint32_t ret = c->r[0];
    memcpy(c->r, saved_r, sizeof(saved_r));
    c->pc = saved_pc;
    return ret;
}

void core_call_prev(Cpu *c, uint32_t rva, uint32_t prev_owner) {
    uint32_t pc = MAIN + rva;
    if (prev_owner && !g_is_interp_stub(prev_owner, pc)) {
        c->pc = prev_owner;
        if (g_rt.rt_dispatch) g_rt.rt_dispatch(c);
        return;
    }
    if (g_rt.fnhook_call_original)
        g_rt.fnhook_call_original(c, pc);
}

/* ---- Hook slot registry ---- */
typedef struct CoreHook {
    uint32_t rva;
    const char *name;
    GuestFn fn;
    uint32_t hle;
    uint32_t prev;
    bool installed;
} CoreHook;

static CoreHook g_hooks[128];
static uint32_t g_hook_cnt;

static int find_hook_idx(uint32_t rva) {
    for (uint32_t i = 0; i < g_hook_cnt; i++)
        if (g_hooks[i].rva == rva) return (int)i;
    return -1;
}

static bool add_hook(uint32_t rva, const char *name, GuestFn fn) {
    if (g_hook_cnt >= 128u) return false;
    uint32_t pc = MAIN + rva;
    uint32_t hle = g_rt.hle_register(name, fn);
    if (!hle) return false;
    uint32_t prev = g_rt.fnhook_get ? g_rt.fnhook_get(pc) : 0u;
    if (!g_rt.fnhook_set(pc, hle)) return false;
    g_hooks[g_hook_cnt++] = (CoreHook){ rva, name, fn, hle, prev, true };
    return true;
}

/* ---- Helper: suffix match on GU resource path at res+0x8 ---- */
static bool res_path_ends(uint32_t res_va, const char *suffix) {
    char p[68];
    memcpy(p, g_ptr(res_va + 8u), 64);
    p[64] = 0;
    size_t lp = strlen(p), ls = strlen(suffix);
    return ls <= lp && _stricmp(p + lp - ls, suffix) == 0;
}

/* ---- 1. TBLA auto-padding & dynamic-appending table engine ----
 * Works identically for itemData (fixed base 3900), weaponNNBaseData/MsgData (fixed base 215),
 * PWL (top-down fixed base 195..199), and dynamic-append LevelData/Create/Process (base=0xFFFFFFFF)! */
static bool tbl_apply_block(Cpu *c, uint32_t res_va, const uint8_t *t_hdr, const uint8_t *sec, const char *path) {
    uint32_t alloc_rva = rd_u32(t_hdr, 8);
    uint32_t free_rva  = rd_u32(t_hdr, 12);
    uint32_t ctor_rva  = rd_u32(t_hdr, 16);
    uint32_t parse_rva = rd_u32(t_hdr, 20);
    uint16_t mem_sz    = rd_u16(t_hdr, 24);
    uint16_t rec_sz    = rd_u16(t_hdr, 26);
    uint32_t target_base = rd_u32(t_hdr, 28); /* fixed slot OR 0xFFFFFFFF for dynamic append */
    uint32_t n         = rd_u32(t_hdr, 32);
    uint32_t rec_off   = rd_u32(t_hdr, 36);

    uint32_t cur_cnt = g_rd32(res_va + 0x64u);
    uint32_t old_arr = g_rd32(res_va + 0x6cu);
    if (!old_arr || !n || !mem_sz) return false;

    uint32_t start_idx = (target_base == 0xFFFFFFFFu) ? cur_cnt : target_base;
    uint32_t new_cnt = (start_idx + n > cur_cnt) ? (start_idx + n) : cur_cnt;
    uint32_t wire_len = n * rec_sz;
    if (wire_len + 64u > 12288u) return false;

    /* Allocate new array using GU's own class allocator: new[](new_cnt * mem_sz + 8, 16) */
    uint32_t new_blk = core_guest_call(c, MAIN + alloc_rva, new_cnt * mem_sz + 8u, 16u, 0, 0);
    if (!new_blk) return false;
    g_wr32(new_blk + 0u, mem_sz);
    g_wr32(new_blk + 4u, new_cnt);
    uint32_t new_arr = new_blk + 8u;

    /* Copy existing elements (preserves ALL vanilla + ALL 001 records, even after colleague updates!) */
    memcpy(g_ptr(new_arr), g_ptr(old_arr), cur_cnt * mem_sz);

    /* Auto-pad any gap [cur_cnt .. start_idx) with valid ctor-initialized dummy elements! */
    for (uint32_t i = cur_cnt; i < start_idx; i++) {
        uint32_t elem = new_arr + i * mem_sz;
        memset(g_ptr(elem), 0, mem_sz);
        core_guest_call(c, MAIN + ctor_rva, elem, 0, 0, 0);
    }

    /* Stage buffered reader in guest scratch buffer (offset 0 = 24B struct reader, offset 64 = wire bytes + 64B zero pad) */
    uint32_t rdr_va = g_scratch_va;
    uint32_t buf_va = g_scratch_va + 64u;
    memcpy(g_ptr(buf_va), sec + rec_off, wire_len);
    memset(g_ptr(buf_va + wire_len), 0, 64u);
    g_wr32(rdr_va + 0u,  MAIN + 0x1787ad0u + 8u); /* cBinaryReader vtable */
    g_wr32(rdr_va + 4u,  0u);
    g_wr32(rdr_va + 8u,  buf_va);
    g_wr32(rdr_va + 12u, 0u);
    g_wr32(rdr_va + 16u, wire_len + 64u);
    g_wr32(rdr_va + 20u, wire_len + 64u);

    /* Construct and parse each 002 record at [start_idx + i] using GU's exact native parser! */
    bool is_level = strstr(path, "LevelData") != NULL;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t elem = new_arr + (start_idx + i) * mem_sz;
        memset(g_ptr(elem), 0, mem_sz);
        core_guest_call(c, MAIN + ctor_rva, elem, 0, 0, 0);
        core_guest_call(c, MAIN + parse_rva, elem, rdr_va, 0, 0);
        /* For dynamically appended weaponNNLevelData, update mIndex (+4) to exact live row index! */
        if (is_level && target_base == 0xFFFFFFFFu)
            g_wr32(elem + 4u, start_idx + i);
    }

    if (g_rd32(rdr_va + 12u) != wire_len) {
        if (g_rt.log) g_rt.log("[MHGU002Core] WARN: %s parse consumed %u != %u\n", path, g_rd32(rdr_va + 12u), wire_len);
        core_guest_call(c, MAIN + free_rva, new_blk, 0, 0, 0);
        return false;
    }

    /* Commit grown table and free old block */
    core_guest_call(c, MAIN + free_rva, old_arr - 8u, 0, 0, 0);
    g_wr32(res_va + 0x6cu, new_arr);
    g_wr32(res_va + 0x64u, new_cnt);
    return true;
}

static uint16_t g_kirx_ok[MG006_MONSTER_COUNT];

static int parse_level_class(const char *path) {
    size_t len = strlen(path);
    if (len < 11 || strcmp(path + len - 9, "LevelData") != 0) return -1;
    char a = path[len - 11], b = path[len - 10];
    return (a >= '0' && a <= '9' && b >= '0' && b <= '9') ? (a - '0') * 10 + (b - '0') : -1;
}

static void apply_tbla_for_resource(Cpu *c, uint32_t res_va) {
    mhgu002_extend_reg_tables_once();
    for (uint32_t m = 0; m < MG006_MONSTER_COUNT; m++) {
        const uint8_t *s = g_bins[m].sec_tbla;
        if (!s) continue;
        uint32_t n = rd_u32(s, 0);
        for (uint32_t i = 0; i < n; i++) {
            const uint8_t *t = s + 4u + 40u * i;
            const char *path = (const char *)(s + rd_u32(t, 0));
            if (!res_path_ends(res_va, path)) continue;
            bool ok = tbl_apply_block(c, res_va, t, s, path);
            int nn = parse_level_class(path);
            if (nn >= 0 && nn < 16 && ok)
                g_kirx_ok[m] |= (uint16_t)(1u << nn);
        }
    }
    /* Shen Gaoren GS PWL fix (build_mg005_extension.py:768): pl_w00 model 125 disp = 1 */
    if (res_path_ends(res_va, "weapon\\w00\\pwl\\pl_w00")) {
        uint32_t n = g_rd32(res_va + 0x64u), arr = g_rd32(res_va + 0x6cu);
        if (arr && 125u < n && g_rd32(arr + 20u * 125u + 8u) == 0u)
            g_wr32(arr + 20u * 125u + 8u, 1u);
    }
}

/* Unified post-hook handler for rItemData (0x192340), rPlayerWeaponList (0x2728d4), and all 46 gear loaders */
static void hook_table_loader(Cpu *c) {
    uint32_t rva = c->pc - MAIN;
    /* Find which hook entry owns this call (c->pc may be HLE addr, so match via hle!) */
    int idx = -1;
    for (uint32_t i = 0; i < g_hook_cnt; i++) {
        if (g_hooks[i].hle == c->pc || MAIN + g_hooks[i].rva == c->pc) { idx = (int)i; break; }
    }
    if (idx < 0) return;
    rva = g_hooks[idx].rva;
    uint32_t res_va = c->r[0];
    core_call_prev(c, rva, g_hooks[idx].prev);
    if (c->r[0] == 1u && res_va)
        apply_tbla_for_resource(c, res_va);
}

/* ---- 2. rEmNandoTbl::load (0x58a60) — append row 141 for Dire Miralis ---- */
static void hook_nando_load(Cpu *c) {
    int idx = find_hook_idx(0x58a60u);
    uint32_t res_va = c->r[0];
    core_call_prev(c, 0x58a60u, idx >= 0 ? g_hooks[idx].prev : 0u);
    if (c->r[0] != 1u || !res_va || !g_extras_loaded) return;
    uint32_t cnt = g_rd32(res_va + 0x68u);
    uint32_t old = g_rd32(res_va + 0x64u);
    if (!old || cnt >= 142u) return;
    uint32_t new_arr = core_guest_call(c, MAIN + 0x7af3a0u, 142u * 32u, 0, 0, 0);
    if (!new_arr) return;
    memset(g_ptr(new_arr), 0, 142u * 32u);
    memcpy(g_ptr(new_arr), g_ptr(old), cnt * 32u);
    memcpy(g_ptr(new_arr + 141u * 32u), g_nando_row141, 32u);
    g_wr32(res_va + 0x64u, new_arr);
    g_wr32(res_va + 0x68u, 142u);
}

/* ---- 3. rInsectData::load (0x12c2b0) — append row 32 (黑冠冥虫) for Morudomunto ---- */
static void hook_insect_load(Cpu *c) {
    int idx = find_hook_idx(0x12c2b0u);
    uint32_t res_va = c->r[0];
    core_call_prev(c, 0x12c2b0u, idx >= 0 ? g_hooks[idx].prev : 0u);
    if (c->r[0] != 1u || !res_va || !g_extras_loaded) return;
    uint32_t cnt = g_rd32(res_va + 0x64u);
    uint32_t old = g_rd32(res_va + 0x6cu);
    if (!old || cnt >= 33u) return;

    uint32_t new_blk = core_guest_call(c, MAIN + 0xec98cu, 33u * 0x38u + 8u, 16u, 0, 0);
    if (!new_blk) return;
    g_wr32(new_blk + 0u, 0x38u);
    g_wr32(new_blk + 4u, 33u);
    uint32_t new_arr = new_blk + 8u;
    memcpy(g_ptr(new_arr), g_ptr(old), cnt * 0x38u);
    for (uint32_t i = cnt; i < 33u; i++) {
        memset(g_ptr(new_arr + i * 0x38u), 0, 0x38u);
        core_guest_call(c, MAIN + 0xec9f4u, new_arr + i * 0x38u, 0, 0, 0);
    }
    /* Deserialize row 32 using GU's native cInsectData::read (0xed7d8) */
    uint32_t rdr_va = g_scratch_va, buf_va = g_scratch_va + 64u;
    memcpy(g_ptr(buf_va), g_insect_row32, 47u);
    memset(g_ptr(buf_va + 47u), 0, 64u);
    g_wr32(rdr_va + 0u, MAIN + 0x1787ad0u + 8u);
    g_wr32(rdr_va + 4u, 0u);
    g_wr32(rdr_va + 8u, buf_va);
    g_wr32(rdr_va + 12u, 0u);
    g_wr32(rdr_va + 16u, 47u + 64u);
    g_wr32(rdr_va + 20u, 47u + 64u);
    core_guest_call(c, MAIN + 0xed7d8u, new_arr + 32u * 0x38u, rdr_va, 0, 0);
    if (g_rd32(rdr_va + 12u) != 47u) {
        core_guest_call(c, MAIN + 0xec9c8u, new_blk, 0, 0, 0);
        return;
    }
    core_guest_call(c, MAIN + 0xec9c8u, old - 8u, 0, 0, 0);
    g_wr32(res_va + 0x6cu, new_arr);
    g_wr32(res_va + 0x64u, 33u);
}

/* ---- 4. rGUIMessage::load (0xb839a8) — auto-pad & inject 7-language TXTA strings ---- */
static const char *k_langs[7] = { "eng", "fre", "ger", "ita", "spa", "chT", "chS" };

static void gmd_apply_txta(Cpu *c, uint32_t msg_va) {
    uint32_t name_va = g_rd32(msg_va + 0x8cu);
    uint32_t old_arr = g_rd32(msg_va + 0x98u);
    if (!name_va || !old_arr) return;
    const char *gname = (const char *)g_ptr(name_va);
    char path[68];
    memcpy(path, g_ptr(msg_va + 8u), 64);
    path[64] = 0;
    const char *suffix = strrchr(path, '_');
    uint32_t lang = 0;
    if (suffix) {
        suffix++;
        for (uint32_t k = 0; k < 7u; k++)
            if (_stricmp(suffix, k_langs[k]) == 0) { lang = k; break; }
    }

    for (uint32_t m = 0; m < MG006_MONSTER_COUNT; m++) {
        const uint8_t *s = g_bins[m].sec_txta;
        uint32_t gva = g_bins[m].txta_guest_va;
        if (!s || !gva) continue;
        uint32_t n = rd_u32(s, 0);
        for (uint32_t i = 0; i < n; i++) {
            const uint8_t *t = s + 4u + 16u * i;
            const char *tname = (const char *)(s + rd_u32(t, 0));
            if (strcmp(gname, tname) != 0) continue;
            uint32_t target_base = rd_u32(t, 4);
            uint32_t cnt = rd_u32(t, 8);
            uint32_t offs_off = rd_u32(t, 12);
            uint32_t cur_cnt = g_rd32(msg_va + 0x88u);
            uint32_t cur_arr = g_rd32(msg_va + 0x98u);
            uint32_t start = (target_base == 0xFFFFFFFFu) ? cur_cnt : target_base;
            if (strcmp(gname, "questMessage") == 0) {
                g_stage_qmsg_base = start;
                if (m == 0u) g_wr32(MG006_HELPER_HDR_VA + MG006_HDR_QMSG_FORTRESS, start);
                else if (m == 1u) g_wr32(MG006_HELPER_HDR_VA + MG006_HDR_QMSG_TOWER, start);
                else if (m == 2u && cnt >= 2u) {
                    g_wr32(MG006_HELPER_HDR_VA + MG006_HDR_QMSG_RUINS, start);
                    g_wr32(MG006_HELPER_HDR_VA + MG006_HDR_QMSG_TAINTED, start + 1u);
                }
            }
            uint32_t new_cnt = (start + cnt > cur_cnt) ? (start + cnt) : cur_cnt;

            uint32_t new_arr = cur_arr;
            if (new_cnt > cur_cnt) {
                /* Call msg->vt[0x40/4](msg, new_cnt * 4) — GU's resource allocator */
                uint32_t vt = g_rd32(msg_va);
                uint32_t alloc_fn = g_rd32(vt + 0x40u);
                new_arr = core_guest_call(c, alloc_fn, msg_va, new_cnt * 4u, 0, 0);
                if (!new_arr) continue;
                memcpy(g_ptr(new_arr), g_ptr(cur_arr), cur_cnt * 4u);
                for (uint32_t k = cur_cnt; k < new_cnt; k++)
                    g_wr32(new_arr + 4u * k, g_empty_str_va);
                g_wr32(msg_va + 0x98u, new_arr);
                g_wr32(msg_va + 0x88u, new_cnt);
            }
            const uint8_t *lang_offs = s + offs_off + 4u * cnt * lang;
            for (uint32_t k = 0; k < cnt; k++) {
                uint32_t str_rel = rd_u32(lang_offs, 4u * k);
                g_wr32(new_arr + 4u * (start + k), gva + str_rel);
            }
        }
    }
}

static void hook_gmd_load(Cpu *c) {
    int idx = find_hook_idx(0xb839a8u);
    uint32_t msg_va = c->r[0];
    core_call_prev(c, 0xb839a8u, idx >= 0 ? g_hooks[idx].prev : 0u);
    if (c->r[0] == 1u && msg_va)
        gmd_apply_txta(c, msg_va);
}

/* ---- 5. Save-safe 12-bit item obtained bitset & item box sort (3900..3951 <= 4095) ---- */
static uint32_t obtained_word_va(uint32_t user_va, uint32_t id, uint32_t *out_bit) {
    if (!user_va || id < 3008u || id >= MG006_ITEM_CAP) return 0;
    uint32_t k = id - 3008u;
    *out_bit = 1u << (k & 31u);
    return user_va + 0x3700u + 4u * (k >> 5);
}

static void hook_obtained_set(Cpu *c) {
    uint32_t id = c->r[1] & 0xFFFFu;
    if (id >= 3008u && id < MG006_ITEM_CAP) {
        uint32_t bit = 0, wva = obtained_word_va(c->r[0], id, &bit);
        if (wva) g_wr32(wva, g_rd32(wva) | bit);
        return;
    }
    int idx = find_hook_idx(0x1943d4u);
    core_call_prev(c, 0x1943d4u, idx >= 0 ? g_hooks[idx].prev : 0u);
}

static void hook_obtained_clear(Cpu *c) {
    uint32_t id = c->r[1] & 0xFFFFu;
    if (id >= 3008u && id < MG006_ITEM_CAP) {
        uint32_t bit = 0, wva = obtained_word_va(c->r[0], id, &bit);
        if (wva) g_wr32(wva, g_rd32(wva) & ~bit);
        return;
    }
    int idx = find_hook_idx(0x194408u);
    core_call_prev(c, 0x194408u, idx >= 0 ? g_hooks[idx].prev : 0u);
}

static void hook_obtained_test(Cpu *c) {
    uint32_t id = c->r[1] & 0xFFFFu;
    if (id >= 3008u && id < MG006_ITEM_CAP) {
        uint32_t bit = 0, wva = obtained_word_va(c->r[0], id, &bit);
        c->r[0] = (wva && (g_rd32(wva) & bit)) ? 1u : 0u;
        return;
    }
    int idx = find_hook_idx(0x19443cu);
    core_call_prev(c, 0x19443cu, idx >= 0 ? g_hooks[idx].prev : 0u);
}

static void hook_item_box_sort(Cpu *c) {
    /* Exact MHGU-DE 12-bit safe item_box_sort (handles all 0..4095 IDs cleanly with zero stack overrun!) */
    uint32_t box = c->r[0];
    uint32_t user = g_rd32(MAIN + 0x1897f78u);
    uint32_t mgr = g_rd32(MAIN + 0x18583a8u);
    if (!box || !user || !mgr) return;
    uint32_t bits = g_rd32(user + 0x958u);
    int16_t pages = (int16_t)core_guest_call(c, MAIN + 0x525878u, user, 0, 0, 0);
    int32_t s = 1000 + 300 * (int32_t)pages + 200 * (int32_t)(((bits >> 21) & 1u) + ((bits >> 22) & 1u));
    uint32_t slots = (s < 0) ? 0u : ((uint32_t)s > 2300u ? 2300u : (uint32_t)s);

    uint32_t sum[4096];
    uint32_t ent[2300], key[2300];
    memset(sum, 0, sizeof(sum));
    for (uint32_t k = 0; k < slots; k++) {
        g_wr16(box + 0x240au + 4u * k, 0);
        g_wr16(box + 0x240au + 4u * k + 2u, 0);
        g_wr16(box + 0x47fau + 2u * k, 0xFFFFu);
        uint16_t id = g_rd16(box + 0x1au + 4u * k);
        int16_t cnt = (int16_t)g_rd16(box + 0x1au + 4u * k + 2u);
        if (id < 4096u && cnt > 0) sum[id] += (uint32_t)cnt;
    }
    uint32_t n = 0;
    for (uint32_t id = 0; id < 4096u; id++) {
        if (!sum[id]) continue;
        uint32_t rec = core_guest_call(c, MAIN + 0x194228u, mgr, id, 0, 0);
        uint32_t k = rec ? g_rd16(rec + 0x10u) : (0x10000u + id);
        for (uint32_t rem = sum[id]; rem && n < 2300u; n++) {
            uint32_t q = rem >= 99u ? 99u : rem;
            ent[n] = id | (q << 16);
            key[n] = k;
            rem -= q;
        }
    }
    for (uint32_t i = 1; i < n; i++) {
        uint32_t e = ent[i], k = key[i], j = i;
        while (j > 0 && (k < key[j - 1] || (k == key[j - 1] && (int16_t)(e >> 16) > (int16_t)(ent[j - 1] >> 16)))) {
            ent[j] = ent[j - 1]; key[j] = key[j - 1]; j--;
        }
        ent[j] = e; key[j] = k;
    }
    for (uint32_t k = 0; k < n; k++) {
        g_wr16(box + 0x240au + 4u * k, (uint16_t)(ent[k] & 0xFFFFu));
        g_wr16(box + 0x240au + 4u * k + 2u, (uint16_t)(ent[k] >> 16));
    }
}

/* ---- 6. KIRX 4U sharpness (0xf4724) ---- */
static void hook_kire_slash(Cpu *c) {
    uint32_t o = c->r[0], colour = c->r[1];
    if (o && colour <= 6u) {
        static const uint32_t k_vt[11] = {
            0x1737c24u, 0x17381acu, 0x1738734u, 0x1738cbcu, 0x1739d54u, 0x173a2dcu,
            0x173a864u, 0x173b374u, 0x173b8fcu, 0x173be84u, 0x173c40cu,
        };
        static const uint8_t k_nn[11] = { 0, 1, 2, 3, 7, 8, 9, 11, 12, 13, 14 };
        uint32_t vt = g_rd32(o);
        uint8_t nn = 16;
        for (uint32_t i = 0; i < 11u; i++) if (vt == MAIN + k_vt[i]) { nn = k_nn[i]; break; }
        if (nn < 16u) {
            uint8_t wid = g_rd8(o + 8u), lv = g_rd8(o + 9u), kt = g_rd8(o + 10u);
            for (uint32_t m = 0; m < MG006_MONSTER_COUNT; m++) {
                const uint8_t *s = g_bins[m].sec_kirx;
                if (!s || !(g_kirx_ok[m] & (1u << nn))) continue;
                uint32_t n = rd_u32(s, 0);
                for (uint32_t i = 0; i < n; i++) {
                    const uint8_t *e = s + 4u + 20u * i;
                    if (e[0] == nn && e[1] == wid && e[2] == lv && e[3] == kt) {
                        c->r[0] = rd_u16(e, 4u + 2u * colour);
                        return;
                    }
                }
            }
        }
    }
    int idx = find_hook_idx(0xf4724u);
    core_call_prev(c, 0xf4724u, idx >= 0 ? g_hooks[idx].prev : 0u);
}

/* ---- 7. BUI break rewards (0x3a3874) & Shen/Yama reward bundle (0x38211c) ---- */
static void hook_bui_record(Cpu *c) {
    uint32_t em = c->r[1] & 0xFFFFu;
    uint32_t qid = core_quest_id();
    int match_m = -1;
    for (uint32_t m = 0; m < MG006_MONSTER_COUNT; m++) {
        if (em == k_monsters[m].em_id) { match_m = (int)m; break; }
        if ((k_monsters[m].quests[0] == qid || k_monsters[m].quests[1] == qid) && qid != 0u) {
            if ((em == 58u && (m == 3 || m == 4)) || (em == 13u && m == 5) || (em == 72u && m == 6) ||
                (k_monsters[m].standin_id && em == k_monsters[m].standin_id)) {
                match_m = (int)m; break;
            }
        }
    }
    if (match_m >= 0) {
        uint32_t va = g_bins[match_m].bui_guest_va[2]; /* BUI4 (G-rank) */
        if (!va) va = g_bins[match_m].bui_guest_va[0]; /* BUI  */
        if (!va) va = g_bins[match_m].bui_guest_va[1]; /* BUI2 */
        if (va) { c->r[0] = va; return; }
    }
    int idx = find_hook_idx(0x3a3874u);
    core_call_prev(c, 0x3a3874u, idx >= 0 ? g_hooks[idx].prev : 0u);
}

static void hook_shen_reward_bundle(Cpu *c) {
    uint32_t qid = core_quest_id();
    /* Remapped Shen items: 3900..3904, 3905..3909; Yama items: 3910..3914, 3915..3918! */
    if ((qid == 11580u || qid == 11581u) && c->r[0] && c->r[2] && c->r[1] == 0u && c->r[3] <= 8u) {
        uint32_t pool = c->r[2];
        uint16_t first = g_rd16(pool + 2u);
        uint32_t cnt = 0;
        if (qid == 11580u && (first == 3900u || first == 3905u)) cnt = 5u;
        else if (qid == 11581u && first == 3910u) cnt = 5u;
        else if (qid == 11581u && first == 3915u) cnt = 4u;
        if (cnt && c->r[3] >= cnt) {
            uint8_t w = (cnt == 5u) ? 20u : 25u;
            bool ok = (g_rd8(pool + 4u * cnt) == 255u);
            for (uint32_t i = 0; ok && i < cnt; i++)
                if (g_rd8(pool + 4u * i) != w || g_rd8(pool + 4u * i + 1u) != 1u || g_rd16(pool + 4u * i + 2u) != first + i)
                    ok = false;
            uint32_t out = ok ? g_rd32(c->r[0]) : 0u;
            if (out) {
                for (uint32_t i = 0; i < cnt; i++) {
                    g_wr16(out + 4u * i, (uint16_t)(first + i));
                    g_wr16(out + 4u * i + 2u, 1u);
                }
                c->r[0] = cnt;
                return;
            }
        }
    }
    int idx = find_hook_idx(0x38211cu);
    core_call_prev(c, 0x38211cu, idx >= 0 ? g_hooks[idx].prev : 0u);
}

/* ---- 8. Quests: quest_group_append (0x39bb30) & quest_unlocked (0x3b2174) ---- */
static void hook_quest_group_append(Cpu *c) {
    int idx = find_hook_idx(0x39bb30u);
    uint32_t grp = c->r[0];
    core_call_prev(c, 0x39bb30u, idx >= 0 ? g_hooks[idx].prev : 0u);
    if (c->r[0] != 1u || !grp) return;
    mhgu002_extend_reg_tables_once();

    uint32_t n = g_rd32(grp + 0x64u), e = g_rd32(grp + 0x6cu);
    if (!n || !e) return;
    /* Collect any of our 8 quests not yet present in quest_group */
    uint32_t add[MG006_QUEST_COUNT], add_n = 0;
    for (uint32_t k = 0; k < MG006_QUEST_COUNT; k++) {
        uint32_t q = k_quests_002[k];
        bool exists = false;
        for (uint32_t i = 0; i < n; i++)
            if (g_rd32(e + 12u * i + 4u) == q) { exists = true; break; }
        if (!exists) add[add_n++] = q;
    }
    if (!add_n) return;

    uint32_t new_n = n + add_n;
    uint32_t blk = core_guest_call(c, MAIN + 0x37a5ecu, 12u * new_n + 8u, 16u, 0, 0);
    if (!blk) return;
    g_wr32(blk + 0u, 12u);
    g_wr32(blk + 4u, new_n);
    uint32_t ne = blk + 8u;
    for (uint32_t i = 0; i < new_n; i++)
        core_guest_call(c, MAIN + 0x37a654u, ne + 12u * i, 0, 0, 0);
    for (uint32_t i = 0; i < n; i++) {
        g_wr32(ne + 12u * i + 4u, g_rd32(e + 12u * i + 4u));
        g_wr8(ne + 12u * i + 8u, g_rd8(e + 12u * i + 8u));
        g_wr8(ne + 12u * i + 9u, g_rd8(e + 12u * i + 9u));
        g_wr8(ne + 12u * i + 10u, g_rd8(e + 12u * i + 10u));
    }
    for (uint32_t k = 0; k < add_n; k++) {
        uint32_t q = add[k];
        g_wr32(ne + 12u * (n + k) + 4u, q);
        g_wr8(ne + 12u * (n + k) + 8u, 0u);
        g_wr8(ne + 12u * (n + k) + 9u, 0u);
        g_wr8(ne + 12u * (n + k) + 10u, (q >= 10000u && q < 11000u) ? 0u : 1u);
    }
    /* Free old block cleanly */
    for (int32_t i = (int32_t)n - 1; i >= 0; i--)
        core_guest_call(c, MAIN + 0x37a684u, e + 12u * (uint32_t)i, 0, 0, 0);
    core_guest_call(c, MAIN + 0x37a628u, e - 8u, 0, 0, 0);
    g_wr32(grp + 0x6cu, ne);
    g_wr32(grp + 0x64u, new_n);
}

static bool is_our_quest(uint32_t q) {
    for (uint32_t i = 0; i < MG006_QUEST_COUNT; i++)
        if (k_quests_002[i] == q) return true;
    return false;
}

/* GU rejects the private 115xx range before requesting its questData.
 * Reuse the established Shen classification fix: substitute only while the
 * original rank predicates run. Identity, resource names and clear bits stay
 * at 115xx. Ceadeus keeps its original Hub HR7 board; the other seven use G4. */
static uint32_t quest_classification_id(uint32_t q) {
    if (!is_our_quest(q)) return q;
    return q == 11586u ? 10701u : 11401u;
}
#ifdef MHGU_GUEST_NRO
/* Enter after GU saves the caller registers. Resume its original instructions
 * on that same guest stack using the bridge's existing tail-return slot.
 * This also reaches the predicates from 0.17.9's interpreted caller, whose
 * internal BL otherwise reads the kept original entry words. */
#define QUEST_LOAD_CLASS_RVA 0x3b8094u
#define QUEST_G_RANK_CLASS_RVA 0x3b9e54u
static void hook_quest_load_class(Cpu *c) {
    c->r[1] = quest_classification_id(c->r[1]);
    g_rt.fnhook_call_original(c, MAIN + QUEST_LOAD_CLASS_RVA);
}
static void hook_quest_g_rank_class(Cpu *c) {
    c->r[1] = quest_classification_id(c->r[1]);
    g_rt.fnhook_call_original(c, MAIN + QUEST_G_RANK_CLASS_RVA);
}
#else
#define QUEST_LOAD_CLASS_RVA 0x3b8090u
#define QUEST_G_RANK_CLASS_RVA 0x3b9e50u
static void hook_quest_load_class(Cpu *c) {
    uint32_t q = c->r[1];
    c->r[1] = quest_classification_id(q);
    int idx = find_hook_idx(QUEST_LOAD_CLASS_RVA);
    core_call_prev(c, QUEST_LOAD_CLASS_RVA, idx >= 0 ? g_hooks[idx].prev : 0u);
    c->r[1] = q;
}
static void hook_quest_g_rank_class(Cpu *c) {
    uint32_t q = c->r[1];
    c->r[1] = quest_classification_id(q);
    int idx = find_hook_idx(QUEST_G_RANK_CLASS_RVA);
    core_call_prev(c, QUEST_G_RANK_CLASS_RVA, idx >= 0 ? g_hooks[idx].prev : 0u);
    c->r[1] = q;
}
#endif

static void hook_quest_unlocked(Cpu *c) {
    if (is_our_quest(c->r[1])) {
        c->r[0] = 1u;
        return;
    }
    int idx = find_hook_idx(0x3b2174u);
    core_call_prev(c, 0x3b2174u, idx >= 0 ? g_hooks[idx].prev : 0u);
}

/* ---- 9. Monster routing, standin swap, CRO/preload lifecycle, name_index, file_id, em_record, stage_path ---- */
typedef struct StandinPair {
    uint16_t orig_id;
    uint16_t actual_id;
} StandinPair;

static StandinPair g_standin_map[16];
static uint32_t    g_standin_map_cnt;

typedef struct EmArcRootEntry {
    uint16_t root_id;
    uint8_t  active;
    uint8_t  sidecar_cnt;
    uint16_t sidecars[16];
} EmArcRootEntry;

static EmArcRootEntry g_em_arc_roots[16];
static uint32_t       g_em_arc_req_depth;

static void reset_standin_map(void) {
    g_standin_map_cnt = 0;
    memset(g_standin_map, 0, sizeof(g_standin_map));
    g_em_arc_req_depth = 0;
    /* NOTE: Do NOT wipe g_em_arc_roots here! In real GU, 0x62e4 -> 0x3b512c -> 0x3b5194 preloads
     * Wave 1 monster archives (with sQuest == 0) BEFORE uQuest::reset (0x39f2b0) runs. Stale roots
     * are lazily pruned against loader->mActive[] in em_arc_prune_stale_roots() below. */
}

static void em_arc_prune_stale_roots(const uint16_t *live_k48, uint32_t live_n) {
    for (int i = 0; i < 16; i++) {
        EmArcRootEntry *re = &g_em_arc_roots[i];
        if (!re->active && re->root_id == 0u) continue;
        bool alive = false;
        for (uint32_t k = 0; k < live_n; k++) {
            if (live_k48[k] == re->root_id) { alive = true; break; }
            for (uint8_t s = 0; s < re->sidecar_cnt; s++) {
                if (live_k48[k] == re->sidecars[s]) { alive = true; break; }
            }
            if (alive) break;
        }
        if (!alive) memset(re, 0, sizeof(*re));
    }
}

static EmArcRootEntry *em_arc_find_root(uint16_t root_id, bool create) {
    if (!root_id) return NULL;
    int free_slot = -1;
    for (int i = 0; i < 16; i++) {
        if (g_em_arc_roots[i].root_id == root_id) return &g_em_arc_roots[i];
        if (free_slot < 0 && !g_em_arc_roots[i].active && g_em_arc_roots[i].root_id == 0u)
            free_slot = i;
    }
    if (!create) return NULL;
    if (free_slot < 0) {
        for (int i = 0; i < 16; i++) {
            if (!g_em_arc_roots[i].active) { free_slot = i; break; }
        }
    }
    if (free_slot < 0) free_slot = 0;
    memset(&g_em_arc_roots[free_slot], 0, sizeof(EmArcRootEntry));
    g_em_arc_roots[free_slot].root_id = root_id;
    return &g_em_arc_roots[free_slot];
}

static void em_arc_add_sidecar(EmArcRootEntry *re, uint16_t child_id) {
    if (!re || !child_id || child_id == re->root_id) return;
    for (uint8_t i = 0; i < re->sidecar_cnt; i++)
        if (re->sidecars[i] == child_id) return;
    if (re->sidecar_cnt < 16u)
        re->sidecars[re->sidecar_cnt++] = child_id;
}

static bool em_arc_needed_by_active_root(uint16_t target_id) {
    if (!target_id) return false;
    for (int i = 0; i < 16; i++) {
        const EmArcRootEntry *re = &g_em_arc_roots[i];
        if (!re->active) continue;
        if (re->root_id == target_id) return true;
        for (uint8_t j = 0; j < re->sidecar_cnt; j++)
            if (re->sidecars[j] == target_id) return true;
    }
    return false;
}

static void record_standin_pair(uint16_t orig_id, uint16_t actual_id) {
    if (!orig_id || !actual_id || orig_id == actual_id) return;
    for (uint32_t i = 0; i < g_standin_map_cnt; i++) {
        if (g_standin_map[i].orig_id == orig_id) {
            g_standin_map[i].actual_id = actual_id;
            return;
        }
    }
    if (g_standin_map_cnt < 16u) {
        g_standin_map[g_standin_map_cnt++] = (StandinPair){ orig_id, actual_id };
    }
}

static uint32_t standin_swap_002(uint32_t id) {
    uint32_t qid = core_quest_id();
    uint16_t lo = (uint16_t)(id & 0xFFFFu);
    for (uint32_t m = 0; m < MG006_MONSTER_COUNT; m++) {
        if (!k_monsters[m].standin_id) continue;
        if (lo == k_monsters[m].standin_id &&
            (k_monsters[m].quests[0] == qid || (k_monsters[m].quests[1] && k_monsters[m].quests[1] == qid)))
            return k_monsters[m].em_id;
    }
    return id;
}

static uint16_t lookup_standin_actual(uint16_t orig_id) {
    for (uint32_t i = 0; i < g_standin_map_cnt; i++) {
        if (g_standin_map[i].orig_id == orig_id)
            return g_standin_map[i].actual_id;
    }
    return (uint16_t)(standin_swap_002(orig_id) & 0xFFFFu);
}

static void hook_em_create(Cpu *c) {
    mhgu002_extend_reg_tables_once();
    uint16_t orig_id = (uint16_t)(c->r[0] & 0xFFFFu);
    uint32_t sw = standin_swap_002(c->r[0]);
    if ((uint16_t)(sw & 0xFFFFu) != orig_id)
        record_standin_pair(orig_id, (uint16_t)(sw & 0xFFFFu));
    c->r[0] = sw;
    int idx = find_hook_idx(0x4ebccu);
    core_call_prev(c, 0x4ebccu, idx >= 0 ? g_hooks[idx].prev : 0u);
}

static void hook_quest_prep(Cpu *c) {
    mhgu002_extend_reg_tables_once();
    uint32_t s_enemy = c->r[0];
    uint16_t orig_id = (uint16_t)(c->r[1] & 0xFFFFu);
    uint16_t before_ids[6] = {0};
    if (s_enemy >= 0x10000u) {
        for (uint32_t k = 0; k < 6u; k++) {
            if (g_rd8(s_enemy + 0x2551u + 8u * k) != 0u)
                before_ids[k] = g_rd16(s_enemy + 0x2552u + 8u * k);
        }
    }
    uint32_t sw = standin_swap_002(c->r[1]);
    if ((uint16_t)(sw & 0xFFFFu) != orig_id)
        record_standin_pair(orig_id, (uint16_t)(sw & 0xFFFFu));
    c->r[1] = sw;
    int idx = find_hook_idx(0x68a70u);
    core_call_prev(c, 0x68a70u, idx >= 0 ? g_hooks[idx].prev : 0u);
    /* Observe any peer stand-in swap (e.g. 001's 0x0025->0x0225 / 0x0020->0x0220) written into sEnemy's 6-slot table! */
    if (s_enemy >= 0x10000u) {
        for (uint32_t k = 0; k < 6u; k++) {
            if (g_rd8(s_enemy + 0x2551u + 8u * k) != 0u) {
                uint16_t now_id = g_rd16(s_enemy + 0x2552u + 8u * k);
                if (now_id != before_ids[k] && now_id != orig_id)
                    record_standin_pair(orig_id, now_id);
            }
        }
    }
}

static void hook_quest_release(Cpu *c) {
    uint32_t s_enemy = c->r[0];
    uint16_t orig_id = (uint16_t)(c->r[1] & 0xFFFFu);
    int idx = find_hook_idx(0x68c40u);
    uint32_t prev = idx >= 0 ? g_hooks[idx].prev : 0u;
    core_call_prev(c, 0x68c40u, prev);
    uint16_t mapped = lookup_standin_actual(orig_id);
    if (mapped != orig_id) {
        c->r[0] = s_enemy;
        c->r[1] = mapped;
        core_call_prev(c, 0x68c40u, prev);
    }
}

static void release_k48_all_slots(Cpu *c, uint32_t loader, uint16_t target_id, uint32_t prev_rel, uint32_t prev_is_loaded) {
    if (!target_id || loader < 0x10000u) return;
    for (uint32_t tries = 0; tries < 8u; tries++) {
        if (tries > 0u) {
            c->r[0] = loader; c->r[1] = 0x30u; c->r[2] = target_id; c->r[3] = 0u;
            core_call_prev(c, 0x152fccu, prev_is_loaded);
            if (c->r[0] == 0u) break;
        }
        c->r[0] = loader;
        c->r[1] = target_id;
        core_call_prev(c, 0x153370u, prev_rel);
        c->r[0] = loader; c->r[1] = 0x30u; c->r[2] = target_id; c->r[3] = 0u;
        core_call_prev(c, 0x152fccu, prev_is_loaded);
        if (c->r[0] == 0u) break;

        /* Fallback if a peer mod registered (0x30, target_id, 0) with ent->owner != loader:
         * 0x152ef8 skips owner-mismatched slots while 0x152fcc ignores owner, so release via 0x152f6c. */
        uint32_t cnt = g_rd32(loader + 0x40u), arr = g_rd32(loader + 0x4cu);
        if (arr >= 0x10000u && cnt <= 512u) {
            for (uint32_t i = 0; i < cnt; i++) {
                uint32_t ent = g_rd32(arr + 4u * i);
                if (ent >= 0x10000u) {
                    uint32_t res = g_rd32(ent + 4u);
                    uint32_t own = g_rd32(ent + 0x14u);
                    if (res != 0u && own != 0u && own != loader &&
                        g_rd32(ent + 8u) == 0x30u && g_rd32(ent + 0xcu) == target_id && g_rd32(ent + 0x10u) == 0u) {
                        core_guest_call(c, MAIN + 0x152f6cu, loader, res, own, 0u);
                        break;
                    }
                }
            }
        }
    }
}

static void hook_em_arc_request(Cpu *c) {
    mhgu002_extend_reg_tables_once();
    uint32_t loader = c->r[0];
    uint16_t orig_id = (uint16_t)(c->r[1] & 0xFFFFu);
    bool is_outer = (g_em_arc_req_depth == 0u);
    uint16_t before_k48[64];
    uint32_t before_n = 0;
    if (is_outer && loader >= 0x10000u) {
        uint32_t cnt = g_rd32(loader + 0x40u), arr = g_rd32(loader + 0x4cu);
        if (arr >= 0x10000u && cnt <= 512u) {
            for (uint32_t i = 0; i < cnt && before_n < 64u; i++) {
                uint32_t ent = g_rd32(arr + 4u * i);
                if (ent >= 0x10000u && g_rd32(ent + 4u) != 0u && g_rd32(ent + 8u) == 0x30u)
                    before_k48[before_n++] = (uint16_t)g_rd32(ent + 0xcu);
            }
        }
        em_arc_prune_stale_roots(before_k48, before_n);
    }
    uint32_t sw = standin_swap_002(c->r[1]);
    uint16_t sw_id = (uint16_t)(sw & 0xFFFFu);
    if (sw_id != orig_id)
        record_standin_pair(orig_id, sw_id);
    c->r[1] = sw;
    g_em_arc_req_depth++;
    int idx = find_hook_idx(0x15334cu);
    core_call_prev(c, 0x15334cu, idx >= 0 ? g_hooks[idx].prev : 0u);
    g_em_arc_req_depth--;

    if (is_outer) {
        EmArcRootEntry *re = em_arc_find_root(orig_id, true);
        if (re) {
            re->active = 1u;
            if (sw_id != orig_id) em_arc_add_sidecar(re, sw_id);
            if (loader >= 0x10000u) {
                uint32_t cnt = g_rd32(loader + 0x40u), arr = g_rd32(loader + 0x4cu);
                if (arr >= 0x10000u && cnt <= 512u) {
                    for (uint32_t i = 0; i < cnt; i++) {
                        uint32_t ent = g_rd32(arr + 4u * i);
                        if (ent >= 0x10000u && g_rd32(ent + 4u) != 0u && g_rd32(ent + 8u) == 0x30u) {
                            uint16_t id = (uint16_t)g_rd32(ent + 0xcu);
                            if (id == orig_id) continue;
                            bool existed = false;
                            for (uint32_t j = 0; j < before_n; j++)
                                if (before_k48[j] == id) { existed = true; break; }
                            if (!existed) em_arc_add_sidecar(re, id);
                        }
                    }
                }
            }
        }
    }
}

static void hook_em_arc_release(Cpu *c) {
    uint32_t loader = c->r[0];
    uint16_t orig_id = (uint16_t)(c->r[1] & 0xFFFFu);
    int idx_rel = find_hook_idx(0x153370u);
    int idx_ld  = find_hook_idx(0x152fccu);
    uint32_t prev_rel = idx_rel >= 0 ? g_hooks[idx_rel].prev : 0u;
    uint32_t prev_ld  = idx_ld  >= 0 ? g_hooks[idx_ld].prev  : 0u;

    EmArcRootEntry *re = em_arc_find_root(orig_id, false);
    if (re) re->active = 0u;

    /* Always drain ALL active (0x30, orig_id) slots so 0x3a4a64 (`0x152fcc(orig_id)`) immediately sees 0 */
    release_k48_all_slots(c, loader, orig_id, prev_rel, prev_ld);

    uint16_t mapped = lookup_standin_actual(orig_id);
    if (mapped != orig_id && !em_arc_needed_by_active_root(mapped))
        release_k48_all_slots(c, loader, mapped, prev_rel, prev_ld);

    if (re) {
        uint8_t n = re->sidecar_cnt;
        uint16_t sc[16];
        memcpy(sc, re->sidecars, n * sizeof(uint16_t));
        re->sidecar_cnt = 0u;
        re->root_id = 0u;
        for (uint8_t i = 0; i < n; i++) {
            if (!em_arc_needed_by_active_root(sc[i]))
                release_k48_all_slots(c, loader, sc[i], prev_rel, prev_ld);
        }
    }
}

static void hook_arc_is_loaded(Cpu *c) {
    uint32_t loader = c->r[0], kind = c->r[1], id = c->r[2], sub = c->r[3];
    int idx = find_hook_idx(0x152fccu);
    uint32_t prev = idx >= 0 ? g_hooks[idx].prev : 0u;
    core_call_prev(c, 0x152fccu, prev);
    if (kind == 0x30u && c->r[0] == 0u) {
        uint16_t orig_id = (uint16_t)(id & 0xFFFFu);
        uint16_t sw002 = (uint16_t)(standin_swap_002(orig_id) & 0xFFFFu);
        if (sw002 != orig_id) {
            c->r[0] = loader;
            c->r[1] = kind;
            c->r[2] = sw002;
            c->r[3] = sub;
            core_call_prev(c, 0x152fccu, prev);
        }
    }
}

static uint32_t resolve_cro_em_id(Cpu *c, uint32_t raw_id, bool *out_no_cro) {
    mhgu002_extend_reg_tables_once();
    if (raw_id == 0x1063u) {
        *out_no_cro = false;
        return raw_id;
    }
    uint32_t id = lookup_standin_actual((uint16_t)(raw_id & 0xFFFFu));
    uint32_t row = core_guest_call(c, MAIN + 0x50b64u, id, 0u, 0u, 0u);
    *out_no_cro = (row >= 255u);
    return id;
}

static void hook_cro_name(Cpu *c) {
    bool no_cro = false;
    uint32_t id = resolve_cro_em_id(c, c->r[0], &no_cro);
    if (no_cro) {
        c->r[0] = g_empty_str_va;
        return;
    }
    c->r[0] = id;
    int idx = find_hook_idx(0x4ed10u);
    core_call_prev(c, 0x4ed10u, idx >= 0 ? g_hooks[idx].prev : 0u);
    if (c->r[0] < 0x10000u)
        c->r[0] = g_empty_str_va;
}

static void hook_cro_is_loaded(Cpu *c) {
    bool no_cro = false;
    uint32_t id = resolve_cro_em_id(c, c->r[0], &no_cro);
    if (no_cro) {
        c->r[0] = 0u;
        return;
    }
    c->r[0] = id;
    int idx = find_hook_idx(0x4ed48u);
    core_call_prev(c, 0x4ed48u, idx >= 0 ? g_hooks[idx].prev : 0u);
}

static void hook_cro_load(Cpu *c) {
    bool no_cro = false;
    uint32_t id = resolve_cro_em_id(c, c->r[0], &no_cro);
    if (no_cro) {
        c->r[0] = 1u;
        return;
    }
    c->r[0] = id;
    int idx = find_hook_idx(0x4ed9cu);
    core_call_prev(c, 0x4ed9cu, idx >= 0 ? g_hooks[idx].prev : 0u);
}

static void hook_cro_unload(Cpu *c) {
    bool no_cro = false;
    uint32_t id = resolve_cro_em_id(c, c->r[0], &no_cro);
    if (no_cro) {
        c->r[0] = 1u;
        return;
    }
    c->r[0] = id;
    int idx = find_hook_idx(0x4edecu);
    core_call_prev(c, 0x4edecu, idx >= 0 ? g_hooks[idx].prev : 0u);
}

static void hook_rank_points(Cpu *c) {
    mhgu002_extend_reg_tables_once();
    uint32_t row = c->r[1];
    for (uint32_t m = 0; m < MG006_MONSTER_COUNT; m++) {
        if (row == k_monsters[m].reg_idx) {
            row = k_monsters[m].donor_idx;
            c->r[1] = row;
            break;
        }
    }
    /* Guard 0x264250 (`ldrh r0, [r0, #4]`) against NULL return from 0x2552fc when row >= table count */
    if (c->r[0] >= 0x10000u) {
        uint32_t res = g_rd32(c->r[0] + 0x2b34u);
        if (res >= 0x10000u && row >= g_rd32(res + 0x64u)) {
            c->r[0] = 0u;
            return;
        }
    }
    int idx = find_hook_idx(0x264240u);
    core_call_prev(c, 0x264240u, idx >= 0 ? g_hooks[idx].prev : 0u);
}

static void hook_quest_reset(Cpu *c) {
    reset_standin_map();
    for (uint32_t m = 0; m < 8u; m++)
        g_wr8(MG006_HELPER_HDR_VA + MG006_HDR_HUNTED_002 + m, 0u);
    int idx = find_hook_idx(0x39f2b0u);
    core_call_prev(c, 0x39f2b0u, idx >= 0 ? g_hooks[idx].prev : 0u);
}

static void hook_em_completed(Cpu *c) {
    uint32_t id = standin_swap_002(c->r[1] & 0xFFFFu);
    for (uint32_t m = 0; m < MG006_MONSTER_COUNT; m++) {
        if (id == k_monsters[m].em_id) {
            c->r[0] = g_rd8(MG006_HELPER_HDR_VA + MG006_HDR_HUNTED_002 + m) ? 1u : 0u;
            return;
        }
    }
    int idx = find_hook_idx(0x3a3930u);
    core_call_prev(c, 0x3a3930u, idx >= 0 ? g_hooks[idx].prev : 0u);
}

static void hook_em_record(Cpu *c) {
    mhgu002_extend_reg_tables_once();
    uint32_t reg_idx = c->r[1];
    for (uint32_t m = 0; m < MG006_MONSTER_COUNT; m++) {
        if (reg_idx == k_monsters[m].reg_idx) {
            c->r[1] = k_monsters[m].donor_idx;
            break;
        }
    }
    int idx = find_hook_idx(0x69c258u);
    core_call_prev(c, 0x69c258u, idx >= 0 ? g_hooks[idx].prev : 0u);
}

static void hook_name_index(Cpu *c) {
    uint32_t id = c->r[1] & 0xFFFFu;
    uint32_t qid = core_quest_id();
    if (id == 58u) {
        if (qid == 11586u) { c->r[0] = 283u; return; }
        if (qid == 11583u) { c->r[0] = 284u; return; }
    } else if (id == 13u && qid == 11584u) {
        c->r[0] = 285u; return;
    } else if (id == 72u && qid == 11585u) {
        c->r[0] = 286u; return;
    }
    uint32_t sw = standin_swap_002(id);
    for (uint32_t m = 0; m < MG006_MONSTER_COUNT; m++) {
        if (sw == k_monsters[m].em_id) { c->r[0] = k_monsters[m].name_idx; return; }
    }
    int idx = find_hook_idx(0x55bda4u);
    core_call_prev(c, 0x55bda4u, idx >= 0 ? g_hooks[idx].prev : 0u);
}

static void hook_file_id(Cpu *c) {
    mhgu002_extend_reg_tables_once();
    uint32_t fid = c->r[1];
    for (uint32_t m = 0; m < MG006_MONSTER_COUNT; m++) {
        const uint8_t *sf = g_bins[m].sec_file;
        if (!sf || g_bins[m].sec_file_sz < 212u) continue;
        uint32_t first = rd_u32(sf, 0), cnt = rd_u32(sf, 4);
        if (fid >= first && fid < first + cnt) {
            uint32_t k = fid - first;
            uint32_t hash = rd_u32(sf, 212u + 8u * k);
            uint32_t type = rd_u32(sf, 212u + 8u * k + 4u);
            uint32_t mgr = g_rd32(MAIN + 0x2126a64u);
            if (mgr) {
                uint32_t find_fn = g_rd32(g_rd32(mgr) + 0x38u);
                uint32_t res = core_guest_call(c, find_fn, mgr, find_fn, hash, type);
                if (res) { c->r[0] = res; return; }
            }
        }
    }
    int idx = find_hook_idx(0x152960u);
    core_call_prev(c, 0x152960u, idx >= 0 ? g_hooks[idx].prev : 0u);
    /* Fallback rescue from sPlayerResourceMgr's active rArchive->mChildren[] (with native 0x887648 addRef)
     * in case third-party mods ever saturate sResource's 15,360-slot hash table for a retail fid. */
    if (c->r[0] == 0u && fid >= 1u && fid <= 0x106cfu) {
        uint32_t want_hash = g_rd32(MAIN + 0x15a0ce0u + 8u * fid);
        uint32_t want_dti  = g_rd32(MAIN + 0x15a0ce4u + 8u * fid);
        uint32_t res_mgr   = g_rd32(MAIN + 0x18571e8u);
        if (want_hash && want_dti && res_mgr >= 0x1000u) {
            uint32_t slot_cnt = g_rd32(res_mgr + 0x40u);
            uint32_t slot_arr = g_rd32(res_mgr + 0x4cu);
            if (slot_arr >= 0x1000u && slot_cnt <= 512u) {
                for (uint32_t i = 0; i < slot_cnt; i++) {
                    uint32_t ent = g_rd32(slot_arr + 4u * i);
                    uint32_t arc = (ent >= 0x1000u) ? g_rd32(ent + 4u) : 0u;
                    if (arc < 0x1000u || (g_rd8(arc + 0x50u) & 0x51u) != 1u) continue;
                    uint32_t children  = g_rd32(arc + 0x64u);
                    uint32_t child_cnt = g_rd32(arc + 0x68u);
                    if (children < 0x1000u || child_cnt == 0u || child_cnt > 16384u) continue;
                    for (uint32_t j = 0; j < child_cnt; j++) {
                        uint32_t ch = g_rd32(children + 4u * j);
                        if (ch < 0x1000u) continue;
                        if (g_rd32(ch + 0x58u) == want_hash &&
                            g_rd32(ch + 0x5cu) == want_dti &&
                            (g_rd8(ch + 0x50u) & 0x50u) == 0u) {
                            core_guest_call(c, MAIN + 0x887648u, ch, 0u, 0u, 0u);
                            c->r[0] = ch;
                            return;
                        }
                    }
                }
            }
        }
    }
}

static void hook_stage_path(Cpu *c) {
    /* Monster kind==48 ARC remapping + Shen m61d / Yama m90d stage routing */
    uint32_t kind = c->r[2];
    uint32_t qid = core_quest_id();
    if (kind == 48u) {
        if (c->r[3] == 0x1011u && qid == 11581u) c->r[3] = 0x1111u;
        else if (c->r[3] == 0x022eu && qid == 11503u) c->r[3] = 0x0e2eu;
        else if (c->r[3] == 58u && qid == 11586u) c->r[3] = 0x043au;
        else if (c->r[3] == 58u && qid == 11583u) c->r[3] = 0x053au;
        else if (c->r[3] == 13u && qid == 11584u) c->r[3] = 0x050du;
        else if (c->r[3] == 72u && qid == 11585u) c->r[3] = 0x0248u;
    } else if (kind >= 49u && kind <= 58u && c->r[3] == 1u) {
        if (qid == 11580u) c->r[3] = 61u;      /* m61d Fortress */
        else if (qid == 11581u) c->r[3] = 90u; /* m90d Tower */
    }
    int idx = find_hook_idx(0x15339cu);
    core_call_prev(c, 0x15339cu, idx >= 0 ? g_hooks[idx].prev : 0u);
}

/* ---- 10. Own 002 Icon Atlas (mhgu_002/micon_sd.tex & micon_hd.tex, cells 232..238) ---- */
#define OUR_TEX_ID_002 0x4D490000u
static uint32_t g_micon_tex[2];
static uint32_t g_micon_pva[2];
static uint8_t  g_micon_logged[2];
static uint8_t  g_micon_null_logged[2];
static uint32_t g_icon_pool_va;
static uint32_t g_icon_pool_n;
static struct { uint32_t spr, tab, id0, id1; } g_icon_own[32];
static uint32_t g_icon_own_next;

static uint32_t get_002_atlas(Cpu *c, uint32_t ref_tex_va) {
    uint32_t w = g_rd32(ref_tex_va + 0xdcu), h = g_rd32(ref_tex_va + 0xe0u);
    int k = (w == 512u && h == 512u) ? 0 : ((w == 1024u && h == 1024u) ? 1 : -1);
    if (k < 0) return 0;
    if (!g_micon_tex[k]) {
        uint32_t mgr = g_rd32(MAIN + 0x2126a64u);
        if (mgr) {
            const char *p = (k == 0) ? "mhgu_002\\micon_sd" : "mhgu_002\\micon_hd";
            if (!g_micon_pva[k]) {
                uint32_t pva = arena_alloc((uint32_t)strlen(p) + 1u, 4u);
                if (pva) {
                    memcpy(g_ptr(pva), p, strlen(p) + 1u);
                    g_micon_pva[k] = pva;
                }
            }
            if (g_micon_pva[k]) {
                uint32_t get_fn = g_rd32(g_rd32(mgr) + 0x30u);
                uint32_t loaded = core_guest_call(c, get_fn, mgr, MAIN + 0x21255d0u, g_micon_pva[k], 1u);
                if (loaded) {
                    g_micon_tex[k] = loaded;
                    if (!g_micon_logged[k] && g_rt.log) {
                        g_micon_logged[k] = 1;
                        g_rt.log("[MHGU002Core] icon atlas %s -> %08x (w=%u h=%u gpu=%08x)\n",
                                 p, loaded, g_rd32(loaded + 0xdcu), g_rd32(loaded + 0xe0u), g_rd32(loaded + 0xd0u));
                    }
                } else if (g_micon_null_logged[k] < 3u && g_rt.log) {
                    g_micon_null_logged[k]++;
                    g_rt.log("[MHGU002Core] icon atlas %s returned NULL (attempt %u; will retry)\n",
                             p, (unsigned)g_micon_null_logged[k]);
                }
            }
        }
    }
    uint32_t t = g_micon_tex[k];
    return (t && g_rd32(t + 0xdcu) == w && g_rd32(t + 0xe0u) == h && g_rd32(t + 0xd0u)) ? t : 0u;
}

static uint32_t icon_entry_copy(uint32_t orig_e, uint32_t tex_va) {
    if (!g_icon_pool_va) g_icon_pool_va = arena_alloc(16u * 64u, 8u);
    if (!g_icon_pool_va) return 0xFFFFFFFFu;
    for (uint32_t k = 0; k < g_icon_pool_n; k++) {
        uint32_t e = g_icon_pool_va + 64u * k;
        if (memcmp(g_ptr(e + 4u), g_ptr(orig_e + 4u), 12) == 0 && g_rd32(e + 0x28u) == tex_va)
            return k;
    }
    if (g_icon_pool_n >= 16u) return 0xFFFFFFFFu;
    uint32_t k = g_icon_pool_n++;
    uint32_t dst = g_icon_pool_va + 64u * k;
    memcpy(g_ptr(dst), g_ptr(orig_e), 64u);
    g_wr32(dst + 0x28u, tex_va);
    return k;
}

static uint32_t icon_get_sprite(uint32_t ui, uint32_t obj, uint32_t kind) {
    uint32_t gui = g_rd32(ui + 0x24u);
    if (!gui) return 0;
    uint32_t n = g_rd32(gui + 0x298u);
    uint32_t list = (obj < n) ? g_rd32(gui + 0xf8u) : g_rd32(gui + 0x294u);
    if (obj >= n) obj -= n;
    if (!list) return 0;
    uint32_t item = g_rd32(list + 4u * obj);
    uint32_t kinds = item ? g_rd32(item + 0xd8u) : 0u;
    return kinds ? g_rd32(kinds + 4u * kind) : 0u;
}

static void hook_icon_set(Cpu *c) {
    uint32_t i = c->r[3];
    uint32_t spr = icon_get_sprite(c->r[0], c->r[1], c->r[2]);
    if ((i >= 225u && i <= 238u) || i == 244u) {
        uint32_t ids_va = g_rd32(c->r[13]); /* 5th argument at [sp] at 0x56ef50 entry */
        uint32_t tab = spr ? g_rd32(spr + 0x78u) : 0u;
        uint32_t id0 = ids_va ? g_rd32(ids_va) : 0u, id1 = ids_va ? g_rd32(ids_va + 4u) : 0u;
        uint32_t e = (tab && id1) ? core_guest_call(c, MAIN + 0xb80fd0u, tab, id1, 0, 0) : 0u;
        uint32_t ref = e ? g_rd32(e + 0x28u) : 0u;
        uint32_t tex = ref ? get_002_atlas(c, ref) : 0u;
        uint32_t slot = tex ? icon_entry_copy(e, tex) : 0xFFFFFFFFu;
        if (slot < 16u) {
            g_wr32(spr + 0x100u, OUR_TEX_ID_002 | slot);
            g_wr32(spr + 0x104u, g_icon_pool_va + 64u * slot);
            int o = -1;
            for (int k = 0; k < 32; k++) if (g_icon_own[k].spr == spr) { o = k; break; }
            if (o < 0) o = (int)(g_icon_own_next++ & 31u);
            g_icon_own[o].spr = spr; g_icon_own[o].tab = tab;
            g_icon_own[o].id0 = id0; g_icon_own[o].id1 = id1;
            /* Shift r3 by +98: 001's 0x56ef58 sees >=245 and ignores it, while GU 0x560918 computes (i+98)%98 == i%98! */
            c->r[3] = i + 98u;
        }
    } else if (spr && i < 196u) {
        for (int k = 0; k < 32; k++) if (g_icon_own[k].spr == spr) g_icon_own[k].spr = 0;
    }
    int idx = find_hook_idx(0x56ef50u);
    core_call_prev(c, 0x56ef50u, idx >= 0 ? g_hooks[idx].prev : 0u);
}

static void hook_tex_entry(Cpu *c) {
    uint32_t id = c->r[1];
    if ((id & ~0xFFu) == OUR_TEX_ID_002 && (id & 0xFFu) < g_icon_pool_n) {
        c->r[0] = g_icon_pool_va + 64u * (id & 0xFFu);
        return;
    }
    int idx = find_hook_idx(0xb80fd0u);
    core_call_prev(c, 0xb80fd0u, idx >= 0 ? g_hooks[idx].prev : 0u);
}

static void hook_tex_bind(Cpu *c) {
    uint32_t spr = c->r[0], id = c->r[1];
    if (spr) {
        uint32_t cur = g_rd32(spr + 0x100u);
        if ((cur & ~0xFFu) == OUR_TEX_ID_002 && (id & ~0xFFu) != OUR_TEX_ID_002) {
            uint32_t tab = g_rd32(spr + 0x78u);
            for (int k = 0; k < 32; k++) {
                if (g_icon_own[k].spr == spr && g_icon_own[k].tab == tab &&
                    (id == g_icon_own[k].id0 || id == g_icon_own[k].id1))
                    return; /* Keep our 002 atlas against .gui micon rebind! */
            }
        }
    }
    int idx = find_hook_idx(0xa4faf0u);
    core_call_prev(c, 0xa4faf0u, idx >= 0 ? g_hooks[idx].prev : 0u);
}

static void hook_board_icon(Cpu *c) {
    uint32_t b = c->r[1];
    if ((b >= 229u && b <= 242u) || b == 248u) {
        c->r[0] = (b - 200u) + 196u + 1u; /* 229..235 & 248 -> 8 Elder Dragons; 236..242 -> 7 monsters */
        return;
    }
    int idx = find_hook_idx(0x3a3178u);
    core_call_prev(c, 0x3a3178u, idx >= 0 ? g_hooks[idx].prev : 0u);
}

/* In-memory rQuestData::load (0x39b658) hook: restore custom quest-board icons for the 8 Elder Dragons
 * (Fatalis/Crimson/White/Alatreon + DE Gogmazios/G-Crimson/Dalamadur/Shah) across vq.arc, gq.arc, gq2.arc,
 * and individual q*.arc with ZERO RomFS overlap against 001 or vanilla! Only rewrites '?' (42 or 200) so
 * Dire Miralis 11584 (241) and all other custom quest icons stay 100% untouched. */
/* Normalize custom multi-wave quests authored with style < 3 (Hunt/Slay/Capture) instead of style == 5 (Marathon):
 * In retail GU, every quest with a non-zero wave schedule (`sched = [e+0xb8] in 1..8`) has `style = [e+0x0c] == 5`.
 * Custom quests such as 11619/11620 set `sched = 5` ([2,1,1,1,0]) with a 3rd boss in Wave 1+ while leaving `style = 0`;
 * GU's 0x3ac0e8 then tags boss[2..4] as `flag = 4` (optional intruder) instead of `flag = 2` (sequential wave),
 * shutting down the wave scheduler into state 7 after Wave 0 despawns so Wave 1 never spawns. */
static void normalize_multiwave_quest_style(uint32_t e) {
    static const uint32_t k_boss_offs[5] = { 0x64u, 0x72u, 0x80u, 0x8eu, 0x9cu };
    static const uint8_t  k_wave0_cnt[9] = { 1u, 1u, 1u, 1u, 1u, 2u, 2u, 2u, 2u };
    if (e < 0x10000u) return;
    uint8_t style = g_rd8(e + 0x0cu);
    if (style >= 3u) return;
    uint8_t sched = g_rd8(e + 0xb8u);
    if (sched >= 1u && sched <= 8u) {
        uint8_t w0 = k_wave0_cnt[sched];
        for (uint32_t s = w0; s < 5u; s++) {
            if (g_rd16(e + k_boss_offs[s]) != 0u && g_rd8(e + k_boss_offs[s] + 4u) != 0u) {
                g_wr8(e + 0x0cu, 5u);
                return;
            }
        }
        return;
    }
    if (sched == 0u) {
        uint16_t b0 = g_rd16(e + k_boss_offs[0]);
        uint16_t b1 = g_rd16(e + k_boss_offs[1]);
        uint8_t  o1_type = g_rd8(e + 0x1bu);
        uint16_t o1_tgt  = g_rd16(e + 0x1cu);
        uint8_t  o2_type = g_rd8(e + 0x20u);
        uint16_t o2_tgt  = g_rd16(e + 0x22u);
        for (uint32_t s = 2u; s < 5u; s++) {
            uint16_t em = g_rd16(e + k_boss_offs[s]);
            uint8_t  cn = g_rd8(e + k_boss_offs[s] + 4u);
            if (em == 0u || cn == 0u) continue;
            if (o1_type == 3u ||
                (em != b0 && em != b1 &&
                 ((o1_type == 1u && o1_tgt == em) || (o2_type == 1u && o2_tgt == em)))) {
                g_wr8(e + 0x0cu, 5u);
                return;
            }
        }
    }
}

static void hook_quest_setup(Cpu *c) {
    uint32_t sq = c->r[0];
    if (sq >= 0x10000u) {
        uint32_t qd = g_rd32(sq + 0xa4u);
        if (qd >= 0x10000u)
            normalize_multiwave_quest_style(qd);
    }
    int idx = find_hook_idx(0x3abc00u);
    core_call_prev(c, 0x3abc00u, idx >= 0 ? g_hooks[idx].prev : 0u);
}

static void hook_quest_data_load(Cpu *c) {
    int idx = find_hook_idx(0x39b658u);
    uint32_t res = c->r[0];
    core_call_prev(c, 0x39b658u, idx >= 0 ? g_hooks[idx].prev : 0u);
    if (c->r[0] != 1u || res < 0x10000u) return;

    uint32_t cnt = g_rd32(res + 0x64u);
    uint32_t arr = g_rd32(res + 0x6cu);
    if (!cnt || cnt > 4096u || arr < 0x10000u) return;

    static const uint32_t k_boss_offs[5] = { 0x64u, 0x72u, 0x80u, 0x8eu, 0x9cu };
    for (uint32_t i = 0; i < cnt; i++) {
        uint32_t e = arr + 0x110u * i;
        normalize_multiwave_quest_style(e);
        uint32_t qid = g_rd32(e + 0x08u);
        uint8_t ic0 = g_rd8(e + 0xe0u);
        uint8_t de_ic = 0u;
        if (qid == 11491u || qid == 11492u) de_ic = 233u;                                  /* Gogmazios -> cell 229 */
        else if (qid == 11497u || qid == 11498u || qid == 11499u) de_ic = 234u;            /* G-Crimson -> cell 230 */
        else if (qid == 10790u || qid == 10791u || qid == 10792u || qid == 11494u) de_ic = 235u; /* Dalamadur -> cell 231 */
        else if (qid == 11495u || qid == 11496u) de_ic = 248u;                             /* Shah Dala -> cell 244 */

        if (de_ic) {
            if (ic0 == 42u || ic0 == 200u) g_wr8(e + 0xe0u, de_ic);
            continue;
        }
        for (uint32_t s = 0; s < 5u; s++) {
            uint8_t cur = g_rd8(e + 0xe0u + s);
            if (cur != 42u && cur != 200u) continue;
            uint16_t em = g_rd16(e + k_boss_offs[s]);
            if (em == 0x000du) g_wr8(e + 0xe0u + s, 229u);                         /* Fatalis -> cell 225 */
            else if (em == 0x010du && cur == 200u) g_wr8(e + 0xe0u + s, 234u);     /* G-Crimson -> cell 230 */
            else if (em == 0x010du && cur == 42u)  g_wr8(e + 0xe0u + s, 230u);     /* Crimson -> cell 226 */
            else if (em == 0x020du) g_wr8(e + 0xe0u + s, 231u);                    /* White Fatalis -> cell 227 */
            else if (em == 0x0032u) g_wr8(e + 0xe0u + s, 232u);                    /* Alatreon -> cell 228 */
        }
    }
}

/* ---- 11. Own 002 BGM STQR (mhgu_002/bgm_002.stqr for 0x9e3..0x9e9 + Shen/Yama/Abyssal) ---- */
static uint32_t g_bgm002_stqr;
static bool     g_bgm002_tried;

static uint32_t load_bgm_002_stqr(Cpu *c) {
    if (!g_bgm002_tried) {
        g_bgm002_tried = true;
        uint32_t mgr = g_rd32(MAIN + 0x2126a64u);
        if (mgr) {
            const char *p = "mhgu_002\\bgm_002";
            uint32_t pva = arena_alloc((uint32_t)strlen(p) + 1u, 4u);
            if (pva) {
                memcpy(g_ptr(pva), p, strlen(p) + 1u);
                uint32_t get_fn = g_rd32(g_rd32(mgr) + 0x30u);
                g_bgm002_stqr = core_guest_call(c, get_fn, mgr, MAIN + 0x2125d40u, pva, 1u);
            }
        }
    }
    return g_bgm002_stqr;
}

static uint32_t find_stqr_by_hash(Cpu *c, uint32_t hash) {
    uint32_t mgr = g_rd32(MAIN + 0x2126a64u);
    if (!mgr) return 0;
    uint32_t find_fn = g_rd32(g_rd32(mgr) + 0x38u);
    return core_guest_call(c, find_fn, mgr, find_fn, hash, 0x167dbbffu);
}

static uint32_t find_shen_stqr(Cpu *c) {
    uint32_t stqr = find_stqr_by_hash(c, 0x241f52feu);
    if (!stqr) stqr = core_guest_call(c, MAIN + 0x152960u, 0, 0x19025u, 0, 0);
    return stqr;
}

static void hook_bgm_stqr(Cpu *c) {
    uint32_t seq = c->r[1];
    uint32_t stqr = 0;
    if (seq >= 0x9e3u && seq <= 0x9e9u) stqr = load_bgm_002_stqr(c);
    else if (seq >= 0x9f0u && seq <= 0x9f2u) stqr = find_shen_stqr(c);
    else if (seq == 0x9e0u || seq == 0x9e1u) stqr = find_stqr_by_hash(c, 0x1c151e8cu);
    else if (seq == 0x9e2u) stqr = find_stqr_by_hash(c, 0x7d2f1558u);
    if (stqr) c->r[0] = stqr;
    int idx = find_hook_idx(0xb6d72cu);
    core_call_prev(c, 0xb6d72cu, idx >= 0 ? g_hooks[idx].prev : 0u);
}

static void hook_bgm_select(Cpu *c) {
    /* sub_604E60D4(ctl, entry, has_theme_ptr, id_ptr): route Shen(11580), Yama(11581), Abyssal(11582 & 11503) battle BGM */
    uint32_t qid = core_quest_id();
    uint16_t e0 = (c->r[1] >= 0x10000u) ? g_rd16(c->r[1]) : 0u;
    uint8_t etype = (uint8_t)(e0 & 0xFFu);
    uint32_t seq = 0;
    uint32_t mgr = g_rd32(MAIN + 0x2126a64u);
    if (qid == 11580u && (e0 == 0x0213u || etype == 19u)) {
        if (!mgr || find_shen_stqr(c)) {
            uint32_t area = mgr ? core_guest_call(c, MAIN + 0x4971cu, 0, 0, 0, 0) : 0u;
            seq = (area == 5u) ? 0x9f1u : 0x9f0u;
        }
    } else if (qid == 11581u && (etype == 17u || e0 == 0x0313u)) {
        if (!mgr || find_stqr_by_hash(c, 0x1c151e8cu))
            seq = 0x9e0u;
    } else if ((qid == 11582u || qid == 11503u) && etype == 46u) {
        if (!mgr || find_stqr_by_hash(c, 0x7d2f1558u))
            seq = 0x9e2u;
    }
    if (seq) {
        if (c->r[2] >= 0x10000u) g_wr8(c->r[2], 1u);
        if (c->r[3] >= 0x10000u) g_wr32(c->r[3], seq);
        c->r[0] = seq;
        return;
    }
    int idx = find_hook_idx(0x4e60d4u);
    core_call_prev(c, 0x4e60d4u, idx >= 0 ? g_hooks[idx].prev : 0u);
}

/* ---- 11. Hunter part recovery on 0x288954 (Quest + Lobby, including slot 0 body) ----
 * On rapid scene transitions (especially Quest 2+ in mhgurecomp), sResource can
 * retain a cached armor/weapon rArchive with flags&1==1 after its child rModel
 * was evicted during teardown. Native 288D10 -> 152960 then returns 0: state 4
 * drops the part to idle (state=1, mesh=0, pending!=MAX, installed=MAX),
 * permanently losing the model (for slot 0 where part==actor, [actor+0xf0]==0
 * -> hunter disappears on 11582 / freezes buried in 4:3 on 11503).
 * Recover via GU's own native 152960 probe, 306E98 state-3 rebind, or 152F6C
 * ticket release + 2899FC re-request.
 * NOTE: slot 0 is uPlayer itself (part == actor, so [part+0x30] is actor->parent,
 * NOT actor!); slots 1..8 are child uPlayerPart objects with [part+0x30] == actor. */
typedef struct PartRecoverySlot {
    uint32_t target_id;
    uint8_t  stage;    /* 0=probe, 1=rerequest_after_wait */
    uint8_t  attempts;
    uint8_t  wait;
} PartRecoverySlot;

typedef struct HunterPartRecovery {
    uint32_t actor;
    uint8_t  slot0_diag_logged;
    PartRecoverySlot slots[9];
} HunterPartRecovery;

static HunterPartRecovery g_part_rec[4];
static bool g_in_part_recovery;

static void hook_update_parts(Cpu *c) {
    uint32_t actor = c->r[0];
    int idx = find_hook_idx(0x288954u);
    core_call_prev(c, 0x288954u, idx >= 0 ? g_hooks[idx].prev : 0u);
    uint32_t saved_ret = c->r[0];

    if (g_in_part_recovery || actor < 0x1000u) return;
    uint32_t role = g_rd32(actor + 0x13c8u); /* 0=quest, 1=lobby */
    if (role > 1u) return;
    /* Skip Prowler (bit 3 of +0x13cc) or pending equip-change mask (+0x2480). */
    if ((g_rd32(actor + 0x13ccu) & 8u) != 0u || g_rd32(actor + 0x2480u) != 0u) return;

    uint32_t pm = g_rd32(MAIN + 0x1885b58u);
    if (pm < 0x1000u) return;
    int player_slot = -1;
    for (int ps = 0; ps < 4; ps++) {
        if (g_rd32(pm + 0x1cu + 4u * (uint32_t)ps) == actor) { player_slot = ps; break; }
    }
    if (player_slot < 0) return;

    uint32_t res_mgr = g_rd32(MAIN + 0x18571e8u);
    if (res_mgr < 0x1000u) return;

    HunterPartRecovery *entry = &g_part_rec[player_slot];
    if (entry->actor != actor) {
        memset(entry, 0, sizeof(*entry));
        entry->actor = actor;
    }

    static const uint8_t k_slots[7] = { 0u, 1u, 2u, 3u, 4u, 7u, 8u };
    g_in_part_recovery = true;
    for (uint32_t si = 0; si < 7u; si++) {
        uint32_t slot = k_slots[si];
        uint32_t part = g_rd32(actor + 0x2384u + 4u * slot);
        PartRecoverySlot *st = &entry->slots[slot];
        /* Slot 0 is uPlayer itself (part == actor); child slots 1..8 have [part+0x30] == actor. */
        bool valid_part = (slot == 0u)
            ? (part == actor)
            : (part >= 0x1000u && g_rd32(part + 0x30u) == actor);
        if (!valid_part) {
            memset(st, 0, sizeof(*st));
            continue;
        }
        uint32_t state     = g_rd32(part + 0x1378u);
        uint32_t mesh      = g_rd32(part + 0xf0u);
        uint32_t pending   = g_rd32(part + 0x137cu);
        uint32_t installed = g_rd32(part + 0x1380u);

        if (slot == 0u && mesh == 0u && state == 1u && !entry->slot0_diag_logged && g_rt.log) {
            entry->slot0_diag_logged = 1u;
            g_rt.log("[MHGU002Core] slot0 unbound actor=%08x role=%u state=%u pending=%08x installed=%08x arc16=%08x\n",
                     actor, role, state, pending, installed, g_rd32(actor + 0x2644u + 4u * 16u));
        }

        if (mesh != 0u || pending == 0xFFFFFFFFu || installed != 0xFFFFFFFFu) {
            memset(st, 0, sizeof(*st));
            continue;
        }
        if (state != 1u) continue;

        if (st->target_id != pending) {
            st->target_id = pending;
            st->stage = 0u;
            st->attempts = 0u;
            /* Give Frontier's lobby recovery (wait=2) first dibs in lobby; recover promptly in quests. */
            st->wait = (role == 1u) ? 4u : 2u;
        }
        if (st->wait > 0u) {
            st->wait--;
            continue;
        }

        if (st->stage == 1u) {
            st->stage = 0u;
            st->wait = 10u;
            core_guest_call(c, MAIN + 0x2899fcu, actor, slot, pending, 0u);
            if (g_rt.log) {
                g_rt.log("[MHGU002Core] part recovery actor=%08x role=%u slot=%u id=%u action=rerequest\n",
                         actor, role, slot, pending);
            }
            continue;
        }

        if (st->attempts >= 3u) continue;
        st->attempts++;

        uint32_t key = 0u;
        if (slot <= 4u) {
            uint32_t vt = g_rd32(actor);
            uint32_t gender_fn = (vt >= 0x1000u) ? g_rd32(vt + 0x164u) : 0u;
            uint32_t gender = gender_fn ? core_guest_call(c, gender_fn, actor, 0u, 0u, 0u) : 0u;
            key = core_guest_call(c, MAIN + 0x286658u, actor, gender, slot, pending);
        } else {
            uint32_t equip = g_rd32(actor + 0x13c4u);
            if (equip < 0x1000u) continue;
            uint32_t wkind = g_rd8(equip + 0x4d4u);
            key = core_guest_call(c, MAIN + 0x286ac0u, actor, wkind, slot - 7u, pending);
        }
        /* Restrict to retail GU file IDs so Frontier extended models stay untouched. */
        if (key < 1u || key > 0x106cfu) continue;

        uint32_t found = core_guest_call(c, MAIN + 0x152960u, res_mgr, key, 0u, 0u);
        if (found != 0u) {
            core_guest_call(c, MAIN + 0x887660u, found, 0u, 0u, 0u);
            core_guest_call(c, MAIN + 0x306e98u, part, 3u, 0u, 0u);
            st->wait = 10u;
            if (g_rt.log) {
                g_rt.log("[MHGU002Core] part recovery actor=%08x role=%u slot=%u id=%u action=rebind\n",
                         actor, role, slot, pending);
            }
        } else {
            uint32_t ticket = (slot <= 4u) ? (16u + slot) : ((slot == 7u) ? 23u : 24u);
            uint32_t arc = g_rd32(actor + 0x2644u + 4u * ticket);
            if (arc != 0u) {
                core_guest_call(c, MAIN + 0x152f6cu, res_mgr, arc, actor, 0u);
                g_wr32(actor + 0x2644u + 4u * ticket, 0u);
            }
            st->stage = 1u;
            st->wait = 2u;
            if (g_rt.log) {
                g_rt.log("[MHGU002Core] part recovery actor=%08x role=%u slot=%u id=%u action=release_arc arc=%08x\n",
                         actor, role, slot, pending, arc);
            }
        }
    }
    g_in_part_recovery = false;
    c->r[0] = saved_ret;
}

/* ---- Install & Uninstall all fnhook_set handlers ---- */
bool mhgu002_install_guest_hooks(void) {
    if (g_hooks_installed) return true;
    g_hook_cnt = 0;

    /* Core table loaders */
    add_hook(0x192340u, "mg006_item_data",     hook_table_loader);
    add_hook(0x2728d4u, "mg006_pwl_data",      hook_table_loader);
    for (uint32_t i = 0; i < MG006_GEAR_LOADER_COUNT; i++) {
        char nm[32];
        snprintf(nm, sizeof(nm), "mg006_gear_%02u", i);
        add_hook(k_gear_loader_rvas[i], nm, hook_table_loader);
    }
    add_hook(0x58a60u,  "mg006_nando_load",    hook_nando_load);
    add_hook(0x12c2b0u, "mg006_insect_load",   hook_insect_load);
    add_hook(0xb839a8u, "mg006_gmd_load",      hook_gmd_load);

    /* 12-bit items, KIRX sharpness, BUI break rewards, Shen/Yama reward bundle */
    add_hook(0x1943d4u, "mg006_obtained_set",  hook_obtained_set);
    add_hook(0x194408u, "mg006_obtained_clr",  hook_obtained_clear);
    add_hook(0x19443cu, "mg006_obtained_tst",  hook_obtained_test);
    add_hook(0x199ae4u, "mg006_item_sort",     hook_item_box_sort);
    add_hook(0xf4724u,  "mg006_kire_slash",    hook_kire_slash);
    add_hook(0x3a3874u, "mg006_bui_record",    hook_bui_record);
    add_hook(0x38211cu, "mg006_shen_reward",   hook_shen_reward_bundle);

    /* Quests, Monsters, Marathon Preload/CRO/Tally, Stages */
    add_hook(0x39bb30u, "mg006_qg_append",     hook_quest_group_append);
    add_hook(0x3b2174u, "mg006_q_unlocked",    hook_quest_unlocked);
    add_hook(QUEST_LOAD_CLASS_RVA, "mg006_q_load_class",  hook_quest_load_class);
    add_hook(QUEST_G_RANK_CLASS_RVA, "mg006_q_g_rank",      hook_quest_g_rank_class);
    add_hook(0x39f2b0u, "mg006_q_reset",       hook_quest_reset);
    add_hook(0x3abc00u, "mg006_q_setup",       hook_quest_setup);
    add_hook(0x3a3930u, "mg006_em_completed",  hook_em_completed);
    add_hook(0x264240u, "mg006_rank_points",   hook_rank_points);
    add_hook(0x4ed10u,  "mg006_cro_name",      hook_cro_name);
    add_hook(0x4ed48u,  "mg006_cro_loaded",    hook_cro_is_loaded);
    add_hook(0x4ed9cu,  "mg006_cro_load",      hook_cro_load);
    add_hook(0x4edecu,  "mg006_cro_unload",    hook_cro_unload);
    add_hook(0x4ebccu,  "mg006_em_create",     hook_em_create);
    add_hook(0x68a70u,  "mg006_quest_prep",    hook_quest_prep);
    add_hook(0x68c40u,  "mg006_quest_rel",     hook_quest_release);
    add_hook(0x15334cu, "mg006_em_arc_req",    hook_em_arc_request);
    add_hook(0x153370u, "mg006_em_arc_rel",    hook_em_arc_release);
    add_hook(0x152fccu, "mg006_arc_loaded",    hook_arc_is_loaded);
    add_hook(0x69c258u, "mg006_em_record",     hook_em_record);
    add_hook(0x55bda4u, "mg006_name_index",    hook_name_index);
    add_hook(0x152960u, "mg006_file_id",       hook_file_id);
    add_hook(0x15339cu, "mg006_stage_path",    hook_stage_path);

    /* Own 002 Icons & BGM STQR */
    add_hook(0x56ef50u, "mg006_icon_set",      hook_icon_set);
    add_hook(0xb80fd0u, "mg006_tex_entry",     hook_tex_entry);
    add_hook(0xa4faf0u, "mg006_tex_bind",      hook_tex_bind);
    add_hook(0x3a3178u, "mg006_board_icon",    hook_board_icon);
    add_hook(0x39b658u, "mg006_qd_load",       hook_quest_data_load);
    add_hook(0xb6d72cu, "mg006_bgm_stqr",      hook_bgm_stqr);
    add_hook(0x4e60d4u, "mg006_bgm_select",    hook_bgm_select);

    /* Quest + Lobby hunter model/texture stale-ARC recovery */
    add_hook(0x288954u, "mg006_player_parts",  hook_update_parts);

    g_hooks_installed = true;
    if (g_rt.log)
        g_rt.log("[MHGU002Core] installed %u chained fnhook_set guest handlers\n", g_hook_cnt);
    return true;
}

void mhgu002_uninstall_guest_hooks(void) {
    if (!g_hooks_installed || !g_rt.fnhook_get || !g_rt.fnhook_set) return;
    for (int32_t i = (int32_t)g_hook_cnt - 1; i >= 0; i--) {
        uint32_t pc = MAIN + g_hooks[i].rva;
        if (g_hooks[i].installed && g_rt.fnhook_get(pc) == g_hooks[i].hle)
            g_rt.fnhook_set(pc, g_hooks[i].prev);
        g_hooks[i].installed = false;
    }
    g_hooks_installed = false;
    for (uint32_t m = 0; m < MG006_MONSTER_COUNT; m++) {
        free(g_bins[m].raw);
        g_bins[m].raw = NULL;
    }
}
