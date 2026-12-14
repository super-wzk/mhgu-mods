#pragma once
/* ARM guest adapter. The existing Cpu* business hooks keep their host ABI layout. */
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <string.h>
#ifndef MHGU_MONSTERS_NRO
#include "../core/engine_module_api.h"
#endif
#include "../core/mhgu002_gen.h"

typedef struct __attribute__((aligned(8))) Cpu {
    uint32_t r[16], pc, nf, zf, cf, vf, qf, ge, fpscr, tpidruro, tpidrurw, excl_addr, pad0;
    uint64_t excl_val;
    void *thread; uint32_t thread_pad;
    uint8_t pad[128];
    union { uint8_t simd[256]; union { float f[64]; uint32_t s[64]; double d[32]; } v; };
} Cpu;
_Static_assert(sizeof(Cpu) == 512 && offsetof(Cpu, simd) == 256, "guest Cpu ABI");
typedef void (*GuestFn)(Cpu *);
typedef void *HMODULE;
#define MAX_PATH 260
#ifndef MHGU_MONSTERS_NRO
enum { MAIN = 0x00200000u, GUEST_BASE_SHIFT = 0 };
#endif
#define GUEST_BASE 0u
#define GB ((uintptr_t)0u)
#define G2H(a) ((void *)(uintptr_t)(a))
static inline void *g_ptr(uint32_t a) { return G2H(a); }
static inline uint8_t g_rd8(uint32_t a) { return *(volatile uint8_t *)(uintptr_t)a; }
static inline uint16_t g_rd16(uint32_t a) { return *(volatile uint16_t *)(uintptr_t)a; }
static inline uint32_t g_rd32(uint32_t a) { return *(volatile uint32_t *)(uintptr_t)a; }
static inline void g_wr8(uint32_t a, uint8_t v) { *(volatile uint8_t *)(uintptr_t)a = v; }
static inline void g_wr16(uint32_t a, uint16_t v) { *(volatile uint16_t *)(uintptr_t)a = v; }
static inline void g_wr32(uint32_t a, uint32_t v) { *(volatile uint32_t *)(uintptr_t)a = v; }
static inline bool g_rd32_safe(uint32_t a, uint32_t *out) {
    if (a < 0x1000u || a > 0xfffffffbu) return false;
    *out = g_rd32(a); return true;
}
static inline bool g_is_interp_stub(uint32_t owner, uint32_t pc) {
    return owner && g_rd32(owner) == 0xe51ff004u && g_rd32(owner + 4u) == pc;
}

/* Forge returns a 24-byte Hook by value: its hidden result pointer is r0.
 * Declaring it void (as an ordinary three-argument function) corrupts the ABI. */
typedef struct ForgeHook { uint32_t target, detour, trampoline, context, flags, state; } ForgeHook;
extern ForgeHook forge_hook_create(void *target, void *detour, void **original);
typedef struct ForgePatch { uint32_t address, size, patch, original, enabled; } ForgePatch;
extern ForgePatch forge_patch_create(void *address, const void *bytes, uint32_t size, bool enable);
extern uint32_t forge_mem_getMainTextAddr(void);
extern const char *forge_fs_getRomFsMountPoint(void);
extern bool forge_fs_openFile(const char *, uint32_t, uint32_t *);
extern bool forge_fs_getFileSize(uint32_t, int64_t *);
extern bool forge_fs_readFile(uint32_t, int64_t, void *, size_t);
extern void forge_fs_closeFile(uint32_t);
extern void forge_log(int level, const char *format, ...);

void arm_call_tramp(void *target, Cpu *cpu);
void mhgu_guest_dispatch(uint32_t slot, Cpu *cpu);
void mhgu_guest_log(const char *, ...);
void mhgu_guest_mark_interpreted(uint32_t rva);
bool mhgu_guest_function_entry(uint32_t rva);
void mhgu_guest_note_veneer(void);
int _stricmp(const char *, const char *);
uint32_t mhgu_guest_register(const char *,GuestFn);
bool mhgu_guest_set(uint32_t,uint32_t);
uint32_t mhgu_guest_get(uint32_t);
GuestFn mhgu_guest_lookup(uint32_t);
void mhgu_guest_original(Cpu *,uint32_t);
void mhgu_guest_rt_dispatch(Cpu *);
bool mhgu_guest_room(uint32_t,bool);
uint32_t mhgu_guest_alloc(uint32_t);


bool mhgu_guest_code_word(uint32_t,uint32_t *);
