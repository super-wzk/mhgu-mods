#pragma once
#ifdef MHGU_GUEST_NRO
#include "../nro_port/mhgu_guest_compat.h"
#else
#include <windows.h>
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "engine_module_api.h"
#include "mhgu002_gen.h"

/* Pinned MHGURecomp guest CPU ABI (verified on 0.17.9, 0.21.1, 0.21.7) */
typedef struct __attribute__((aligned(16))) Cpu {
    uint32_t r[16], pc, nf, zf, cf, vf, qf, ge, fpscr, tpidruro, tpidrurw, excl_addr, pad0;
    uint64_t excl_val;
    void    *thread;
    uint8_t  pad[128], simd[256];
} Cpu;
_Static_assert(sizeof(Cpu) == 512 && offsetof(Cpu, simd) == 256, "pinned CPU ABI");

typedef void (*GuestFn)(Cpu *);
typedef struct ModulePrefix { const char *name; uint32_t base, size; } ModulePrefix;

enum {
    MAIN = 0x00200000u,
    GUEST_BASE_SHIFT = 40,
};

#define GB ((uintptr_t)0x10000000000ULL)

static inline void *g_ptr(uint32_t addr) {
    return (void *)(GB + (uintptr_t)addr);
}
static inline uint32_t g_rd32(uint32_t addr) {
    uint32_t v = 0;
    memcpy(&v, g_ptr(addr), 4);
    return v;
}
static inline void g_wr32(uint32_t addr, uint32_t v) {
    memcpy(g_ptr(addr), &v, 4);
}
static inline uint16_t g_rd16(uint32_t addr) {
    uint16_t v = 0;
    memcpy(&v, g_ptr(addr), 2);
    return v;
}
static inline void g_wr16(uint32_t addr, uint16_t v) {
    memcpy(g_ptr(addr), &v, 2);
}
static inline uint8_t g_rd8(uint32_t addr) {
    uint8_t v = 0;
    memcpy(&v, g_ptr(addr), 1);
    return v;
}
static inline void g_wr8(uint32_t addr, uint8_t v) {
    memcpy(g_ptr(addr), &v, 1);
}
static inline bool g_rd32_safe(uint32_t addr, uint32_t *out) {
    SIZE_T got = 0;
    if (addr < 0x1000u || (uint64_t)addr + 4u > 0x100000000ULL) return false;
    return ReadProcessMemory(GetCurrentProcess(), g_ptr(addr), out, 4, &got) && got == 4;
}
static inline bool g_is_interp_stub(uint32_t owner, uint32_t pc) {
    uint32_t w0 = 0, w1 = 0;
    if (!owner) return false;
    if (!g_rd32_safe(owner, &w0) || !g_rd32_safe(owner + 4u, &w1)) return false;
    return w0 == 0xE51FF004u && w1 == pc;
}
#endif

/* Runner host symbols resolved dynamically from GetModuleHandleW(NULL) */
typedef struct CoreRunner {
    HMODULE exe;
    void (*log)(const char *, ...);
    GuestFn  (*dispatch_lookup)(uint32_t pc);
    uint32_t (*dispatch_function_at)(uint32_t pc, uint32_t *next);
    int      (*dispatch_interpret)(uint32_t fn_start, uint32_t fn_end);
    uint32_t (*fnhook_get)(uint32_t pc);
    bool     (*fnhook_set)(uint32_t pc, uint32_t hle_addr);
    bool     (*fnhook_room)(uint32_t pc, bool outer);
    void     (*fnhook_call_original)(Cpu *c, uint32_t pc);
    uint32_t (*hle_register)(const char *name, GuestFn fn);
    uint32_t (*hle_alloc)(uint32_t size);
    void     (*rt_dispatch)(Cpu *c);
    void     (*interp_add_range)(uint32_t start, uint32_t end);
    bool     (*mods_code_word)(uint32_t addr, uint32_t *out_word); /* NULL on 0.17.9 */
} CoreRunner;

extern CoreRunner g_rt;
extern char       g_romfs_002_dir[MAX_PATH]; /* <mod_root>/romfs/nativeNX/mhgu_002 */
extern uint32_t   g_subsdk1_base;
extern uint32_t   g_subsdk1_end;
extern uint32_t   g_empty_str_va;
extern bool       g_mods_patched;
extern bool       g_nro_loaded;
extern bool       g_hooks_installed;
extern bool       g_reg_extended;

/* Arena bump allocator inside the second half of 000-mg001-shen.nro arena (0x034f8000..0x03538000) */
uint32_t arena_alloc(uint32_t size, uint32_t align);
void     arena_reset(void);

/* Execute a guest ARM function cleanly on the current CPU context (preserving r4-r11/lr/pc) */
uint32_t core_guest_call(Cpu *c, uint32_t target_va, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3);

/* Call the previously chained handler (if any) or original GU function at MAIN + rva */
void     core_call_prev(Cpu *c, uint32_t rva, uint32_t prev_owner);

/* Lifecycle callbacks */
void mhgu002_on_mods_patched(void);
void mhgu002_install_deferred_09d6f8(void);
void mhgu002_on_shen_nro_loaded(void);
void mhgu002_extend_reg_tables_once(void);
void mhgu002_apply_file_manifests(uint32_t new_files_va);
bool mhgu002_load_data_pack(void);
bool mhgu002_install_guest_hooks(void);
void mhgu002_uninstall_guest_hooks(void);

/* Query current quest ID from guest memory */
static inline uint32_t core_quest_id(void) {
    uint32_t q = 0, id = 0;
    if (g_rd32_safe(MAIN + 0x188ae38u, &q) && q && g_rd32_safe(q + 0xd68u, &id) && id)
        return id;
    if (g_rd32_safe(MAIN + 0x188ad90u, &q) && q && g_rd32_safe(q + 0xe0u, &id))
        return id;
    return 0;
}

/* Sibling DLL exported helpers */
MHGU_ENGINE_MODULE_EXPORT bool     mhgu002_core_ready(void);
MHGU_ENGINE_MODULE_EXPORT uint32_t mhgu002_resolve_site(uint32_t main_rva);
MHGU_ENGINE_MODULE_EXPORT bool     mhgu002_subsdk1_range(uint32_t *out_base, uint32_t *out_end);
