/* jhen_emc_vm.h: Verbatim MH3U v96 em_cmd00 (0x025C54A4) bytecode interpreter.
 * Executes the exact 23 scripts from em025.arc (jhen_3u_emc_gen.h) without
 * synthetic choreography or guessed transitions.
 */
#pragma once
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "jhen_3u_emc_gen.h"
#include "jhen_3u_tables_gen.h"

typedef struct {float value,frame,incoming,outgoing;} DhKey;
#include "dahren_tables.h"
#include "dahren_phase_reference.h"

typedef struct JhenEmcFrame {
    uint8_t script_idx;
    uint16_t pc;
} JhenEmcFrame;

typedef struct JhenEmcVm {
    uint8_t script_idx;          /* active index into jhen_3u_emc_scripts */
    uint16_t pc;                 /* token index within active script */
    uint8_t progress[4];         /* record+0xB15..0xB18 (op 90 / op 91) */
    uint8_t call_depth;
    JhenEmcFrame call_stack[4];
    float target_pos[3];
    uint16_t target_yaw_u16;
    uint8_t target_mappos_idx;
    bool target_is_yaw;
    bool target_is_hunter;
    uint8_t area_transition_req; /* set by op 3 [1, area] (e.g. 2 = Stage 2) */
    bool area_commit_armed;     /* record+B4F; consumed by 025ADDB0 near the GMV target */
    uint32_t rng_state;          /* deterministic LCG for op 2 weighted random */
    uint32_t steps_executed;
    bool dahren;
    bool route_1_to_2, group2_arrived;
    uint8_t group2_visits;
    int16_t query_6e;
    bool initialized;
} JhenEmcVm;

typedef struct JhenEmcEnv {
    uint8_t stage_id;            /* 6 = m06 Great Desert */
    uint8_t area;                /* 1 = Dragonship, 2 = Final Showdown */
    uint8_t species;             /* source record+3; op70 is equality, NOT quest time */
    uint8_t quest_rank;          /* source quest manager rank, op106 */
    uint8_t hp_percent;          /* 0..100 */
    float pos[3];
    float hunter_pos[3];
    bool hunter_in_sand_rescue;
    uint32_t (*species_query)(void *ctx, uint32_t query_id);
    void *ctx;
} JhenEmcEnv;

typedef struct JhenEmcAction {
    bool valid;
    uint8_t cat;
    uint8_t id;
} JhenEmcAction;

static inline uint8_t jhen_emc_find_script(uint8_t group, uint8_t slot) {
    for (uint8_t i = 0u; i < JHEN_3U_EMC_SCRIPT_COUNT; ++i) {
        if (jhen_3u_emc_scripts[i].group == group && jhen_3u_emc_scripts[i].slot == slot) {
            return i;
        }
    }
    return 0xFFu;
}

static inline uint8_t jhen_script(const JhenEmcVm *vm, uint8_t group, uint8_t slot) {
    if (!vm->dahren) return jhen_emc_find_script(group,slot);
    for (unsigned i=0;i<sizeof(dahren_scripts)/sizeof(*dahren_scripts);++i)
        if (dahren_scripts[i].group==group && dahren_scripts[i].slot==slot) return i;
    return 0xffu;
}

static inline uint32_t jhen_emc_rng_pct(JhenEmcVm *vm) {
    vm->rng_state = vm->rng_state * 1664525u + 1013904223u;
    return (vm->rng_state >> 16) % 100u;
}

static inline void jhen_emc_vm_init(JhenEmcVm *vm, uint8_t group, uint8_t slot, uint8_t start_progress, uint32_t seed) {
    memset(vm, 0, sizeof(*vm));
    uint8_t idx = jhen_emc_find_script(group, slot);
    vm->script_idx = (idx != 0xFFu) ? idx : 0u;
    vm->pc = 0u;
    vm->progress[0] = start_progress;
    vm->rng_state = seed ? seed : 0x5A17C3E9u;
    vm->initialized = true;
}

