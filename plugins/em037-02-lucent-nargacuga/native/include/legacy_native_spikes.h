/* Missing 3U shell fragments, native GU transport. AI, motion, body attacks,
 * damage and status consumers remain in the existing game handlers.
 * Emission constants are extracted from the original PPC, not clip sampling.
 * GU hit/resource/effect adapters below are the accepted LB029/LB046 code. */
#include "legacy_stdlib.h"
#include "legacy_string.h"
#include "legacy_math.h"
#include "legacy_battle_attack.h"
#include "legacy_hit_resources.h"
#include "legacy_resource_bridge.h"
#include "legacy_source_emissions.h"

enum {LC_CAP=48};
typedef struct LcSpike {
    LucentBattleAttack hit;
    float velocity[3],life;
    uint32_t type,angles[3],live;
    uint32_t attack_id;
    float delay_carry;
} LcSpike;
typedef struct {
    uint32_t owner,record,bones,tick,emitted_tick,draining,fault,busy;
    uint32_t generations[LC_CAP],hts;
    LcSpike spikes[LC_CAP];
    LrResources*resources;LucentHitResources*hitres;
    uint32_t effects_ready;
    uint8_t attack_row[56];
    unsigned char resource_scratch[0x100] __attribute__((aligned(16)));
    unsigned char hit_scratch[0x100] __attribute__((aligned(16)));
} SpikeState;
static SpikeState spike_states[LC_MONSTER_SLOTS];

static SpikeState *lc_find(uint32_t owner) {
    for (unsigned i = 0; i < LC_MONSTER_SLOTS; ++i)
        if (spike_states[i].owner == owner) return &spike_states[i];
    return NULL;
}

extern int lc_effect_active_area(void);
extern void lc_effect_update(const LcSpike *spike, const float position[3], const uint32_t angles[3], int visible);
extern void lc_effect_stop(const LcSpike *spike);

typedef struct LcCapsuleSweep {
    float previous[3], current[3], radius, duration;
    uint16_t power, amount;
    uint32_t status_flags;
} LcCapsuleSweep;
_Static_assert(sizeof(LcCapsuleSweep) == 40, "WorldCapsuleSweep ABI");
extern uint32_t lc_world_attack_spawn(uint32_t owner, uint32_t hts, const uint8_t row[56]);
extern int lc_world_attack_sweep(uint32_t owner, uint32_t id, const LcCapsuleSweep *sweep);
extern int lc_world_attack_contact(uint32_t owner, uint32_t id);
extern void lc_world_attack_cancel(uint32_t owner, uint32_t id);

static void lc_cancel_attack(SpikeState *lc, LcSpike *spike) {
    if (!spike->attack_id) return;
    lc_world_attack_cancel(lc->owner, spike->attack_id);
    spike->attack_id = 0;
}

static GuSegmentHost lc_host(uint32_t scratch){
    GuSegmentHost h={1,MAIN_BASE,scratch,0x100,0,0,fx_cpu_read,fx_cpu_write,fx_cpu_call};return h;
}
static int lc_load(SpikeState *lc){
    if(lc->effects_ready&&lc->hts)return 1;
    /* The manager may not exist in an early callback. Wait without allocating. */
    if(!m_word(MAIN(0x2126a64)))return 0;
    if(!lc->resources){LrHost h={1,MAIN_BASE,(uint32_t)lc->resource_scratch,0,fx_cpu_read,fx_cpu_write,fx_cpu_call};lc->resources=lr_open(&h);}
    if(!lc->hitres){GuSegmentHost h=lc_host((uint32_t)lc->hit_scratch);lc->hitres=ls_hitres_open(&h);}
    if(!lc->resources||!lc->hitres){lc->fault=3;return 0;}
    if (!lc->effects_ready) {
        int ready = lr_poll(lc->resources);
        if (ready < 0) { lc->fault = 4; return 0; }
        lc->effects_ready = ready != 0;
    }
    if(!lc->hts){int r=ls_hitres_poll(lc->hitres);if(r<0){lc->fault=6;return 0;}if(r==1){
        if(!ls_hitres_get(lc->hitres,&lc->hts,lc->attack_row)){lc->fault=7;return 0;}
    }}
    return lc->effects_ready&&lc->hts&&!lc->fault;
}
static void lc_cleanup(SpikeState *lc) {
    if (!lc->draining || lc->busy) return;
    lc->busy = 1;
    for (unsigned i = 0; i < LC_CAP; ++i) {
        LcSpike *spike = &lc->spikes[i];
        lc_cancel_attack(lc, spike);
        if (spike->live) {
            lc_effect_stop(spike);
            spike->live = 0;
        }
    }
    if (lc->hitres) {
        if (!ls_hitres_close(lc->hitres, 0) || !ls_hitres_destroy(lc->hitres)) goto pending;
        lc->hitres = NULL;
        lc->hts = 0;
    }
    if (lc->resources && (!lr_close(lc->resources, 0) || !lr_dispose(lc->resources)))
        goto pending;
    if (!lc->owner) memset(lc, 0, sizeof *lc);
    else { lc->resources = NULL; lc->effects_ready = 0; lc->busy = 0; }
    return;
pending:
    lc->busy = 0;
}

