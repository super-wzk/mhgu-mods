/* Content-side transitional bridge and freestanding libc helpers for the
 * four-monster content NRO (em046_02_abyssal_lagiacrus.nro).
 *
 * Contains NO guest_runtime.o, NO arm_cpu_bridge.o, NO mhgu_hook_stubs,
 * NO mhgu_lookup_stubs, and NO water_outer. All CPU stubs, lookup trampolines,
 * and the 13 R3 shared hook dispatch chains live exclusively in
 * mhgu-water-runtime.nro. */
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>
#include "engine_module_api.h"
#include "mhgu_guest_compat.h"

typedef struct {
    int32_t (*register_shared_hook)(uint32_t role, uint32_t layer, GuestFn fn);
    GuestFn (*shared_next_tramp)(uint32_t role, uint32_t layer);
    void (*call_shared_next)(uint32_t role, uint32_t layer, Cpu *cpu);
    uint32_t (*alloc_cpu_stub)(const char *name, GuestFn fn);
    void (*call_tramp)(const void *target, Cpu *cpu);
    GuestFn (*guest_lookup)(uint32_t pc);
    void (*guest_original)(Cpu *cpu, uint32_t pc);
    void (*guest_rt_dispatch)(Cpu *cpu);
    uint32_t (*guest_alloc)(uint32_t bytes);
    void (*guest_log)(const char *text);
} ContentCpuBridge;

static ContentCpuBridge g_bridge;
static bool g_bridge_bound;

/* Rust wrappers into mhgu-water-api (WaterRuntimeV1) */
extern int32_t water_content_query_surface(const float *point, float *floor_out);
extern bool water_content_is_ballista_loading(void);

/* Local tracking table ONLY for this content NRO's own exclusive hooks
 * (C1: 15, C2: 12, C3: 24 -> 51 max). */
#define CONTENT_HOOK_CAPACITY 64u
typedef struct {
    uint32_t target;
    uint32_t original;
    uint32_t stub;
} ContentExclusiveHook;

static ContentExclusiveHook content_hooks[CONTENT_HOOK_CAPACITY];
static uint32_t content_hook_count;

void water_content_bind_bridge(const ContentCpuBridge *bridge) {
    if (!bridge) return;
    g_bridge = *bridge;
    g_bridge_bound = true;
}

int32_t water_content_register_shared(uint32_t role, uint32_t layer, GuestFn fn) {
    if (!g_bridge_bound || !g_bridge.register_shared_hook) return -1;
    return g_bridge.register_shared_hook(role, layer, fn);
}

GuestFn water_content_shared_next_tramp(uint32_t role, uint32_t layer) {
    if (!g_bridge_bound || !g_bridge.shared_next_tramp) return NULL;
    return g_bridge.shared_next_tramp(role, layer);
}

void water_content_call_shared_next(uint32_t role, uint32_t layer, Cpu *cpu) {
    if (!g_bridge_bound || !g_bridge.call_shared_next) return;
    g_bridge.call_shared_next(role, layer, cpu);
}

/* Public mhgu-water-api queries replacing direct WaterSwim.o linkage */
int dire_carve_surface(const float *point, float *floor) {
    return (int)water_content_query_surface(point, floor);
}

bool dire_ballista_loading(void) {
    return water_content_is_ballista_loading();
}

/* Transitional guest_runtime symbol shims forwarding to mhgu-water-runtime */
uint32_t mhgu_guest_register(const char *name, GuestFn fn) {
    if (!g_bridge_bound || !g_bridge.alloc_cpu_stub) return 0u;
    return g_bridge.alloc_cpu_stub(name, fn);
}

uint32_t mhgu_guest_get(uint32_t target) {
    if (g_rd32(target) == 0xe51ff004u) return g_rd32(target + 4u);
    return 0u;
}

bool mhgu_guest_set(uint32_t target, uint32_t stub) {
    if (!g_bridge_bound || !target || !stub) return false;
    if (mhgu_guest_get(target) != 0u) return false;
    if (content_hook_count >= CONTENT_HOOK_CAPACITY) return false;
    void *original = NULL;
    ForgeHook installed = forge_hook_create((void *)(uintptr_t)target,
                                            (void *)(uintptr_t)stub, &original);
    if (!original || !installed.trampoline) return false;
    content_hooks[content_hook_count].target = target;
    content_hooks[content_hook_count].original = (uint32_t)(uintptr_t)original;
    content_hooks[content_hook_count].stub = stub;
    content_hook_count++;
    return true;
}

GuestFn mhgu_guest_lookup(uint32_t pc) {
    if (!g_bridge_bound || !g_bridge.guest_lookup) return NULL;
    return g_bridge.guest_lookup(pc);
}

void mhgu_guest_original(Cpu *c, uint32_t target) {
    if (!g_bridge_bound) return;
    for (uint32_t i = 0; i < content_hook_count; i++) {
        if (content_hooks[i].target == target) {
            g_bridge.call_tramp((const void *)(uintptr_t)content_hooks[i].original, c);
            return;
        }
    }
    if (g_bridge.guest_original) {
        g_bridge.guest_original(c, target);
    }
}

