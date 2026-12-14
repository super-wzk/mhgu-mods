#pragma once
#include <windows.h>
#include <stdbool.h>
#include <stdint.h>

static inline bool mg001_read32_safe(uint32_t addr, uint32_t *out) {
    SIZE_T got = 0;
    if (addr < 0x1000u || (uint64_t)addr + 4u > 0x100000000ULL) return false;
    return ReadProcessMemory(GetCurrentProcess(), (void *)(0x10000000000ULL + addr), out, 4, &got) && got == 4;
}

/* mhgurecomp dispatch_interpret() installs an 8-byte stub:
 *   +0: 0xE51FF004 (ldr pc, [pc, #-4])
 *   +4: pc         (original guest function entry)
 * When an IPS patch (MG001 Shen/Yama/DE) modifies instructions inside `pc`,
 * `fnhook_get(pc)` returns this interp stub. Replacing it with our HLE hook
 * is safe because `fnhook_call_original(c, pc)` checks `interpreted(pc)` and
 * runs `interp_run(c)`, executing MG001's IPS patches directly! */
static inline bool mg001_is_interp_stub(uint32_t owner, uint32_t pc) {
    uint32_t w0 = 0, w1 = 0;
    if (!owner) return false;
    if (!mg001_read32_safe(owner, &w0) || !mg001_read32_safe(owner + 4u, &w1)) return false;
    return w0 == 0xE51FF004u && w1 == pc;
}