static void lc_spike_forget(uint32_t self) {
    SpikeState *lc = lc_find(self);
    if (!lc) return;
    lc->draining = 1;
    // The SDK cancels contacts while the monster is valid. Deferred cleanup
    // can then release the resource references without reading the actor.
    for (unsigned i = 0; i < LC_CAP; ++i) lc_cancel_attack(lc, &lc->spikes[i]);
    lc->owner = 0;
    // Keep the slot reserved if destruction reentered a native shot update.
    if (lc->busy) return;
    lc_cleanup(lc);
}
static const uint8_t lc_joints[41]={0,1,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,2,3,4,9,5,6,7,8,27,28,29,30,31,32,33,34,35,36,37,38,39,40};
/* Source 027AEBD4: whole-tick steps and a final fractional step, each at
 * 0.5 source time. Life uses the same half-clock; attack windows use full dt. */
static void lc_integrate(LcSpike*p,float dt){
    int whole=(int)dt;float fraction=dt-whole;
    for(int k=0;k<whole;k++)for(int j=0;j<3;j++)p->hit.current[j]=fmaf(p->velocity[j],.5f,p->hit.current[j]);
    if(fraction>0.0001f)for(int j=0;j<3;j++)p->hit.current[j]=fmaf(p->velocity[j],fraction*.5f,p->hit.current[j]);
}
/* Lazily sample the scene once per emission batch or flight update. */
static void lc_present(LcSpike *spike, int *active_area) {
    if (*active_area == -2) *active_area = lc_effect_active_area();
    lc_effect_update(spike, spike->hit.current, spike->angles, *active_area == (int)spike->hit.area);
}
static void lc_birth(SpikeState *lc, const LcEmission*e, int *active_area, float power_scale){
    int slot=-1;for(int i=0;i<LC_CAP;i++)if(!lc->spikes[i].live){slot=i;break;}if(slot<0)return;
    LcSpike*p=lc->spikes+slot;memset(p,0,sizeof *p);
    uint32_t yaw=(m_word(lc->record+0x54)+e->yaw)&65535;
    /* Original wrapper stores node position + world-axis offset*owner scale;
     * the shell initializer computes the same point from the node matrix. */
    const float*matrix=(const float*)(lc->bones+160*lc_joints[e->joint]+0x10);
    float scale=m_float(lc->owner+0x60),node[3],owner[3];
    memcpy(node,matrix+12,12);memcpy(owner,(void*)(lc->record+0x40),12);
    for(int j=0;j<3;j++)p->hit.current[j]=fmaf(e->offset[j],scale,node[j]);
    /* GU scene segment service replaces the source world-query boundary. */
    GuSegmentHost h=lc_host((uint32_t)lc->hit_scratch);GuSegmentQuery q={0};GuSegmentResult result;
    memcpy(q.start,owner,12);memcpy(q.end,p->hit.current,12);q.area=m_byte(lc->owner+0x1054);q.mask=0xffff;q.flags=0x400;
    if(!ls_segment(&h,&q,&result)){lc->fault=9;return;}if(lc->draining||result.object_mask)return;
    p->type=e->type;p->life=200;p->live=1;
    p->hit.object=slot+1;p->hit.generation=++lc->generations[slot];p->hit.tick=lc->tick;
    p->hit.area=q.area;p->hit.mode=1;p->hit.active=1;p->hit.contact=255;p->hit.mask=0xc0002;
    p->hit.radius=100;p->hit.power=(e->type==81?20.f:40.f)*LC_SOURCE_ATTACK_SCALE*power_scale;
    p->hit.amount=30;p->hit.window_start=e->type==81?14:0;p->hit.window_end=100;
    memcpy(p->hit.previous,p->hit.current,12);
    p->angles[0]=e->pitch;p->angles[1]=yaw;
    const float radians=6.2831853071795864769f/65536.f;
    float sy=sinf_gu(yaw*radians),cy=cosf_gu(yaw*radians),sx=sinf_gu(e->pitch*radians),cx=cosf_gu(e->pitch*radians);
    float speed=e->type==81?91.f:130.f;
    p->velocity[0]=(speed*cx)*sy;p->velocity[1]=-speed*sx;p->velocity[2]=(speed*cx)*cy;
    lc_present(p, active_area);
}
static int lc_can_simulate(uint32_t self) {
    uint32_t record=m_word(self+0x1428);
    return record && m_byte(self+0x7420) && (int32_t)m_word(record+0x370)>0;
}
static int lc_same_binding(SpikeState *lc,uint32_t self) {
    return lc->record==m_word(self+0x1428) && m_word(self+0x490)==41 &&
           lc->bones==m_word(self+0x494);
}
static void lc_emit(U self,unsigned kind,unsigned arg,unsigned stage){
    SpikeState *lc = lc_find(self);
    if(!lc||lc->draining||lc->fault||lc->busy||!lc->effects_ready||!lc->hts||lc->emitted_tick==lc->tick||
       !lc_same_binding(lc,self)||!m_scope(lc->owner)||m_byte(lc->record+0x1a1)!=stage||m_float(lc->owner+0x1c)<=0)return;
    unsigned opened=m_byte(lc->record+0x5df3)!=0;if(!opened&&kind<4)return;
    lc->emitted_tick=lc->tick;lc->busy=1;
    // Sample SCN1 only on an actual emission, once per simultaneous volley.
    float fired=-1,power_scale=1.f;int any=0;
    int active_area = -2;
    for(unsigned i=0;i<sizeof lc_emissions/sizeof *lc_emissions;i++){
        const LcEmission*e=lc_emissions+i;if(e->kind!=kind||e->arg!=arg||e->opened!=opened)continue;
        /* Preserve source slam-chain OR: at most one twelve-shot ring. */
        if (lc->draining) break;
        if(kind==3&&any&&fired!=e->threshold)continue;
        if(motionCheck((void*)lc->owner,0,0,e->threshold,0)){
            if(!any)power_scale=lc_challenge_spike_scale(lc->owner);
            lc_birth(lc,e,&active_area,power_scale);
            fired=e->threshold;any=1;
        }
    }
    lc->busy=0;
    lc_cleanup(lc);
}
static void lc_fly(SpikeState *lc, LcSpike*p,float dt,int *active_area){
    p->hit.tick=lc->tick;
    if(p->hit.mode==3){lc_effect_stop(p);p->live=0;return;}
    if(p->hit.mode==2){p->hit.active=0;p->hit.mode=3;lc_effect_stop(p);return;}
    p->life-=dt*.5f;
    if(p->life<0){p->life=10;p->hit.mode=2;return;}
    memcpy(p->hit.previous,p->hit.current,12);
    /* Source 027C3EC8 -> 027AE840 -> 0212F568 refreshes the end window
     * to 100 on EVERY live update; it is not a projectile lifetime. */
    p->hit.window_end=100;
    if(p->hit.contact!=255){p->hit.mode=2;lc_effect_stop(p);return;}
    lc_integrate(p,dt);
    GuSegmentHost h=lc_host((uint32_t)lc->hit_scratch);GuSegmentQuery q={0};GuSegmentResult result;
    memcpy(q.start,p->hit.previous,12);memcpy(q.end,p->hit.current,12);q.area=p->hit.area;q.mask=0xffff;q.flags=0x400;
    if(!ls_segment(&h,&q,&result)){lc->fault=11;return;}
    if(lc->draining)return;
    if(result.object_mask){memcpy(p->hit.current,result.point,12);p->hit.mode=2;lc_effect_stop(p);return;}
    /* Original 0212695C / 02126AC0: retain start-window overshoot in the
     * manager carry. Small overshoots activate on the next update; an
     * overshoot >=2 is consumed immediately. The live end is refreshed above. */
    float hit_dt=dt+p->delay_carry;p->delay_carry=0;
    if(p->hit.window_start>0){
        float remaining=p->hit.window_start-hit_dt;
        p->hit.window_start=fmaxf(0,remaining);p->hit.active=0;
        if(remaining<=0)p->delay_carry=-remaining;
        if(remaining<=-2){hit_dt=p->delay_carry;p->delay_carry=0;p->hit.window_end-=hit_dt;p->hit.active=1;}
    }else {p->hit.window_end-=hit_dt;p->hit.active=1;}
    lc_present(p, active_area);
}
static void lc_queue_attack(SpikeState *lc, LcSpike *spike, uint8_t owner_area) {
    LucentBattleAttack *hit = &spike->hit;
    if (!spike->live || hit->mode >= 2 || !hit->active || hit->window_start > 0 ||
        hit->window_end <= 0 || hit->area != owner_area) {
        lc_cancel_attack(lc, spike);
        return;
    }
    if (!spike->attack_id) {
        uint8_t row[56];
        memcpy(row, lc->attack_row, sizeof row);
        if (spike->type == 81) {
            row[0] = 14;
            row[1] = 0;
            row[4] = 20;
            row[5] = 0;
            row[11] = 20;
        }
        spike->attack_id = lc_world_attack_spawn(lc->owner, lc->hts, row);
        if (!spike->attack_id) return;
    }

    LcCapsuleSweep sweep = {
        .radius = hit->radius,
        .duration = hit->window_end,
        .power = (uint16_t)hit->power,
        .amount = (uint16_t)hit->amount,
        .status_flags = hit->mask,
    };
    memcpy(sweep.previous, hit->previous, sizeof sweep.previous);
    memcpy(sweep.current, hit->current, sizeof sweep.current);
    if (!lc_world_attack_sweep(lc->owner, spike->attack_id, &sweep)) lc_cancel_attack(lc, spike);
}

