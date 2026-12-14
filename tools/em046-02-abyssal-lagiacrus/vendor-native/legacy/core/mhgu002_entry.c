/* MHGU002Core.dll entry point, x64 runner detours (0.17.9, 0.21.1, 0.21.7),
 * NRO placement, and exported sibling-DLL contract. */
#include "mhgu002_core.h"
#include <bcrypt.h>
#include <stdio.h>

CoreRunner g_rt;
char       g_romfs_002_dir[MAX_PATH];
uint32_t   g_subsdk1_base;
uint32_t   g_subsdk1_end;
bool       g_mods_patched;
bool       g_nro_loaded;
bool       g_hooks_installed;
bool       g_reg_extended;

typedef ModulePrefix *(*LoadNroFn)(const char *, const uint8_t *, size_t, uint32_t);
typedef void (*ModsPatchCodeFn)(void);

static LoadNroFn        s_load_nro_orig;
static uint8_t         *s_load_nro_entry, *s_load_nro_bridge;
static uint8_t          s_load_nro_saved[16];
static uint32_t         s_low_next  = MG006_PEER_LOW_BASE;
static uint32_t         s_high_next = 0xf0100000u;
static bool             s_sdk_released;

static ModsPatchCodeFn  s_mods_patch_orig;
static uint8_t         *s_mods_patch_entry, *s_mods_patch_bridge;
static uint8_t          s_mods_patch_saved[24];
static size_t           s_mods_patch_len;

static const uint8_t k_push12[12] = {
    0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53
};

static void write_abs_jmp(uint8_t *at, const void *to) {
    static const uint8_t op[6] = { 0xff, 0x25, 0, 0, 0, 0 };
    memcpy(at, op, 6);
    memcpy(at + 6, &to, 8);
}

/* Measure a safe position-independent prologue length (>= 14 bytes) on 0.17.9 / 0.21.1 / 0.21.7:
 * push r15..rbx (12B) + sub rsp, imm8 (4B -> 16B) OR sub rsp, imm32 (7B -> 19B). */
static size_t measure_safe_prologue(const uint8_t *entry) {
    if (!entry || memcmp(entry, k_push12, 12) != 0) return 0;
    if (entry[12] == 0x48 && entry[13] == 0x83 && entry[14] == 0xec) return 16;
    if (entry[12] == 0x48 && entry[13] == 0x81 && entry[14] == 0xec) return 19;
    return 0;
}

static bool install_detour(uint8_t *entry, const void *target, size_t plen,
                           uint8_t *saved_out, uint8_t **bridge_out) {
    if (!entry || plen < 14 || plen > 24) return false;
    uint8_t *bridge = (uint8_t *)VirtualAlloc(NULL, 64, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (!bridge) return false;
    memcpy(saved_out, entry, plen);
    memcpy(bridge, entry, plen);
    write_abs_jmp(bridge + plen, entry + plen);
    DWORD old = 0;
    if (!VirtualProtect(bridge, 64, PAGE_EXECUTE_READ, &old) ||
        !VirtualProtect(entry, plen, PAGE_EXECUTE_READWRITE, &old)) {
        VirtualFree(bridge, 0, MEM_RELEASE);
        return false;
    }
    write_abs_jmp(entry, target);
    for (size_t i = 14; i < plen; i++) entry[i] = 0x90;
    VirtualProtect(entry, plen, old, &old);
    FlushInstructionCache(GetCurrentProcess(), entry, plen);
    FlushInstructionCache(GetCurrentProcess(), bridge, 64);
    *bridge_out = bridge;
    return true;
}

static void remove_detour(uint8_t **entry_p, uint8_t **bridge_p, const uint8_t *saved, size_t plen, const void *target) {
    if (!*entry_p) return;
    uint8_t expected[24];
    write_abs_jmp(expected, target);
    for (size_t i = 14; i < plen; i++) expected[i] = 0x90;
    DWORD old = 0;
    if (memcmp(*entry_p, expected, plen) == 0 && VirtualProtect(*entry_p, plen, PAGE_EXECUTE_READWRITE, &old)) {
        memcpy(*entry_p, saved, plen);
        VirtualProtect(*entry_p, plen, old, &old);
        FlushInstructionCache(GetCurrentProcess(), *entry_p, plen);
    }
    if (*bridge_p) VirtualFree(*bridge_p, 0, MEM_RELEASE);
    *entry_p = NULL;
    *bridge_p = NULL;
}

static bool sha256_matches_nro(const uint8_t *data, size_t len) {
    if (!data || len != MG006_NRO_LEN) return false;
    BCRYPT_ALG_HANDLE alg = NULL;
    uint8_t hash[32];
    bool ok = false;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, NULL, 0) < 0) return false;
    if (BCryptHash(alg, NULL, 0, (PUCHAR)data, (ULONG)len, hash, sizeof(hash)) >= 0)
        ok = (memcmp(hash, k_nro_sha256, 32) == 0);
    BCryptCloseAlgorithmProvider(alg, 0);
    return ok;
}

