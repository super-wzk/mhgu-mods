#pragma once
/* Host wall-clock timing. No guest reads, allocations or per-frame disk I/O.
 * Used only inside electrical mouth-shell updates / existing FX observers.
 * Includes time descheduled or blocked within the call, not GPU execution. */
typedef struct { uint64_t total,maximum; unsigned count; } WaterCost;
static inline uint64_t water_cost_now(void) {
    LARGE_INTEGER q;QueryPerformanceCounter(&q);return (uint64_t)q.QuadPart;
}
static inline double water_cost_ms(uint64_t ticks) {
    LARGE_INTEGER f;QueryPerformanceFrequency(&f);
    return (double)ticks*1000.0/(double)f.QuadPart;
}
static inline void water_cost_add(WaterCost *cost,uint64_t ticks) {
    cost->total+=ticks;cost->count++;
    if(ticks>cost->maximum)cost->maximum=ticks;
}