/* Skip from current position (inside an op's block at depth 0) to right AFTER its matching (op, a0==255). */
static inline uint16_t jhen_emc_skip_to_end(const JhenEmcToken *toks, uint16_t count, uint16_t pc, uint8_t op) {
    int depth = 0;
    while (pc < count) {
        const JhenEmcToken *t = &toks[pc++];
        if (t->op == op) {
            if (t->a0 == 0u) {
                depth++;
            } else if (t->a0 == 255u) {
                if (depth == 0) return pc;
                depth--;
            }
        }
    }
    return count;
}

/* Skip from right after an op's header (a0==0) to the matching branch body, or right after (a0==255).
 * mode: 0 = exact equality (a1 == val)
 *       1 = threshold less-or-equal (val <= a1)
 *       2 = threshold greater-or-equal (val >= a1)
 *       3 = cumulative weight random (val < sum(a1))
 *       4 = boolean (if val!=0 enter immediately, else jump to a0==2 or a0==255)
 */
static inline uint16_t jhen_emc_select_branch(const JhenEmcToken *toks, uint16_t count, uint16_t pc,
                                              uint8_t op, int32_t val, int mode) {
    if (mode == 4) {
        if (val != 0) return pc;
        int depth = 0;
        while (pc < count) {
            const JhenEmcToken *t = &toks[pc++];
            if (t->op == op) {
                if (t->a0 == 0u) depth++;
                else if (t->a0 == 255u) {
                    if (depth == 0) return pc;
                    depth--;
                } else if (t->a0 == 2u && depth == 0) {
                    return pc;
                }
            }
        }
        return count;
    }

    int depth = 0;
    int32_t weight_acc = 0;
    while (pc < count) {
        const JhenEmcToken *t = &toks[pc++];
        if (t->op != op) continue;
        if (t->a0 == 0u) {
            depth++;
        } else if (t->a0 == 255u) {
            if (depth == 0) return pc;
            depth--;
        } else if (depth == 0) {
            if (t->a0 == 1u) {
                bool match = false;
                if (mode == 0) match = (val == (int32_t)t->a1);
                else if (mode == 1) match = (val <= (int32_t)t->a1);
                else if (mode == 2) match = (val >= (int32_t)t->a1);
                else if (mode == 3) {
                    weight_acc += (int32_t)t->a1;
                    match = (val < weight_acc);
                }
                if (match) return pc;
            } else if (t->a0 == 2u) {
                /* Default / else branch */
                return pc;
            }
        }
    }
    return count;
}

static inline float jhen_emc_eval_curve(const Jhen3uCurveKey *keys, float frame) {
    if (frame <= keys[0].frame) return keys[0].value;
    for (int i = 0; i < 63; ++i) {
        if (keys[i + 1].frame < 0.0f) return keys[i].value;
        if (frame <= keys[i + 1].frame) {
            float f0 = keys[i].frame, f1 = keys[i + 1].frame;
            float t = (f1 > f0) ? ((frame - f0) / (f1 - f0)) : 0.0f;
            return keys[i].value + (keys[i + 1].value - keys[i].value) * t;
        }
    }
    return 0.0f;
}