static void detour_mods_patch_code(void) {
    s_mods_patch_orig();
    mhgu002_on_mods_patched();
}

/* Optional host-wait HLE for peer Forge SDKs (e.g. mhgu-sdk.nro):
 * Returns 1 while waiting for 001 subsdk1 DT_INIT + all loaded 002 companion DLLs,
 * then commits 002 REG_TABLES (180..186) and returns 0 so the SDK installs on top of 002! */
static void hle_sdk_wait_for_host(Cpu *c) {
    if (s_sdk_released) { c->r[0] = 0u; return; }
    if (!g_nro_loaded || !g_hooks_installed || !g_rt.fnhook_get) { c->r[0] = 1u; return; }
    /* When 001/subsdk1 is present, wait until subsdk1 DT_INIT has relocated MAIN+0x1839618! */
    if (g_subsdk1_base && g_rd32(MAIN + 0x1839618u) == (MAIN + 0x1732a68u)) {
        c->r[0] = 1u;
        return;
    }
    static const struct { const wchar_t *dll; uint32_t fence_va; } k_fences[] = {
        { L"WaterStageAlias.dll",    0x0035339cu },
        { L"WaterSwim.dll",          0x004b2928u },
        { L"WaterQuestAccess.dll",   0x005bcac4u },
        { L"WaterAbyssal.dll",       0x003838fcu },
        { L"CeadeusRuntime.dll",     0x0070005cu },
        { L"DireMiralisRuntime.dll", 0x0036b15cu },
        { L"MorudomuntoRuntime.dll", 0x011c2af4u },
    };
    unsigned loaded = 0, ready = 0;
    for (unsigned i = 0; i < 7u; i++) {
        if (!GetModuleHandleW(k_fences[i].dll)) continue;
        loaded++;
        uint32_t h = g_rt.fnhook_get(k_fences[i].fence_va);
        if (h >= 0x03000000u && h < 0x03100000u) ready++;
    }
    if (ready < loaded) { c->r[0] = 1u; return; }

    /* All loaded 002 DLLs and 001 subsdk1 DT_INIT are complete: commit 002 REG_TABLES before SDK! */
    mhgu002_extend_reg_tables_once();
    s_sdk_released = true;
    if (g_rt.log) {
        g_rt.log("[MHGU002Core] SDK host gate released: companions=%u/%u reg_extended=%d\n",
                 ready, loaded, g_reg_extended ? 1 : 0);
    }
    c->r[0] = 0u;
}

static ModulePrefix *detour_load_nro(const char *name, const uint8_t *data, size_t len, uint32_t requested) {
    if (name && _stricmp(name, "000-mg001-shen.nro") == 0) {
        if (g_nro_loaded || !sha256_matches_nro(data, len)) {
            if (g_rt.log) g_rt.log("[MHGU002Core] refused 000-mg001-shen.nro (duplicate or hash mismatch, len=%zu)\n", len);
            return NULL;
        }
        ModulePrefix *m = s_load_nro_orig(name, data, len, MG006_NRO_BASE);
        if (m) {
            if (g_rt.log) g_rt.log("[MHGU002Core] Shen+Yama NRO pinned at %08x (size=%08x)\n", m->base, m->size);
            mhgu002_on_shen_nro_loaded();
        }
        return m;
    }
    /* Peer NRO placement above 000-mg001-shen.nro + 512 KiB veneer arena (identical to mg005_nro_placement.c) */
    if (!((requested >= 0x03200000u && requested < 0x03e00000u) ||
          (requested >= 0xf0100000u && requested < 0xf8100000u)))
        return s_load_nro_orig(name, data, len, requested);
    if (!data || len < 0x80u || memcmp(data + 0x10, "NRO0", 4) != 0) return NULL;
    uint32_t off = 0, sz = 0, bss = 0;
    memcpy(&off, data + 0x30, 4); memcpy(&sz, data + 0x34, 4); memcpy(&bss, data + 0x38, 4);
    uint64_t image = (uint64_t)off + sz;
    uint64_t aligned = (image + bss + 0xfffu) & ~0xfffull;
    if (image > len || aligned >= 0x10000000u) return NULL;
    uint32_t *cursor = &s_low_next; uint32_t end = 0x03e00000u;
    if ((uint64_t)*cursor + aligned + 0x10000u > end) { cursor = &s_high_next; end = 0xf8100000u; }
    if ((uint64_t)*cursor + aligned + 0x10000u > end) return NULL;
    ModulePrefix *m = s_load_nro_orig(name, data, len, *cursor);
    if (m) *cursor = (m->base + m->size + 0xffffu) & ~0xffffu;
    return m;
}

