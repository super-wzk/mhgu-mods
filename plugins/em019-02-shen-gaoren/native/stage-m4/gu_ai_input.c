/* GU player inputs -> FU contribution mirror/decay -> opcode53 selection.
 * Only confirmed direct/parent player damage paths are admitted by caller.
 * Amount uses the existing GU effective-part unit1 adaptation, NOT FU S1.
 * Ordinary category1 parameters apply provisionally; unknown skills/status
 * remain visible in unresolved. Profile0 source sensor/near-mask is connected;
 * GU terrain-only keep adapter is connected, with explicit unresolved flags;
 * FU dynamic blockers, alert accumulation, profile switching, special points and
 * the complete original outer scheduler remain incomplete. Normal refresh gate
 * is connected; its remaining delay writers and interrupt arbitration are not.
 * Update cadence is one accepted GU controller logic step, not claimed FU Hz.
 */
#include "gu_ai_input.h"
#include "../stage-m2/gu_hunter_input.h"
#include "../behavior-core/fu_hunter_keep.c"
#include "../behavior-core/fu_hunter_sensor.c"
#include "../behavior-core/fu_hunter_select.c"
#include "../behavior-core/fu_hunter_refresh.c"
#define AI_READ(t,p,o) (*(const t volatile *)((const unsigned char *)(p)+(o)))
ShenAiInputs shen_m4_ai_inputs={.version=5,.selected=255};
/* Private reproducible stream1 seed. FU's global stream also has consumers
 * outside this monster, so this is intentionally not labelled FU quest RNG. */