/* Advance until an action. op3 only selects a destination; op6 runs Group2. */
static inline JhenEmcAction jhen_emc_vm_next(JhenEmcVm *vm, const JhenEmcEnv *env) {
    JhenEmcAction out;
    memset(&out, 0, sizeof(out));
    if (!vm->initialized) {
        jhen_emc_vm_init(vm, 0u, 1u, 0u, 0x5A17C3E9u);
    }

    for (int guard = 0; guard < 1024; ++guard) {
        if (vm->script_idx >= (vm->dahren ? sizeof(dahren_scripts)/sizeof(*dahren_scripts) : JHEN_3U_EMC_SCRIPT_COUNT)) return out;
        const JhenEmcScriptDesc *sc = (vm->dahren ? dahren_scripts : jhen_3u_emc_scripts)+vm->script_idx;
        const JhenEmcToken *toks = (vm->dahren ? dahren_tokens : jhen_3u_emc_tokens)+sc->offset;

        if (vm->pc >= sc->count) {
            if (vm->call_depth > 0u) {
                vm->call_depth--;
                vm->script_idx = vm->call_stack[vm->call_depth].script_idx;
                vm->pc = vm->call_stack[vm->call_depth].pc;
                continue;
            }
            vm->pc = 0u;
            continue;
        }

        const JhenEmcToken t = toks[vm->pc++];
        vm->steps_executed++;

        switch (t.op) {
        case 0u: /* Execute action (cat, id) */
            /* 833590 leaves low rank 7/28 at 82EC28 (BX LR). Consume
             * just that instruction and return through its EMC labels. */
            if (vm->dahren && t.a0==7 && t.a1==28 && env->quest_rank<5) break;
            out.valid = true;
            out.cat = t.a0;
            out.id = t.a1;
            /* 4U 833590 changes only the concrete request, never bytecode. */
            if (vm->dahren && out.cat==7 && env->quest_rank>=5 &&
                (out.id==26 || out.id==28)) out.id+=3;
            return out;

        case 1u: /* Target select */
            if (t.a0 == 5u && t.a1 == 8u) {
                vm->target_is_yaw = false;
                vm->target_is_hunter = false;
                vm->target_mappos_idx = t.a2;
                if (vm->dahren) {
                    const float *xyz = env->area==1 && t.a2<67 ? dahren_a1[t.a2] :
                        env->area==2 && t.a2<4 ? dahren_a2[t.a2] : NULL;
                    if (!xyz) return out;
                    memcpy(vm->target_pos,xyz,sizeof(vm->target_pos));
                } else if (env->area == 1u && t.a2 < (sizeof(jhen_mappos_a1) / sizeof(jhen_mappos_a1[0]))) {
                    vm->target_pos[0] = jhen_mappos_a1[t.a2][0];
                    vm->target_pos[1] = jhen_mappos_a1[t.a2][1];
                    vm->target_pos[2] = jhen_mappos_a1[t.a2][2];
                } else if (env->area == 2u && t.a2 < (sizeof(jhen_mappos_a2) / sizeof(jhen_mappos_a2[0]))) {
                    vm->target_pos[0] = jhen_mappos_a2[t.a2][0];
                    vm->target_pos[1] = jhen_mappos_a2[t.a2][1];
                    vm->target_pos[2] = jhen_mappos_a2[t.a2][2];
                }
            } else if (t.a0 == 5u && t.a1 == 11u) {
                vm->target_is_yaw = true;
                vm->target_is_hunter = false;
                vm->target_yaw_u16 = (uint16_t)((uint32_t)t.a2 << 8);
            } else {
                vm->target_is_yaw = false;
                vm->target_is_hunter = true;
                vm->target_pos[0] = env->hunter_pos[0];
                vm->target_pos[1] = env->hunter_pos[1];
                vm->target_pos[2] = env->hunter_pos[2];
            }
            break;

        case 2u: /* Weighted random switch */
            if (t.a0 == 0u) {
                int32_t roll = (int32_t)jhen_emc_rng_pct(vm);
                vm->pc = jhen_emc_select_branch(toks, sc->count, vm->pc, 2u, roll, 3);
            } else if (t.a0 == 1u || t.a0 == 2u) {
                vm->pc = jhen_emc_skip_to_end(toks, sc->count, vm->pc, 2u);
            }
            break;

        case 3u: /* 025C0890: select BAC/BAB, without committing the area */
            if (t.a0 == 1u || t.a0 == 2u) {
                vm->area_transition_req = t.a1;
            }
            break;

        case 6u: /* 025C0CC8 -> 025BF850: execute GMV Group2/slot0 */
            if (env->area != 1u || vm->area_transition_req != 2u) return out;
            vm->script_idx = jhen_script(vm,2u,0u);
            if (vm->dahren) vm->route_1_to_2=vm->script_idx!=0xff;
            vm->call_depth = 0u;
            vm->pc = 0u;
            /* em_gmv00 stage6/area1->2, entry0: source mappos[0].
             * 020849A0 -> 025A2CBC case8. Source reach radius is 500. */
            memcpy(vm->target_pos, vm->dahren ? dahren_a1[0] : jhen_mappos_a1[0], sizeof(vm->target_pos));
            vm->target_is_yaw = vm->target_is_hunter = false;
            vm->target_mappos_idx = 0u;
            break;

        case 7u: /* Area switch */
            if (t.a0 == 0u) {
                vm->pc = jhen_emc_select_branch(toks, sc->count, vm->pc, 7u, (int32_t)env->area, 0);
            } else if (t.a0 == 1u || t.a0 == 2u) {
                vm->pc = jhen_emc_skip_to_end(toks, sc->count, vm->pc, 7u);
            }
            break;

        case 17u: /* Has valid target */
            if (t.a0 == 0u) {
                vm->pc = jhen_emc_select_branch(toks, sc->count, vm->pc, 17u, 1, 4);
            } else if (t.a0 == 2u) {
                vm->pc = jhen_emc_skip_to_end(toks, sc->count, vm->pc, 17u);
            }
            break;

        case 20u: /* Call Group 1 subroutine */
            if (vm->call_depth < 4u) {
                uint8_t sub = jhen_script(vm,1u,t.a0);
                if (sub != 0xFFu) {
                    vm->call_stack[vm->call_depth].script_idx = vm->script_idx;
                    vm->call_stack[vm->call_depth].pc = vm->pc;
                    vm->call_depth++;
                    vm->script_idx = sub;
                    vm->pc = 0u;
                }
            }
            break;

        case 22u: /* Horizontal distance to target <= a1 * 100.0f */
            if (t.a0 == 0u) {
                float dx = vm->target_pos[0] - env->pos[0];
                float dz = vm->target_pos[2] - env->pos[2];
                float dist = sqrtf(dx * dx + dz * dz);
                /* Round up to meters so dist<=a1*100 matches exact 0x025C02D4 float compare */
                int32_t meters = (int32_t)ceilf(dist / 100.0f);
                vm->pc = jhen_emc_select_branch(toks, sc->count, vm->pc, 22u, meters, 1);
            } else if (t.a0 == 1u || t.a0 == 2u) {
                vm->pc = jhen_emc_skip_to_end(toks, sc->count, vm->pc, 22u);
            }
            break;

        case 32u: /* 025C1B04: Group 0 call with a return cursor. */
            {
                uint8_t next = jhen_script(vm,0u,t.a0);
                if (next != 0xFFu && vm->call_depth < 4u) {
                    vm->call_stack[vm->call_depth++] = (JhenEmcFrame){vm->script_idx, vm->pc};
                    vm->script_idx = next;
                    vm->pc = 0u;
                }
            }
            break;

        case 42u: /* Stage ID switch */
            if (t.a0 == 0u) {
                vm->pc = jhen_emc_select_branch(toks, sc->count, vm->pc, 42u, (int32_t)env->stage_id, 0);
            } else if (t.a0 == 1u || t.a0 == 2u) {
                vm->pc = jhen_emc_skip_to_end(toks, sc->count, vm->pc, 42u);
            }
            break;

        case 70u: /* 025C341C -> 025C02D4 mode0: species equality */
            if (t.a0 == 0u) {
                vm->pc = jhen_emc_select_branch(toks, sc->count, vm->pc, 70u, (int32_t)env->species, 0);
            } else if (t.a0 == 1u || t.a0 == 2u) {
                vm->pc = jhen_emc_skip_to_end(toks, sc->count, vm->pc, 70u);
            }
            break;

        case 75u: /* JP96 025C34D0 case 6 -> 028A276C checks the target rescue action. */
            if (t.a0 == 0u) {
                int32_t cond = (t.a1 == 6u) ? (vm->target_is_hunter && env->hunter_in_sand_rescue ? 1 : 0) : 0;
                vm->pc = jhen_emc_select_branch(toks, sc->count, vm->pc, 75u, cond, 4);
            } else if (t.a0 == 2u) {
                vm->pc = jhen_emc_skip_to_end(toks, sc->count, vm->pc, 75u);
            }
            break;

        case 90u: /* Set progress byte record+0xB15+a0 = a1 */
            if (t.a0 < 4u) vm->progress[t.a0] = t.a1;
            break;

        case 91u: /* Switch on progress byte record+0xB15+a1 */
            if (t.a0 == 0u) {
                uint8_t idx = (t.a1 < 4u) ? t.a1 : 0u;
                vm->pc = jhen_emc_select_branch(toks, sc->count, vm->pc, 91u, (int32_t)vm->progress[idx], 0);
            } else if (t.a0 == 1u || t.a0 == 2u) {
                vm->pc = jhen_emc_skip_to_end(toks, sc->count, vm->pc, 91u);
            }
            break;

        case 93u: /* Set flag +0xB4F = 1 */
            vm->area_commit_armed = true;
            break;

        case 95u: /* HP percent <= a1 */
            if (t.a0 == 0u) {
                vm->pc = jhen_emc_select_branch(toks, sc->count, vm->pc, 95u, (int32_t)env->hp_percent, 1);
            } else if (t.a0 == 1u || t.a0 == 2u) {
                vm->pc = jhen_emc_skip_to_end(toks, sc->count, vm->pc, 95u);
            }
            break;

        case 106u: /* 025C5044 compares the quest rank at manager+4286. */
            if (t.a0 == 0u) {
                vm->pc = jhen_emc_select_branch(toks, sc->count, vm->pc, 106u, env->quest_rank, 0);
            } else if (t.a0 == 1u || t.a0 == 2u) {
                vm->pc = jhen_emc_skip_to_end(toks, sc->count, vm->pc, 106u);
            }
            break;

        case 110u: /* 4U 952F30, W+B92 */
            if (t.a0==0) vm->pc=jhen_emc_select_branch(toks,sc->count,vm->pc,110u,vm->query_6e==16,4);
            else if (t.a0==2) vm->pc=jhen_emc_skip_to_end(toks,sc->count,vm->pc,110u);
            break;

        case 111u: /* Species query 0x024B8164(a1) */
            if (t.a0 == 0u) {
                int32_t q = env->species_query ? (int32_t)env->species_query(env->ctx, (uint32_t)t.a1) : 0;
                vm->pc = jhen_emc_select_branch(toks, sc->count, vm->pc, 111u, q, 0);
                /* 92BD74: entering an empty 111 label encounters the next
                 * label as a branch end. In particular Q9=1/3 must not prep. */
            } else if (t.a0 == 1u || t.a0 == 2u) {
                vm->pc = jhen_emc_skip_to_end(toks, sc->count, vm->pc, 111u);
            }
            break;

        case 255u: /* End of script / return from subroutine */
            if (vm->dahren && sc->group==2 && !vm->call_depth && vm->route_1_to_2 &&
                !vm->target_is_yaw && !vm->target_is_hunter && vm->target_mappos_idx==0) {
                float dist=hypotf(env->pos[0]-vm->target_pos[0],env->pos[2]-vm->target_pos[2]);
                if (dahren_group2_end_step0(++vm->group2_visits,dist,500.f)) {
                    vm->group2_arrived=true;
                    return out;
                }
            }
            if (vm->call_depth > 0u) {
                vm->call_depth--;
                vm->script_idx = vm->call_stack[vm->call_depth].script_idx;
                vm->pc = vm->call_stack[vm->call_depth].pc;
            } else {
                vm->pc = 0u;
            }
            break;

        default:
            break;
        }
    }
    return out;
}