/* Resolve <mod_root>/romfs/nativeNX/mhgu_002 from host->module_dir OR sibling mods/10-MHGU-SevenMonsters */
static bool resolve_002_romfs_dir(const char *module_dir) {
    /* Try 1: <module_dir>/../../mods/10-MHGU-SevenMonsters/romfs/nativeNX/mhgu_002
     * (standard layout: <root>/engine_modules/MHGU002Core -> <root>/mods/10-MHGU-SevenMonsters/...) */
    char base[MAX_PATH];
    snprintf(base, sizeof(base), "%s", module_dir ? module_dir : ".");
    for (int up = 0; up < 2; up++) {
        char *sl = strrchr(base, '\\');
        if (!sl) sl = strrchr(base, '/');
        if (sl) *sl = '\0';
    }
    const char *cands[] = {
        "%s\\mods\\10-MHGU-SevenMonsters\\romfs\\nativeNX\\mhgu_002",
        "%s\\10-MHGU-SevenMonsters\\romfs\\nativeNX\\mhgu_002",
        "%s\\romfs\\nativeNX\\mhgu_002",
    };
    for (size_t i = 0; i < sizeof(cands) / sizeof(cands[0]); i++) {
        char probe[MAX_PATH * 2];
        snprintf(g_romfs_002_dir, sizeof(g_romfs_002_dir), cands[i], base);
        snprintf(probe, sizeof(probe), "%s\\core_extras.bin", g_romfs_002_dir);
        DWORD attr = GetFileAttributesA(probe);
        if (attr != INVALID_FILE_ATTRIBUTES) return true;
    }
    /* Dynamic scan of <base>/mods/* so renaming the 002 mod folder still works! */
    char pat[MAX_PATH * 2];
    snprintf(pat, sizeof(pat), "%s\\mods\\*", base);
    WIN32_FIND_DATAA fd;
    HANDLE hf = FindFirstFileA(pat, &fd);
    if (hf != INVALID_HANDLE_VALUE) {
        do {
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] != '.') {
                char probe[MAX_PATH * 2];
                snprintf(g_romfs_002_dir, sizeof(g_romfs_002_dir), "%s\\mods\\%s\\romfs\\nativeNX\\mhgu_002", base, fd.cFileName);
                snprintf(probe, sizeof(probe), "%s\\core_extras.bin", g_romfs_002_dir);
                if (GetFileAttributesA(probe) != INVALID_FILE_ATTRIBUTES) { FindClose(hf); return true; }
            }
        } while (FindNextFileA(hf, &fd));
        FindClose(hf);
    }
    /* Try 2: module_dir/data (fallback if packaged beside DLL) */
    snprintf(g_romfs_002_dir, sizeof(g_romfs_002_dir), "%s\\data", module_dir ? module_dir : ".");
    char probe[MAX_PATH * 2];
    snprintf(probe, sizeof(probe), "%s\\core_extras.bin", g_romfs_002_dir);
    return GetFileAttributesA(probe) != INVALID_FILE_ATTRIBUTES;
}

/* ---- Exported sibling-DLL API (for DireMiralisRuntime, MorudomuntoRuntime, WaterAbyssal) ---- */
MHGU_ENGINE_MODULE_EXPORT bool mhgu002_core_ready(void) {
    return g_nro_loaded && g_hooks_installed;
}

MHGU_ENGINE_MODULE_EXPORT uint32_t mhgu002_resolve_site(uint32_t main_rva) {
    uint32_t w = 0;
    if (!g_rd32_safe(MAIN + main_rva, &w)) return 0;
    if ((w & 0xFFFFF000u) == 0xE28FF000u) {
        uint32_t rot = ((w >> 8) & 0xFu) * 2u;
        uint32_t imm = w & 0xFFu;
        uint32_t off = rot ? ((imm >> rot) | (imm << (32u - rot))) : imm;
        uint32_t veneer = (MAIN + main_rva + 8u) + off;
        uint32_t vw0 = 0, vw1 = 0;
        if (g_rd32_safe(veneer, &vw0) && vw0 == 0xE51FF004u && g_rd32_safe(veneer + 4u, &vw1))
            return vw1;
        return veneer;
    }
    return 0;
}

MHGU_ENGINE_MODULE_EXPORT bool mhgu002_subsdk1_range(uint32_t *out_base, uint32_t *out_end) {
    if (!g_subsdk1_base) return false;
    if (out_base) *out_base = g_subsdk1_base;
    if (out_end) *out_end = g_subsdk1_end;
    return true;
}