void mhgu_guest_rt_dispatch(Cpu *c) {
    if (g_bridge_bound && g_bridge.guest_rt_dispatch) {
        g_bridge.guest_rt_dispatch(c);
    }
}

bool mhgu_guest_room(uint32_t p, bool outer) {
    (void)p;
    (void)outer;
    return true;
}

uint32_t mhgu_guest_alloc(uint32_t n) {
    if (!g_bridge_bound || !g_bridge.guest_alloc) return 0u;
    return g_bridge.guest_alloc(n);
}

/* Minimal freestanding libc subset needed by content C objects */
int abs(int value) { return value < 0 ? -value : value; }

void *memcpy(void *d, const void *s, size_t n) {
    uint8_t *a = d;
    const uint8_t *b = s;
    for (size_t i = 0; i < n; i++) a[i] = b[i];
    return d;
}

void *memset(void *d, int v, size_t n) {
    uint8_t *a = d;
    for (size_t i = 0; i < n; i++) a[i] = (uint8_t)v;
    return d;
}

int memcmp(const void *a, const void *b, size_t n) {
    const uint8_t *x = a, *y = b;
    for (size_t i = 0; i < n; i++)
        if (x[i] != y[i]) return (int)x[i] - (int)y[i];
    return 0;
}

size_t strlen(const char *s) {
    size_t n = 0;
    while (s[n]) n++;
    return n;
}

static void output_char(char *dst, size_t cap, size_t *n, char c) {
    if (*n + 1 < cap) dst[*n] = c;
    ++*n;
}

int vsnprintf(char *dst, size_t cap, const char *fmt, va_list ap) {
    size_t n = 0;
    while (*fmt) {
        if (*fmt != '%') { output_char(dst, cap, &n, *fmt++); continue; }
        fmt++;
        unsigned width = 0;
        char pad = ' ';
        int prec = -1;
        if (*fmt == '0') pad = '0', fmt++;
        while (*fmt >= '0' && *fmt <= '9') width = width * 10 + (unsigned)(*fmt++ - '0');
        if (*fmt == '.') {
            fmt++;
            prec = 0;
            while (*fmt >= '0' && *fmt <= '9') prec = prec * 10 + (int)(*fmt++ - '0');
        }
        while (*fmt == 'l' || *fmt == 'z') fmt++;
        char kind = *fmt++;
        if (kind == 's') {
            const char *s = va_arg(ap, const char *);
            if (!s) s = "(null)";
            while (*s) output_char(dst, cap, &n, *s++);
        } else if (kind == '%') {
            output_char(dst, cap, &n, '%');
        } else if (kind == 'f' || kind == 'g') {
            double dv = va_arg(ap, double);
            if (dv < 0.0) { output_char(dst, cap, &n, '-'); dv = -dv; }
            int p = (prec >= 0 && prec <= 6) ? prec : 3;
            uint32_t scale = 1;
            for (int i = 0; i < p; i++) scale *= 10u;
            uint64_t scaled = (uint64_t)(dv * (double)scale + 0.5);
            uint32_t iv = (uint32_t)(scaled / scale), fv = (uint32_t)(scaled % scale);
            char b[32];
            unsigned k = 0;
            do { b[k++] = "0123456789"[iv % 10u]; iv /= 10u; } while (iv);
            while (k) output_char(dst, cap, &n, b[--k]);
            if (p > 0) {
                output_char(dst, cap, &n, '.');
                for (int i = p - 1; i >= 0; i--) { b[i] = "0123456789"[fv % 10u]; fv /= 10u; }
                for (int i = 0; i < p; i++) output_char(dst, cap, &n, b[i]);
            }
        } else if (kind == 'u' || kind == 'x' || kind == 'X' || kind == 'd' || kind == 'p') {
            uint32_t v = va_arg(ap, uint32_t);
            unsigned base = (kind == 'x' || kind == 'X' || kind == 'p') ? 16u : 10u;
            char b[32];
            unsigned k = 0;
            if (kind == 'd' && (int32_t)v < 0) { output_char(dst, cap, &n, '-'); v = 0u - v; }
            do { b[k++] = "0123456789abcdef"[v % base]; v /= base; } while (v);
            while (width > k) { output_char(dst, cap, &n, pad); width--; }
            while (k) output_char(dst, cap, &n, b[--k]);
        }
    }
    if (cap) dst[n < cap ? n : cap - 1] = 0;
    return (int)n;
}

int snprintf(char *d, size_t n, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int r = vsnprintf(d, n, fmt, ap);
    va_end(ap);
    return r;
}

void mhgu_guest_log(const char *fmt, ...) {
    char text[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(text, sizeof text, fmt, ap);
    va_end(ap);
    if (g_bridge_bound && g_bridge.guest_log) {
        g_bridge.guest_log(text);
    } else {
        forge_log(1, "%s", text);
    }
}

__attribute__((noreturn, visibility("hidden"))) void __aeabi_unwind_cpp_pr0(void) {
    __builtin_trap();
}
