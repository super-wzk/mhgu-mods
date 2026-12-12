#ifndef SHEN_BODY_ATTACK_RUNTIME_H
#define SHEN_BODY_ATTACK_RUNTIME_H
#include "fu_body_attack.h"
void shen_foot_sample(unsigned base, void *owner, unsigned update, unsigned clip,
                      const ShenBodyAttackClock *clock);
void shen_foot_release(void *owner, unsigned reason);
void shen_foot_result(void *attack, unsigned flags, void *target);
#endif