static void core_shutdown(void) {
    mhgu002_uninstall_guest_hooks();
    remove_detour(&s_load_nro_entry, &s_load_nro_bridge, s_load_nro_saved, 16, (const void *)detour_load_nro);
    remove_detour(&s_mods_patch_entry, &s_mods_patch_bridge, s_mods_patch_saved, s_mods_patch_len, (const void *)detour_mods_patch_code);
    s_load_nro_orig = NULL;
    s_mods_patch_orig = NULL;
    g_mods_patched = g_nro_loaded = g_hooks_installed = g_reg_extended = false;
    s_low_next = MG006_PEER_LOW_BASE;
    s_high_next = 0xf0100000u;
    s_sdk_released = false;
}

MHGU_ENGINE_MODULE_EXPORT const uint32_t mhgu_engine_module_api = MHGU_ENGINE_MODULE_API;

MHGU_ENGINE_MODULE_EXPORT bool mhgu_engine_module_entry(const MhguHost *host, MhguEngineModule *out) {
    if (!host || host->api < MHGU_ENGINE_MODULE_API || !out) return false;
    memset(&g_rt, 0, sizeof(g_rt));
    g_rt.exe = GetModuleHandleW(NULL);
    g_rt.log = host->log;

    #define RESOLVE(field, sym) g_rt.field = (typeof(g_rt.field))GetProcAddress(g_rt.exe, sym)
    RESOLVE(dispatch_lookup,      "dispatch_lookup");
    RESOLVE(dispatch_function_at, "dispatch_function_at");
    RESOLVE(dispatch_interpret,   "dispatch_interpret");
    RESOLVE(fnhook_get,           "fnhook_get");
    RESOLVE(fnhook_set,           "fnhook_set");
    RESOLVE(fnhook_room,          "fnhook_room");
    RESOLVE(fnhook_call_original, "fnhook_call_original");
    RESOLVE(hle_register,         "hle_register");
    RESOLVE(hle_alloc,            "hle_alloc");
    RESOLVE(rt_dispatch,          "rt_dispatch");
    RESOLVE(interp_add_range,     "interp_add_range");
    RESOLVE(mods_code_word,       "mods_code_word");
    #undef RESOLVE

    if (!g_rt.dispatch_lookup || !g_rt.fnhook_set || !g_rt.hle_register || !g_rt.rt_dispatch) {
        if (g_rt.log) g_rt.log("[MHGU002Core] missing required host exports\n");
        return false;
    }

    if (!resolve_002_romfs_dir(host->module_dir)) {
        if (g_rt.log) g_rt.log("[MHGU002Core] could not locate mhgu_002/core_extras.bin from %s\n", host->module_dir);
        return false;
    }

    /* Install x64 detours on loader_load_nro & mods_patch_code (verified on 0.17.9, 0.21.1, 0.21.7) */
    uint8_t *nro_fn = (uint8_t *)GetProcAddress(g_rt.exe, "loader_load_nro");
    uint8_t *mod_fn = (uint8_t *)GetProcAddress(g_rt.exe, "mods_patch_code");
    size_t nro_len = measure_safe_prologue(nro_fn);
    size_t mod_len = measure_safe_prologue(mod_fn);
    if (nro_len != 16 || !mod_len) {
        if (g_rt.log) g_rt.log("[MHGU002Core] unsupported host prologue (nro=%zu mod=%zu)\n", nro_len, mod_len);
        return false;
    }
    if (!install_detour(nro_fn, (const void *)detour_load_nro, nro_len, s_load_nro_saved, &s_load_nro_bridge))
        return false;
    s_load_nro_entry = nro_fn;
    s_load_nro_orig = (LoadNroFn)s_load_nro_bridge;

    if (!install_detour(mod_fn, (const void *)detour_mods_patch_code, mod_len, s_mods_patch_saved, &s_mods_patch_bridge)) {
        remove_detour(&s_load_nro_entry, &s_load_nro_bridge, s_load_nro_saved, 16, (const void *)detour_load_nro);
        return false;
    }
    s_mods_patch_entry = mod_fn;
    s_mods_patch_len = mod_len;
    s_mods_patch_orig = (ModsPatchCodeFn)s_mods_patch_bridge;

    g_rt.hle_register("mhgu_sdk_runtime_wait_for_host", hle_sdk_wait_for_host);

    out->name = "MHGU002Core (Independent 7-Monster Runtime Base)";
    out->shutdown = core_shutdown;
    if (g_rt.log)
        g_rt.log("[MHGU002Core] initialized (port=%s, data=%s, mods_code_word=%d)\n",
                 host->port_version ? host->port_version : "?", g_romfs_002_dir, g_rt.mods_code_word != NULL);
    return true;
}