volatile unsigned shen_ai_debug_seed=1;
void shen_ai_reset(unsigned owner) {
    for(unsigned i=0;i<sizeof(shen_m4_ai_inputs);i++)
        ((volatile unsigned char *)&shen_m4_ai_inputs)[i]=0;
    ShenAiInputs *s=&shen_m4_ai_inputs;
    s->version=5;s->owner=owner;s->selected=255;s->unresolved=31;
    /* Species55 initialization09D1B090..A4, AFTER the common zero init.
     * Not inferred from a GU host category or a kind2 map target. Clear on
     * destruction; native death runs outside this alive-owner adapter.
     * Further original mode writers must be connected explicitly. */
    s->awareness_mode=owner?1u:0u;
    /* bit0 FU/GU filter parity;1 dynamic blocker registry;2 crouch pose;
     * 3 status111C;4 suppression4B6/world flags;5 complete source cadence. */
    s->sight_unresolved=63;
    /* Player category/skill15, suppression4C1, admission523/52D and interrupt
     * consumer are not yet mapped completely. Never treat them as zero. */
    s->alert_unresolved=31;
    s->rng_seed=s->rng_state=shen_ai_debug_seed&65535u;
}
static unsigned ai_stage(unsigned area) {
    return area==1?14:area==2?30:area==3?28:area==4?11:area==5?12:65535;
}
static void ai_forget(ShenAiInputs *s,unsigned i) {
    s->ledger[i]=s->mirror[i]=0;s->priority[i]=s->timer[i]=0;
    s->mask&=~(1u<<i);s->near_mask&=~(1u<<i);
    s->terrain_keep_mask&=~(1u<<i);s->sight_blocked_mask&=~(1u<<i);
    s->sight_unavailable_mask&=~(1u<<i);s->sight_requests[i]=0;
    s->sensor_xz[i]=0;s->sensor_yaw[i]=s->sensor_sector[i]=0;
    s->sensor_category[i]=s->sensor_alert_request[i]=-1;
    s->alert[i]=0;
    s->alert_deferred_mask&=~(1u<<i);s->alert_suppressed_mask&=~(1u<<i);
}
void shen_ai_contact(unsigned owner,unsigned slot,unsigned object,int amount) {
    ShenAiInputs *s=&shen_m4_ai_inputs;
    if(s->owner!=owner || slot>=4 || !object)return;
    /* GU registry slots can be replaced. Never credit the replacement with
     * a predecessor's pending amount, priority or candidate bit. */
    if(s->player_object[slot] && s->player_object[slot]!=object) {
        ai_forget(s,slot);
    }
    s->player_object[slot]=object;
    FuHunterContributionHit hit={slot,0,slot,amount};
    shen_hunter_contribution_hit(s->ledger,&hit);s->admitted++;
}
static void ai_sense(ShenAiInputs *s,void *obj) {
    /* Original initialization09AC7478/74B0 profile0: species55+60/+7C/+A0,
     * sectors09BCF290, notice09BC84C0, ordinary categories3..6.
     * Near sensing itself has no world-ray call; do not label it visibility.
     * Skills and target-point alternatives remain unresolved, as before. */
    const unsigned short sectors[4]={10012,24576,30948,32768};
    const float bands[4]={450,1000,2700,5000};
    const int increments[4]={10,10,5,5};
    const void *record=AI_READ(void *,obj,0x1428);
    unsigned yaw=record?AI_READ(unsigned,record,0x54)&65535u:0;
    s->sensor_updates++;
    for(unsigned i=0;i<4;i++) {
        const GuHunterInput *h=&shen_m2_hunters.hunters[i];
        FuHunterSensorInput in={0};
        in.present=(h->valid&3u)==3u;
        in.flags=(h->valid&12u)==12u;
        in.excluded=!(h->valid&HUNTER_FINITE);
        in.player_stage=h->fu_stage;in.entity_stage=s->stage;in.slot=i;
        in.yaw=yaw;in.sense_range=5000;in.distance3d=h->distance3d;
        in.table_timer=1800;
        for(unsigned k=0;k<4;k++) {
            in.sectors[k]=sectors[k];in.bands[k]=bands[k];
            in.notice_range[k]=300;in.increments[k]=increments[k];in.caps[k]=30000;
        }
        in.notice_range[4]=200;
        if(record && (h->valid&HUNTER_FINITE)) {
            float dx=h->xyz[0]-AI_READ(float,record,0x40);
            float dz=h->xyz[2]-AI_READ(float,record,0x48);
            float squared=dx*dx+dz*dz;
            __asm__("vsqrt.f32 %0,%1":"=t"(in.distance_xz):"t"(squared));
            in.target_yaw=shen_ai_target_yaw(dx,dz,yaw);
        }
        FuHunterSensorState out={0};out.mask=s->mask;out.near_mask=s->near_mask;
        out.priority=s->priority[i];out.timer=s->timer[i];out.alert=s->alert[i];
        out.distance_xz=s->sensor_xz[i];out.target_yaw=s->sensor_yaw[i];
        out.sector=s->sensor_sector[i];
        shen_hunter_sensor_slot(&out,&in);
        s->mask=out.mask;s->near_mask=out.near_mask;
        s->priority[i]=out.priority;s->timer[i]=out.timer;
        s->sensor_xz[i]=out.distance_xz;s->sensor_yaw[i]=out.target_yaw;
        s->sensor_sector[i]=out.sector;s->sensor_category[i]=out.category;
        s->alert[i]=out.alert;
        /* Service request only:09ACD0F8/09ACCB18 not substituted by a
         * guessed alert accumulator or immediate alert-acquisition result. */
        s->sensor_alert_request[i]=out.alert_request;
    }
}
static void ai_alert_requests(ShenAiInputs *s,unsigned awareness_mode) {
    s->alert_deferred_mask=s->alert_suppressed_mask=0;
    for(unsigned i=0;i<4;i++) {
        if(s->sensor_alert_request[i]<0)continue;
        /* Original4B9 check precedes category/skill services. Navigation506
         * (map2, exit9, etc.) is NOT this byte. Species55 starts in mode1. */
        if((unsigned char)awareness_mode) {s->alert_suppressed_mask|=1u<<i;continue;}
        /* No fabricated GU category2, missing skill or zero4C1. The compared
         * source alert core is not yet linked to the live GU services.
         * Persisted sensor resets already apply to the accumulator. */
        s->alert_deferred_mask|=1u<<i;
    }
}
static void ai_terrain_keep(ShenAiInputs *s,unsigned base,void *obj,unsigned awareness_mode) {
    /* Operational GU adaptation, NOT confirmed FU full line-of-sight:
     * use current GU ground/wall mask48, query flags400 and standing target
     * height170. FU ray filters100/4100, dynamic spheres09AD41E8, crouch50,
     * status111C and outer4B6/world conditions remain sight_unresolved.
     * No dynamic blocker answer has been verified: constraint_result0 here
     * explicitly defines the terrain-only adapter, not absence in original FU.
     * This does not modify movement, collision resources, HP or engine actions. */
    const void *record=AI_READ(void *,obj,0x1428);
    FuHunterKeepInput in={0};FuHunterKeepState next={0};FuHunterKeepOutput plan;
    in.stage=s->stage;in.yaw=record?AI_READ(unsigned,record,0x54)&65535u:0;
    in.half_angle=5461;in.max_xz=5000;in.max_above=1000;in.max_below=1200;
    in.entity_y=record?AI_READ(float,record,0x44):0;
    in.suppress_acquisition=awareness_mode;in.acquisition=(FuPriorityParameter){10000,30000};
    in.table_timer=1800;next.mask=s->mask;next.keep_mask=s->terrain_keep_mask;
    s->sight_blocked_mask=s->sight_unavailable_mask=0;
    for(unsigned i=0;i<4;i++) {
        const GuHunterInput *h=&shen_m2_hunters.hunters[i];
        FuHunterKeepPlayer *p=&in.players[i];
        p->present=(h->valid&3u)==3u;p->flags=(h->valid&28u)==28u;
        p->stage=h->fu_stage;p->target_y=h->xyz[1];
        p->distance_xz=s->sensor_xz[i];p->target_yaw=s->sensor_yaw[i];
        /* First pass asks the unchanged source core which rays it needs.
         * No world calls for absent/inactive/other-area/out-of-cone players. */
        p->ray_result=1;next.priority[i]=s->priority[i];next.timer[i]=s->timer[i];
    }
    shen_hunter_keep(&next,&in,&plan);
    for(unsigned i=0;i<4;i++) {
        s->sight_requests[i]=plan.requests[i];
        if(!(plan.requests[i]&2))continue;
        const void *manager=AI_READ(void *,base+0x21270e0,0);
        if(!record || !manager) {
            s->sight_unavailable_mask|=1u<<i;in.players[i].flags=0;continue;
        }
        const GuHunterInput *h=&shen_m2_hunters.hunters[i];
        float start[4] __attribute__((aligned(16)))={
            AI_READ(float,record,0x40),in.entity_y+100,AI_READ(float,record,0x48),0};
        float end[4] __attribute__((aligned(16)))={h->xyz[0],plan.ray_target_y[i],h->xyz[2],0};
        typedef unsigned (*Segment)(const void *,const float *,const float *,unsigned,
                                    void *,void *,unsigned,unsigned);
        unsigned blocked=((Segment)(base+0x1838fc))(manager,start,end,shen_m2_hunters.area,0,0,48,0x400)!=0;
        s->sight_queries++;if(blocked)s->sight_blocked_mask|=1u<<i;
        in.players[i].ray_result=blocked;
    }
    /* Restore the pre-query keep bits: a clear ray must not turn continuing
     * retention into another category0 acquisition on every update. */
    next.mask=s->mask;next.keep_mask=s->terrain_keep_mask;
    for(unsigned i=0;i<4;i++){next.priority[i]=s->priority[i];next.timer[i]=s->timer[i];}
    shen_hunter_keep(&next,&in,&plan);
    s->mask=next.mask;s->terrain_keep_mask=next.keep_mask;
    for(unsigned i=0;i<4;i++) {
        s->priority[i]=next.priority[i];s->timer[i]=next.timer[i];
    }
}
void shen_ai_update(unsigned base,void *obj,unsigned navigation_kind,unsigned source_action) {
    ShenAiInputs *s=&shen_m4_ai_inputs;
    if(s->owner!=(unsigned)obj)return;
    s->navigation_kind=navigation_kind&65535u;
    shen_m2_hunters_sample(base,obj);s->updates++;
    s->stage=ai_stage(shen_m2_hunters.area);
    for(unsigned i=0;i<4;i++) {
        const GuHunterInput *h=&shen_m2_hunters.hunters[i];
        if(h->object && s->player_object[i] && h->object!=s->player_object[i])ai_forget(s,i);
        if(h->object)s->player_object[i]=h->object;
    }
    s->source_main=source_action&255u;
    FuHunterRefresh refresh={s->source_main,s->awareness_mode,s->refresh_delay};
    FuHunterRefreshOutput gate;shen_hunter_refresh_entry(&refresh,&gate);
    s->refresh_delay=refresh.delay4b4;s->refresh_query=gate.query_called;
    /* FU09AC5D98 skip bypasses sensor, keep AND6038 expiry, but not the
     * later676C mirror/6774 decay. GU cadence is still one accepted owner step. */
    if(gate.refresh) {
        s->refreshes++;ai_sense(s,obj);ai_alert_requests(s,s->awareness_mode);
        ai_terrain_keep(s,base,obj,s->awareness_mode);
        FuHunterExpiry expiry={0};expiry.mask=s->mask;expiry.table_timer=1800;
        expiry.keep_mask=s->terrain_keep_mask;
        for(unsigned i=0;i<4;i++)expiry.timer[i]=s->timer[i];
        shen_hunter_expire(&expiry);s->mask=expiry.mask;
        for(unsigned i=0;i<4;i++)s->timer[i]=expiry.timer[i];
    } else s->refresh_skips++;
    FuHunterContributions c={0};c.stage=s->stage;c.mask=s->mask;c.table_timer=1800;
    for(unsigned i=0;i<4;i++) {
        const GuHunterInput *h=&shen_m2_hunters.hunters[i];
        unsigned present=(h->valid&(HUNTER_PRESENT|HUNTER_CLASS))==(HUNTER_PRESENT|HUNTER_CLASS);
        unsigned active=(h->valid&(HUNTER_ACTIVE|HUNTER_TARGETABLE))==(HUNTER_ACTIVE|HUNTER_TARGETABLE);
        /* GU active/targetable is an engine adaptation. No FU action-number
         * is inferred from a coincidentally equal GU action category. */
        c.players[i]=(FuPriorityPlayer){present,active,h->fu_stage,0,0,0};
        c.priority[i]=s->priority[i];c.timer[i]=s->timer[i];
        c.contribution[i]=s->ledger[i];c.mirror[i]=s->mirror[i];
        c.parameter[i]=(FuPriorityParameter){3000,30000};
        if(present && s->ledger[i]!=s->mirror[i])s->consumed++;
    }
    shen_hunter_contributions(&c);
    FuPriorityUpdate d={0};d.stage=s->stage;d.selected=s->selected;
    d.target_kind=s->awareness_mode;d.field542=255;d.mask=c.mask;d.species=55;
    d.near_mask=s->near_mask;
    d.map=1;d.table_timer=1800;
    d.decay[0]=d.decay[2]=70;d.decay[1]=d.decay[3]=5;
    d.category2=(FuPriorityParameter){10000,50000};d.category8=(FuPriorityParameter){0,60000};
    for(unsigned i=0;i<4;i++) {
        d.players[i]=c.players[i];d.priority[i]=c.priority[i];d.timer[i]=c.timer[i];
        s->mirror[i]=(short)c.mirror[i];
    }
    shen_hunter_priority_update(&d);s->mask=d.mask;
    for(unsigned i=0;i<4;i++){s->priority[i]=d.priority[i];s->timer[i]=d.timer[i];}
}
unsigned shen_ai_choose(void *obj,unsigned sequence) {
    ShenAiInputs *s=&shen_m4_ai_inputs;
    if(s->owner!=(unsigned)obj || shen_m2_hunters.owner!=(unsigned)obj)return 255;
    FuHunterSelection in={0};in.stage=ai_stage(AI_READ(unsigned char,obj,0x1054));
    in.candidate_mask=s->mask;in.sequence=sequence;
    for(unsigned i=0;i<4;i++) {
        const GuHunterInput *h=&shen_m2_hunters.hunters[i];
        unsigned valid=(h->valid&31u)==31u;
        in.hunters[i]=(FuHunterCandidate){valid,h->fu_stage,valid,s->priority[i],h->distance3d};
    }
    s->selected=shen_hunter_select(&in);s->decisions++;
    s->selected_object=s->selected<4?shen_m2_hunters.hunters[s->selected].object:0;
    /* Opcode53 writes selected511, not navigation504/506/508. */
    return s->selected;
}
unsigned shen_ai_random(void *obj) {
    ShenAiInputs *s=&shen_m4_ai_inputs;
    if(s->owner!=(unsigned)obj)return 0;
    /* FU088900C4, stream1 requested at09D1C0D0: unsigned16, zero->1. */
    unsigned value=s->rng_state&65535u;if(!value)value=1;
    s->rng_state=s->rng_last=(value*176u)%65363u;s->rng_draws++;
    return s->rng_last;
}
