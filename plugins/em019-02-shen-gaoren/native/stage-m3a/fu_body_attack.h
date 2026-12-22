#ifndef SHEN_FU_BODY_ATTACK_H
#define SHEN_FU_BODY_ATTACK_H
/* Source clock values; no video-frame or seconds conversion. */
typedef struct {
    float current, increment, loop_start, end;
    unsigned flags, blocked, same_area;
} ShenBodyAttackClock;
typedef struct { unsigned clip, id; float tick; } ShenBodyAttackEvent;
typedef struct { unsigned phase, delay, remaining, frozen; } ShenBodyAttackWindow;
unsigned shen_fu_body_attack_events(unsigned clip, const ShenBodyAttackClock *,
                                    unsigned *ids, unsigned capacity);
/* All 25 inspected body records have next-record byte19=0 and auxiliary
 * counters21/22=0. The caller handles action-change/lifecycle cancellation. */
void shen_fu_body_attack_window(ShenBodyAttackWindow *);
unsigned shen_quake_at(unsigned clip,float current,float increment,float loop,float end,unsigned flags);
#endif