static void lc_spike_update(uint32_t self){
    for (unsigned i = 0; i < LC_MONSTER_SLOTS; ++i)
        if (!spike_states[i].owner) lc_cleanup(&spike_states[i]);
    SpikeState *lc = lc_find(self);
    if (!m_scope(self) || !lc_can_simulate(self)) {
        if (lc) lc_spike_forget(self);
        return;
    }
    if (lc && !lc_same_binding(lc,self)) {
        lc_spike_forget(self);
        lc=NULL;
    }
    if (!lc) {
        uint32_t bones = m_word(self + 0x494), record = m_word(self + 0x1428);
        if (!bones || !record || m_word(self + 0x490) != 41) return;
        for (unsigned i = 0; i < LC_MONSTER_SLOTS; ++i) {
            if (!spike_states[i].owner && !spike_states[i].draining) {
                lc = &spike_states[i];
                lc->owner = self;
                lc->bones = bones;
                lc->record = record;
                lc->emitted_tick = UINT32_MAX;
                break;
            }
        }
        if (!lc) return;
    }
    if (lc->busy || lc->draining) return;
    if(lc->fault){logf("[Lucent ARM] spike fault %u; native AI continues\n",lc->fault);lc->draining=1;lc_cleanup(lc);return;}
    float dt = m_float(self + 0x1c);
    int advance = isfinite(dt) && dt > 0;
    lc->busy = 1;
    if (advance && (!lc_load(lc) || lc->draining)) {
        lc->busy = 0;
        lc_cleanup(lc);
        return;
    }
    if (advance) lc->tick++;
    uint8_t area = m_byte(self + 0x1054);
    int active_area = -2;
    for (int i = 0; i < LC_CAP; i++) {
        LcSpike *spike = &lc->spikes[i];
        if (!spike->live) continue;
        if (spike->attack_id) {
            // Consume the preceding GU scan before queuing the next segment.
            int contact = lc_world_attack_contact(self, spike->attack_id);
            if (contact >= 0 && contact != 255) spike->hit.contact = (uint32_t)contact;
        }
        if (advance) {
            lc_fly(lc, spike, dt, &active_area);
            if (lc->draining) break;
            lc_queue_attack(lc, spike, area);
        }
    }
    lc->busy = 0;
    lc_cleanup(lc);
}
/* Invoked from the content attack plan before the phase consumes the frame. */
void lc_attack7(U self){
    U record=m_word(self+0x1428);
    if (record && lc_can_simulate(self)) {
        unsigned slot=m_byte(self+0x73e1);
        unsigned stage=m_byte(record+0x1a1), side=cl_lookup(self)->movement.side;
        switch (slot) {
        case 1: lc_emit(self,0,side,1); break;
        case 108: case 250: lc_emit(self,3,0,2); break;
        case 110: lc_emit(self,1,side,1); break;
        case 111: lc_emit(self,2,0,2); break;
        case 112: case 251:
            if (stage==2) lc_emit(self,2,0,2);
            else if (stage==3) lc_emit(self,1,side,3);
            break;
        case 113:
            if (stage==1 || stage==2) lc_emit(self,1,stage==2 ? !side : side,stage);
            break;
        case 115: case 116: lc_emit(self,5,0,2); break;
        case 119: case 120: case 121: case 122:
        case 123: case 124: case 125: case 126:
            lc_emit(self,4,(slot-119)%4,2); break;
        default: break;
        }
    }
}
/* Read-only offline ABI, keyed by the live monster. */
uint32_t lc_spike_snapshot(uint32_t owner, uint32_t *out) {
    SpikeState *lc = lc_find(owner);
    if (!lc) return 0;
    unsigned count = 0;
    for (unsigned i = 0; i < LC_CAP; ++i) count += lc->spikes[i].live != 0;
    out[0] = owner;
    out[1] = lc->tick;
    out[2] = lc->fault;
    out[3] = lc->draining;
    out[4] = count;
    return count;
}
