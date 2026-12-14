/* Source runtime on the native task actor. GU retains its EMC interpreter,
 * target producer, model/blend and hit consumers. Source-owned differences
 * are scoped to this actor. The full status prefix/projectiles remain gaps. */
#ifndef DIRE_RUNTIME_ENTRY_H
#define DIRE_RUNTIME_ENTRY_H
#include <math.h>
#include "dire_source_common_reset.h"
#include "dire_engine_target.h"
#include "dire_script_schedule.h"
#include "dire_effect_selectors.h"
#include "dire_common_effect_selectors.h"
#include "dire_source_esq.h"
#include "dire_combat_reaction_owner.h"
#include "dire_shell001_lifecycle.h"
#include "dire_shell054_native.h"
#include "../../mh3u-runtime/gu_fx_owner.h"
#include "../../water-combat/src/water_lbg_camera_shot.h"

static uint32_t runtime_scratch;
static uint16_t runtime_random;
static bool runtime_seeded;
static unsigned runtime_keys,runtime_selection,runtime_point;
static unsigned runtime_frames;
static unsigned runtime_draw_area=255;
/* Source actor2130/2134/2138, owned for the same lifetime as the resident. */
static struct {float blend;unsigned phase;uint32_t saved[5];} runtime_material;
/* 3U 20DB7E8 -> 25D749C -> 25D6144 uBlurFilter radial roar/charge distortion,
 * submitted per-frame to GU native sEffect+632 uMultiBlurFilter (B92024). */
static struct {
    bool active;
    uint8_t phase;
    uint16_t bone;
    float timer,intensity,rate;
    unsigned submissions;
} runtime_feedback;
static void runtime_feedback_reset(void) {
    memset(&runtime_feedback,0,sizeof runtime_feedback);
}
static unsigned runtime_disposition;
static bool runtime_incoming_active,runtime_incoming_captured;
static unsigned runtime_incoming_event,runtime_incoming_part,runtime_incoming_unhandled;
static int16_t runtime_stagger_hold;
static uint8_t runtime_stagger_ready;
static bool runtime_death_notified;
static DireEngineTarget runtime_target;
/* em_gmv00 local FC routes, decoded by the real2084B3C loader. These are
 * approach points, not spawn coordinates or cross-area destinations. */
static struct {unsigned route,index;bool active;} runtime_route;
typedef struct {uint16_t point;float radius;uint8_t slot,ground;} DireRuntimeWaypoint;
static const DireRuntimeWaypoint runtime_waypoints[4][2]={
    {{7,560,0,0},{10,560,0,0}},{{9,560,0,0},{10,560,0,0}},
    {{2,1000,1,1},{0xffff,0,0,0}},{{4,1000,1,1},{0xffff,0,0,0}}
};
static const unsigned runtime_actions[]={15,16,19,21,22,23,26,27,17,18,24,25,28,29,30,31,0,6};
/* Source259E794's actual NULL-table row10284FB8. This integration increment
 * uses the original fallback; ORIGINAL QUEST ROW SELECTION IS NOT CLAIMED. */
static const DireActionModifier runtime_rage={1.25f,1.1f,1.1f};
static DireActionRateParameters runtime_parameters={1,1,&runtime_rage,NULL};
static DireCombatScriptOwner runtime_script;
static DireScriptNative runtime_script_native;
static DireScriptExecution runtime_execution;
static DireScriptRoot runtime_root;
static DireScriptSchedule runtime_schedule;
static unsigned runtime_thinks,runtime_tokens,runtime_think_result;
/* Player-authorized capture: observations only. Entry hooks forward the same
 * Cpu exactly once. Scope is thread-local because sound and EFL can be on
 * different host threads. Queue acceptance is not hardware rumble proof. */
static volatile LONG runtime_capture_sequence;
static unsigned runtime_capture_frames;
static struct {unsigned key[16];ULONGLONG time;bool valid;} runtime_capture_last;
typedef struct {unsigned api,lr,arg[4],detail[4];} DireCaptureScope;
static _Thread_local DireCaptureScope runtime_capture_scope;
static float runtime_capture_float(unsigned address) {
    uint32_t bits=read32(address);float value;memcpy(&value,&bits,4);return value;
}
static bool runtime_capture_active(void) {
    return host_log && dm.source && engine.native.actor==dm.actor && dm.actor;
}
static void runtime_capture_state(const char *reason,unsigned id,bool force) {
    if(!runtime_capture_active())return;
    unsigned a=engine.native.actor,r=engine.native.record;
    if(!span(a,0x73e6) || !span(r,0xb10))return;
    DireBattleFlow *f=&resident.actor.update.flow;DireBattleState *b=&f->battle;
    unsigned slots[2]={r+0x998,r+0xa50};
    unsigned key[16]={a,f->category,f->action,b->phase.phase,b->phase.mode,
        read16(a+0x4b4),u8(a+0x73e0),u8(a+0x73e1),u8(a+0x72fc),u8(a+0x72fd),
        b->charge_state,b->paired_flags,
        u8(slots[0]+5)|(u8(slots[0]+0x3a)<<8)|(read16(slots[0]+0x34)<<16),
        u8(slots[1]+5)|(u8(slots[1]+0x3a)<<8)|(read16(slots[1]+0x34)<<16),
        engine.failed,f->pending|(f->pending_category<<8)|(f->pending_action<<16)};
    ULONGLONG now=GetTickCount64();
    if(!force && runtime_capture_last.valid && !memcmp(key,runtime_capture_last.key,sizeof key) &&
       now-runtime_capture_last.time<1000)return;
    if(!force){memcpy(runtime_capture_last.key,key,sizeof key);runtime_capture_last.time=now;runtime_capture_last.valid=true;}
    host_log("[DireCapture] state ms=%llu id=%u reason=%s tick=%u actor=%08x source=%u/%u phase=%u mode=%u gu=%u/%u clip=%u clock=%.3f rate=%.3f script=%u/%u pending=%u:%u/%u think=%u:%u tokens=%u failed=%u frozen=%u/%u xyz=(%.2f,%.2f,%.2f) yaw=%u target=%u:(%.2f,%.2f,%.2f) distance=%.2f charge=%u paired=%08x burst=%u:%u/%u flags=%08x body=active/type/serial:%u/%u/%u,%u/%u/%u\n",
        now,id,reason,runtime_capture_frames,a,f->category,f->action,b->phase.phase,b->phase.mode,
        key[6],key[7],key[5],runtime_capture_float(a+0x500),runtime_capture_float(a+0x50c),key[8],key[9],
        f->pending,f->pending_category,f->pending_action,runtime_thinks,runtime_think_result,runtime_tokens,
        engine.failed,u8(a+0x73e4),u8(a+0x73e5),runtime_capture_float(a+0x40),runtime_capture_float(a+0x44),runtime_capture_float(a+0x48),
        b->direction,runtime_target.selector,b->target[0],b->target[1],b->target[2],b->target_distance,
        b->charge_state,b->paired_flags,b->burst.kind,b->burst.cursor,b->burst.total,b->burst.flags,
        u8(slots[0]+5),u8(slots[0]+0x3a),read16(slots[0]+0x34),u8(slots[1]+5),u8(slots[1]+0x3a),read16(slots[1]+0x34));
}
static void runtime_capture_scope_hook(Cpu *c,unsigned api) {
    if(!runtime_capture_active()){forward_original(c,MAIN+api);return;}
    DireCaptureScope old=runtime_capture_scope;
    runtime_capture_scope=(DireCaptureScope){.api=api,.lr=c->r[14]};
    memcpy(runtime_capture_scope.arg,c->r,16);
    if(api==0xaece50) {
        unsigned node=c->r[0],data=read32(node+0x30),parent=read32(node+8);
        runtime_capture_scope.detail[0]=data;
        runtime_capture_scope.detail[1]=data?read32(data+0x30):0;
        runtime_capture_scope.detail[2]=parent;
        runtime_capture_scope.detail[3]=parent?read32(parent+0x30):0;
    }
    forward_original(c,MAIN+api);
    runtime_capture_scope=old;
}
static void runtime_capture_efl_hook(Cpu *c){runtime_capture_scope_hook(c,0xaece50);}
static void runtime_capture_sound_hook(Cpu *c){runtime_capture_scope_hook(c,0x4e0d80);}
static void runtime_capture_request(Cpu *c,unsigned api) {
    if(!runtime_capture_active()){forward_original(c,MAIN+api);return;}
    unsigned id=(unsigned)InterlockedIncrement(&runtime_capture_sequence),lr=c->r[14],arg[4],stack[3];
    memcpy(arg,c->r,sizeof arg);
    for(unsigned i=0;i<3;i++)stack[i]=read32(c->r[13]+4*i);
    DireCaptureScope scope=runtime_capture_scope;
    float fp[4];memcpy(fp,c->simd,sizeof fp);
    ULONGLONG now=GetTickCount64();
    runtime_capture_state(api==0x7dc2c?"body-input":api==0x86eb10?"pattern-input":"feedback-input",id,true);
    forward_original(c,MAIN+api);
    host_log("[DireCapture] feedback ms=%llu id=%u api=%08x lr=%08x lr_rva=%08x args=%08x,%08x,%08x,%08x stack=%08x,%08x,%08x fp=%.3f,%.3f,%.3f,%.3f scope=%08x scope_lr=%08x scope_args=%08x,%08x,%08x,%08x efl=data/flags/parent/bound:%08x/%08x/%08x/%08x result=%08x outcome=%s\n",
        now,id,api,lr,lr>=MAIN?lr-MAIN:lr,arg[0],arg[1],arg[2],arg[3],stack[0],stack[1],stack[2],
        fp[0],fp[1],fp[2],fp[3],scope.api,scope.lr,scope.arg[0],scope.arg[1],scope.arg[2],scope.arg[3],
        scope.detail[0],scope.detail[1],scope.detail[2],scope.detail[3],c->r[0],
        api==0x7dc2c?(c->r[0]?"body-window-accepted":"body-window-declined"):api==0x86eb10?"pattern-initialized-not-HID":c->r[0]==UINT32_MAX?"queue-rejected":"queue-accepted-not-HID");
}
static void runtime_capture_feedback_hook(Cpu *c){runtime_capture_request(c,0xc0ab50);}
static void runtime_capture_feedback_world_hook(Cpu *c){runtime_capture_request(c,0xc0af28);}
static void runtime_capture_pattern_hook(Cpu *c){runtime_capture_request(c,0x86eb10);}
static void runtime_capture_body_hook(Cpu *c){
    if(c->r[0]!=dm.actor){forward_original(c,MAIN+0x7dc2c);return;}
    runtime_capture_request(c,0x7dc2c);
}

static bool runtime_perceiving;
static Mh3uFxTracker runtime_fx;
static uint32_t runtime_fx_resource,runtime_fx_bank;
static unsigned runtime_fx_flags[MH3U_FX_MAX_ACTIVE];
static unsigned runtime_fx_bones[MH3U_FX_MAX_ACTIVE];
static float runtime_fx_local[MH3U_FX_MAX_ACTIVE][3];
static float runtime_fx_local_scale[MH3U_FX_MAX_ACTIVE][3];
static uint32_t runtime_fx_stopping[128];
static bool runtime_fx_closing;
static DireCombatReactionOwner runtime_reaction;
static DireCombatNative runtime_reaction_backend;
static DireReactionScale runtime_reaction_scale;
static bool runtime_reaction_playing;
static DireCombatNative runtime_shell_native;
static DireShell001Factory runtime_shell001_factory;
/* Tracking is retained through native scheduler retirement, not just through
 * source phase3. This prevents a retired projectile falling back to donor AI. */
static DireShell001Runtime runtime_shell001_objects[64];
static struct {ULONGLONG time;unsigned phase,active;} runtime_capture_shell_last[64];
/* Observe the actual282914 producer and the same16B15C scan. Never supply
 * bones, collision results, invulnerability bits or HP to the game. */
static struct {unsigned hunter;float capsule[9];ULONGLONG time;} runtime_damage_hunters[4];
static unsigned runtime_damage_scan_samples;
static ULONGLONG runtime_damage_last_scan;
static DireShell001Runtime *runtime_damage_slot(unsigned slot) {
    for(unsigned i=0;i<64;i++) {
        DireShell001Runtime *s=&runtime_shell001_objects[i];
        if(s->shell && (slot==s->shell+0x13a8 || slot==s->shell+0x1460))return s;
    }
    return NULL;
}
static bool runtime_damage_ours(unsigned slot) {
    return slot==engine.native.record+0x998 || slot==engine.native.record+0xa50 ||
        runtime_damage_slot(slot)!=NULL;
}
static void runtime_damage_capsule_hook(Cpu *c) {
    unsigned hunter=c->r[0],out=c->r[1];
    forward_original(c,MAIN+0x282914);
    if(!runtime_capture_active() || !span(hunter,0x3264) || !span(out,36))return;
    unsigned index=0;
    for(unsigned i=0;i<4;i++) {
        if(runtime_damage_hunters[i].hunter==hunter){index=i;break;}
        if(runtime_damage_hunters[i].time<runtime_damage_hunters[index].time)index=i;
    }
    runtime_damage_hunters[index].hunter=hunter;
    memcpy(runtime_damage_hunters[index].capsule,(void*)(GB+out),36);
    runtime_damage_hunters[index].time=GetTickCount64();
}
static void runtime_damage_cell(unsigned id,const char *side,unsigned cell) {
    if(!span(cell,32))return;
    host_log("[DireDamage] shape id=%u side=%s cell=%08x words=%08x,%08x,%08x,%08x,%08x,%08x,%08x,%08x\n",
        id,side,cell,read32(cell),read32(cell+4),read32(cell+8),read32(cell+12),
        read32(cell+16),read32(cell+20),read32(cell+24),read32(cell+28));
}
static void runtime_damage_scan_hook(Cpu *c) {
    unsigned manager=c->r[0];ULONGLONG now=GetTickCount64();
    bool sample=runtime_capture_active() && span(manager,0x2834) &&
        runtime_damage_scan_samples<360 && now-runtime_damage_last_scan>=1000;
    if(sample) {
        runtime_damage_last_scan=now;unsigned id=++runtime_damage_scan_samples;
        for(unsigned h=0;h<4;h++) {
            unsigned hunter=runtime_damage_hunters[h].hunter;
            if(!hunter || now-runtime_damage_hunters[h].time>250 || !span(hunter,0x3264))continue;
            unsigned chosen[2]={0};float scores[2]={INFINITY,INFINITY};
            /* Nearest centres select diagnostic samples only. Native GU
             * still evaluates every active shape with its own intersection. */
            unsigned slot=read32(manager+0x2020);
            for(unsigned n=0;slot && n<512;n++) {
                if(!span(slot,0xb4))break;
                if(u8(slot+5) && runtime_damage_ours(slot)) {
                    unsigned index=read32(slot+0x1c);
                    if(index<64) {
                        unsigned cell=manager+0x2030+32*index;
                        float distance=0;
                        for(unsigned j=0;j<3;j++) {
                            float delta=runtime_capture_float(cell+8+4*j)-runtime_capture_float(hunter+0x40+4*j);
                            distance+=delta*delta;
                        }
                        if(distance<scores[1]) {
                            unsigned k=distance<scores[0]?0:1;
                            if(!k){scores[1]=scores[0];chosen[1]=chosen[0];}
                            scores[k]=distance;chosen[k]=slot;
                        }
                    }
                }
                slot=read32(slot+0x2c);
            }
            if(!chosen[0])continue;
            float *p=runtime_damage_hunters[h].capsule;
            host_log("[DireDamage] hunter id=%u tick=%u object=%08x source=%u/%u clip=%u clock=%.3f area=%u mode=%u action=%u/%u hp=%d pending=%u invul=%.3f flags2510=%08x/%08x flags13cc=%08x flags31e0=%08x capsule=(%.2f,%.2f,%.2f)-(%.2f,%.2f,%.2f)/%.2f\n",
                id,runtime_capture_frames,hunter,resident.actor.update.flow.category,resident.actor.update.flow.action,
                read16(engine.native.actor+0x4b4),runtime_capture_float(engine.native.actor+0x500),
                u8(hunter+0x1054),u8(hunter+0x2505),read16(hunter+0x2506),read16(hunter+0x250a),
                (int16_t)read16(hunter+0x13d6),u8(hunter+0x31e0),runtime_capture_float(hunter+0x2b40),
                read32(hunter+0x2510),read32(hunter+0x2514),read32(hunter+0x13cc),read32(hunter+0x31e0),
                p[0],p[1],p[2],p[4],p[5],p[6],p[8]);
            unsigned hi=read32(hunter+0x3260);
            if(hi<256)runtime_damage_cell(id,"hunter",manager+28+32*hi);
            for(unsigned k=0;k<2;k++)if(chosen[k]) {
                slot=chosen[k];DireShell001Runtime *s=runtime_damage_slot(slot);
                host_log("[DireDamage] attack id=%u slot=%08x family=%u kind=%u active=%u area=%u flags=%08x/%08x owner=%08x secondary=%08x target=%08x serial=%u type=%u cooldown=%.3f root=(%.2f,%.2f,%.2f)\n",
                    id,slot,s?s->family:0,s?s->source.launch.kind:0,u8(slot+5),u8(slot+7),
                    read32(slot+8),read32(slot+0x30),read32(slot+0xc),read32(slot+0x70),read32(slot+0x8c),
                    read16(slot+0x34),u8(slot+0x3a),runtime_capture_float(slot+0x5c),
                    s?runtime_capture_float(s->shell+0x40):0,s?runtime_capture_float(s->shell+0x44):0,s?runtime_capture_float(s->shell+0x48):0);
                runtime_damage_cell(id,"attack",manager+0x2030+32*read32(slot+0x1c));
            }
        }
    }
    forward_original(c,MAIN+0x16b15c);
    if(sample)for(unsigned h=0;h<4;h++) {
        unsigned hunter=runtime_damage_hunters[h].hunter;
        if(hunter && now-runtime_damage_hunters[h].time<=250 && span(hunter,0x3264))
            host_log("[DireDamage] scan-end id=%u tick=%u hunter=%08x pending=%u type=%u power=%u payload3220=%08x\n",
                runtime_damage_scan_samples,runtime_capture_frames,hunter,u8(hunter+0x31e0),
                u8(hunter+0x3216),u8(hunter+0x3217),read32(hunter+0x3220));
    }
}
static void runtime_capture_shell(DireShell001Runtime *slot,const char *stage,bool force) {
    if(!host_log || !slot->shell)return;
    unsigned index=(unsigned)(slot-runtime_shell001_objects),a=slot->shell;
    if(index>=64 || !span(a,0x1460))return;
    unsigned active=u8(a+0x13a8+5),phase=slot->source.phase;
    ULONGLONG now=GetTickCount64();
    if(!force && runtime_capture_shell_last[index].phase==phase &&
       runtime_capture_shell_last[index].active==active && now-runtime_capture_shell_last[index].time<1000)return;
    runtime_capture_shell_last[index].time=now;runtime_capture_shell_last[index].phase=phase;
    runtime_capture_shell_last[index].active=active;
    host_log("[DireCapture] shell ms=%llu tick=%u stage=%s object=%08x family=%u kind=%u owner=%08x serial=%u phase=%u live=%u attack=%u type=%u xyz=(%.2f,%.2f,%.2f) source=%u/%u clip=%u clock=%.3f\n",
        now,runtime_capture_frames,stage,a,slot->family,slot->source.launch.kind,slot->source.launch.owner,
        slot->source.launch.serial,phase,slot->source.live,active,u8(a+0x13a8+0x3a),
        runtime_capture_float(a+0x40),runtime_capture_float(a+0x44),runtime_capture_float(a+0x48),
        resident.actor.update.flow.category,resident.actor.update.flow.action,
        read16(engine.native.actor+0x4b4),runtime_capture_float(engine.native.actor+0x500));
}

static unsigned runtime_shell001_resource;
static bool runtime_shell_registering;
static unsigned runtime_audio_resource;
/* Source21235F8 owns one active-camera cue; a later impact replaces it. */
static WaterLbgCameraShot runtime_impact_camera;
static unsigned runtime_impact_selector,runtime_impact_camera_owner;
/* JPv96: ten durations101FE130; ten amplitudes101FE144.227E614/618
 * indexes both tables separately. Types5/6/9 must not use type1's12. */
static const uint16_t runtime_camera_lengths[10]={10,20,30,40,50,30,50,10,10,30};
static const uint16_t runtime_camera_amplitudes[10]={16,12,10,10,10,32,26,10,5,22};
typedef struct {float point[3],scale[3],degrees[3];bool oriented;} DireRuntimeFxPlacement;
static bool runtime_shell_closing,runtime_shell_contact;
static bool runtime_service(void *,DireBattleCommand *);
static bool runtime_effect_flags(void *,unsigned,unsigned);
static bool runtime_shell005_init(DireShell001Runtime *);
static bool runtime_shell005_step(DireShell001Runtime *,bool);
static void runtime_shell005_close(DireShell001Runtime *);
static bool runtime_shell054_init(DireShell001Runtime *);
static bool runtime_shell054_step(DireShell001Runtime *,bool);
static void runtime_shell054_close(DireShell001Runtime *);
static bool runtime_shell054_submit(void *,const DireShell054Launch *);
static bool runtime_camera_underwater(bool *);
static bool runtime_fx_poll(void);
static bool runtime_shell001_poll(void);
static bool runtime_native(unsigned,const unsigned *,unsigned,unsigned *);
#include "dire_intro.h"

/* Direct native calls during a scoped callback use its actual Cpu and stack,
 * just like the existing scene decoder. The public call bridge remains
 * non-recursive. No internal-PC jump or private interpreter is used. */
static bool runtime_native(unsigned rva,const unsigned *args,unsigned count,unsigned *result) {
    if(!in_call)return call(rva,args,count,NULL,0,result);
    if(!active_cpu || count>12 || !lookup(MAIN+rva))return dmcap_false(__FILE__,__func__,__LINE__);
    Cpu saved=*active_cpu;unsigned sp=(saved.r[13]-32)&~15u;
    if(!span(sp-0x10000,0x10020))return dmcap_false(__FILE__,__func__,__LINE__);
    unsigned old[8],spill[8]={0};memcpy(old,(void*)(GB+sp),32);
    for(unsigned i=4;i<count;i++)spill[i-4]=args[i];
    memcpy((void*)(GB+sp),spill,32);
    for(unsigned i=0;i<4;i++)active_cpu->r[i]=i<count?args[i]:0;
    active_cpu->r[13]=sp;original(active_cpu,MAIN+rva);*result=active_cpu->r[0];
    *active_cpu=saved;memcpy((void*)(GB+sp),old,32);return true;
}
/* Reuse water_sa_material_cb's real cloned-material descriptor lookup.
 * B0DCD4 writes AlbedoColor, so it is NOT the converted StdDiffuse setter.
 * prepare_host_assets maps StdDiffuse to CB214 and StdEmission to CB16D. */
static unsigned runtime_material_cb(unsigned material,unsigned id) {
    unsigned records=read32(material+0x34),indices=read32(material+0x84);
    for(unsigned i=0;i<read32(material+0x94);i++) {
        unsigned entry=records+12*read32(indices+4*i);
        if(read32(entry)>>20==id)return read32(entry+4)&~15u;
    }
    return 0;
}
static unsigned runtime_material_find(unsigned semantic) {
    unsigned array=read32(engine.native.actor+0xf8);
    for(unsigned i=0;i<read32(engine.native.actor+0xfc);i++) {
        unsigned material=read32(array+4*i);
        if(material && ((read32(material+0x18)>>22)&255)==semantic)return material;
    }
    return 0; /*2279398's first semantic match, absent material is a no-op. */
}
static void runtime_material_write(unsigned semantic,bool emission,uint32_t colour) {
    unsigned material=runtime_material_find(semantic);
    if(!material)return;
    unsigned cb=runtime_material_cb(material,emission?0x16d:0x214);
    if(!cb)return;
    cb+=emission?192:0;
    /* Source2279720 writes floats; native cloned CBs are already mutable.
     * Emission W has no GU shader consumer; it must NOT replace alpha. */
    for(unsigned i=0;i<(emission?3u:4u);i++) {
        float value=(float)((colour>>(8*i))&255)*(1.0f/255.0f);
        memcpy((void*)(GB+cb+4*i),&value,4);
    }
}
static uint32_t runtime_material_read(unsigned semantic) {
    unsigned material=runtime_material_find(semantic);
    unsigned cb=material?runtime_material_cb(material,0x214):0;
    if(!cb)return 0;
    uint32_t colour=0;
    for(unsigned i=0;i<4;i++) {
        float value;memcpy(&value,(void*)(GB+cb+4*i),4);
        unsigned channel=value>1?255:((unsigned)(int32_t)(value*255.0f)&255);
        colour|=channel<<(8*i);
    }
    return colour;
}
static float runtime_material_ramp(float blend,float dt,bool hot) {
    float half=dt*.5f;
    /* PPC FNMSUBS negates the fused result, retaining its signed zero. */
    float next=hot?fmaf(.03f,half,blend):-fmaf(.03f,half,-blend);
    if(hot){if(next>1)next=1;}else if(next<0)next=0;
    return next;
}
static void runtime_material_colours(float blend,uint32_t out[3]) {
    unsigned k=(unsigned)(int32_t)(blend*256.0f);
    unsigned white=(255*k)>>8,red=(51*k)>>8,alpha=102+((153*k)>>8);
    out[0]=0xff000000u|(white<<16)|(white<<8)|(204+red);
    /*2597EC4..ECC puts this channel in bits24..31: alpha, NOT blue. */
    out[1]=alpha<<24;
    unsigned warm=91+((164*k)>>8);
    out[2]=0xff000000u|(warm<<16)|(warm<<8)|(214+((41*k)>>8));
}
static bool runtime_material_step(void) {
    DireBattleFlow *f=&resident.actor.update.flow;
    bool suppressed=f->category==11 || f->category==14 ||
        (f->category==12 && f->action==255);
    float dt=engine.motion.frame.dt;
    if(suppressed) {
        if(!runtime_material.phase) {
            runtime_material.blend=1;runtime_material.phase=1;
            for(unsigned i=0;i<5;i++)runtime_material.saved[i]=runtime_material_read(i+2);
        } else if(runtime_material.phase<=2) {
            if(runtime_material.phase==1) {
                if(read16(engine.native.actor+0x4b4)!=105 ||
                   !(u8(engine.native.actor+0x4b6)&4))return true;
                runtime_material.phase=2;
            }
            float next=-fmaf(.03f,dt*.5f,-runtime_material.blend);
            if(next<0){next=0;runtime_material.phase++;}
            runtime_material.blend=next;
            unsigned k=(unsigned)(int32_t)(next*256.0f);
            for(unsigned i=0;i<5;i++) {
                uint32_t colour=0;
                for(unsigned j=0;j<4;j++)
                    colour|=((((runtime_material.saved[i]>>(8*j))&255)*k)>>8)<<(8*j);
                runtime_material_write(i+2,false,colour);
            }
        }
    } else {
        bool hot=(f->battle.paired_flags&1)!=0 || resident.actor.common.rage==1;
        runtime_material.blend=runtime_material_ramp(runtime_material.blend,dt,hot);
        uint32_t colours[3];runtime_material_colours(runtime_material.blend,colours);
        runtime_material_write(6,true,colours[0]);
        runtime_material_write(6,false,colours[1]);
        runtime_material_write(4,true,colours[2]);
    }
#ifdef DIRE_RUNTIME_MATERIAL_OBSERVER
    DIRE_RUNTIME_MATERIAL_OBSERVER();
#endif
    return true;
}
static bool runtime_shell_call(void *context,unsigned rva,const unsigned *args,unsigned n,
        const float *fp,unsigned nf,unsigned *result) {
    (void)context;
    if(!in_call)return call(rva,args,n,fp,nf,result);
    if(!active_cpu || nf>3)return dmcap_false(__FILE__,__func__,__LINE__);
    uint8_t saved[12];memcpy(saved,active_cpu->simd,sizeof saved);
    if(nf)memcpy(active_cpu->simd,fp,nf*4);
    bool contact=runtime_shell_contact;
    if(rva==0x4a2360)runtime_shell_contact=true;
    bool ok=runtime_native(rva,args,n,result);
    runtime_shell_contact=contact;
    memcpy(active_cpu->simd,saved,sizeof saved);return ok;
}
static DireShell001Runtime *runtime_shell001_find(unsigned actor) {
    for(unsigned i=0;i<64;i++)if(runtime_shell001_objects[i].shell==actor)
        return runtime_shell001_objects+i;
    return NULL;
}
/*48C388 owns both the public resource reference and its sixteen actor slots.
 * Only its synchronous resource request is redirected to the accepted private
 * root. All other152960 callers, including other monsters, retain native IO. */
static void runtime_shell_public_resource_hook(Cpu *c) {
    bool class231_call = (c->r[14]==MAIN+0x48c41c) ||
                         (c->r[1]==0x8a3au && c->r[0]==read32(MAIN+0x18571e8));
    if(runtime_shell_registering && class231_call &&
       runtime_shell001_resource && (u8(runtime_shell001_resource+0x50)&0x11)==1) {
        Cpu *old=active_cpu;active_cpu=c;unsigned result;
        bool ok=runtime_native(0x887648,&runtime_shell001_resource,1,&result);
        active_cpu=old;c->r[0]=ok?runtime_shell001_resource:0;return;
    }
    forward_original(c,MAIN+0x152960);
}
static bool runtime_shell001_poll(void) {
    if(runtime_shell_closing)return dmcap_false(__FILE__,__func__,__LINE__);
    unsigned manager=read32(MAIN+0x2126a64);
    if(!manager)return dmcap_false(__FILE__,__func__,__LINE__);
    if(!runtime_shell001_resource) {
        const char path[]="miralis\\shell001\\root";
        memcpy((void*)(GB+runtime_scratch+384),path,sizeof path);
        unsigned fn=read32(read32(manager)+0x30);
        unsigned args[]={manager,MAIN+0x1892468,runtime_scratch+384,2};
        if(fn<MAIN || !runtime_native(fn-MAIN,args,4,&runtime_shell001_resource) ||
           !runtime_shell001_resource)return dmcap_false(__FILE__,__func__,__LINE__);
    }
    if((u8(runtime_shell001_resource+0x50)&0x11)!=1)return dmcap_false(__FILE__,__func__,__LINE__);
    runtime_shell_native=(DireCombatNative){NULL,engine.native.actor,engine.native.record,
        runtime_shell_call,engine_native_write};
    runtime_shell001_factory.native=&runtime_shell_native;
    runtime_shell001_factory.manager=read32(MAIN+0x1892550);
    runtime_shell001_factory.owner=engine.native.actor;
    runtime_shell001_factory.root=runtime_shell001_resource;
    unsigned shells=runtime_shell001_factory.manager;
    if(!shells)return dmcap_false(__FILE__,__func__,__LINE__);
    unsigned public_root=read32(shells+0x1c+4*231);
    /* Never replace a resource accepted for a foreign class231 owner. */
    if(public_root && public_root!=runtime_shell001_resource)return dmcap_false(__FILE__,__func__,__LINE__);
    bool owned=false;
    for(unsigned i=0;i<16;i++)
        if(read32(shells+0x68c+64*231+4*i)==engine.native.actor)owned=true;
    if(owned && public_root==runtime_shell001_resource)return true;
    if(owned) {
        /* A failed native resource lookup can leave the owner installed.
         * Retry without consuming another of the sixteen owner slots. */
        for(unsigned i=0;i<16;i++)
            if(read32(shells+0x68c+64*231+4*i)==engine.native.actor)
                put32(shells+0x68c+64*231+4*i,0);
    }
    unsigned args[]={shells,engine.native.actor,231},result;
    runtime_shell_registering=true;
    bool ok=runtime_native(0x48c388,args,3,&result);
    runtime_shell_registering=false;
    if(!ok || read32(shells+0x1c+4*231)!=runtime_shell001_resource)return dmcap_false(__FILE__,__func__,__LINE__);
    for(unsigned i=0;i<16;i++)
        if(read32(shells+0x68c+64*231+4*i)==engine.native.actor)return true;
    return dmcap_false(__FILE__,__func__,__LINE__);
}
static void runtime_shell_bind_hook(Cpu *c) {
    unsigned root=0;
    if(c->r[14]==MAIN+0x48c630 &&
       dire_shell001_native_binding(&runtime_shell001_factory,c->r[6],&root))c->r[1]=root;
    forward_original(c,MAIN+0x4a1c84);
}
static void runtime_shell001_init_hook(Cpu *c) {
    DireShell001Launch launch;
    if(!dire_shell001_native_descriptor(&runtime_shell001_factory,c->r[1],&launch)) {
        forward_original(c,MAIN+0x3fb104);return;
    }
    DireShell001Runtime *slot=NULL;
    for(unsigned i=0;i<64;i++)if(!runtime_shell001_objects[i].shell) {
        slot=runtime_shell001_objects+i;break;
    }
    Cpu *old=active_cpu;active_cpu=c;
    unsigned result=0;
    if(!slot) {
        runtime_native(0x4a247c,&c->r[0],1,&result);c->r[0]=0;
    } else {
        *slot=(DireShell001Runtime){.native=&runtime_shell_native,.read=engine_native_read,
            .shell=c->r[0],.request=c->r[1],.family=runtime_shell001_factory.pending_family};
        slot->projectile=runtime_shell001_factory.pending_projectile;
        slot->meteor_launch=runtime_shell001_factory.pending_meteor;
        slot->impact_scale=runtime_shell001_factory.pending_scale;
        bool ok=dire_shell001_runtime_begin(slot,&launch);
        if(ok && slot->family==5)ok=runtime_shell005_init(slot);
        if(ok && slot->family==54)ok=runtime_shell054_init(slot);
        if(!ok)runtime_native(0x4a247c,&slot->shell,1,&result);
        runtime_capture_shell(slot,ok?"init-ok":"init-failed",true);
        c->r[0]=ok?1:0;
    }
    active_cpu=old;
}
static void runtime_shell001_update_hook(Cpu *c) {
    DireShell001Runtime *slot=runtime_shell001_find(c->r[0]);
    if(!slot){forward_original(c,MAIN+0x3fbb30);return;}
    /* Native owner request retains the actual owner pointer even if the
     * enemy runtime has already detached. Never consult a new actor's state. */
    unsigned owner=slot->source.launch.owner,life=span(owner,16)?read32(owner+12)&7u:0;
    Cpu *old=active_cpu;active_cpu=c;
    bool contact=runtime_shell_contact;runtime_shell_contact=true;
    bool owner_valid=!runtime_shell_closing && (life==1 || life==2);
    bool ok=slot->family==3?dire_shell003_runtime_step(slot):
        slot->family==54?runtime_shell054_step(slot,owner_valid):slot->family==5?
        runtime_shell005_step(slot,owner_valid):dire_shell001_runtime_step(slot,owner_valid);
    runtime_shell_contact=contact;
    if(!ok) {
        runtime_shell005_close(slot);
        runtime_shell054_close(slot);
        unsigned result;
        runtime_native(0x4a247c,&slot->shell,1,&result);
        slot->source.phase=3;slot->source.live=0;
        if(host_log)host_log("[DireMiralisRuntime] source001 lifecycle transport failed actor=%08x\n",slot->shell);
    }
    runtime_capture_shell(slot,"move",false);
    c->r[0]=0;active_cpu=old;
}
static void runtime_shell_contact_hook(Cpu *c) {
    if(runtime_shell001_find(c->r[0]) && !runtime_shell_contact){c->r[0]=0;return;}
    forward_original(c,MAIN+0x4a2360);
}
static void runtime_shell_close(void) {
    runtime_shell_closing=true;
    for(unsigned i=0;i<64;i++)if(runtime_shell001_objects[i].shell)return;
    /* Detach only our owner, including a live actor during module unload.
     *48BE04 (or manager48BD4C teardown) retains responsibility for releasing
     * the manager's resource reference and clearing its public slot. Never
     * release that reference here or remove another actor's ownership. */
    unsigned manager=runtime_shell001_factory.manager;
    unsigned owner=runtime_shell001_factory.owner;
    if(manager && owner)
        for(unsigned i=0;i<16;i++)
            if(read32(manager+0x68c+64*231+4*i)==owner)
                put32(manager+0x68c+64*231+4*i,0);
    if(runtime_shell001_resource) {
        unsigned result;
        if(!runtime_native(0x887660,&runtime_shell001_resource,1,&result))return;
        runtime_shell001_resource=0;
    }
    if(runtime_audio_resource) {
        unsigned result;
        unsigned manager=read32(MAIN+0x1896f38);
        if(manager) {
            /* Same private-resource/request/owner filters as4EFF88;
             * release only this actor's voices, not the shared sound bank. */
            unsigned args[]={manager,runtime_audio_resource,UINT32_MAX,engine.native.actor,0};
            if(!runtime_native(0xbf0e58,args,5,&result))return;
        }
        if(!runtime_native(0x887660,&runtime_audio_resource,1,&result))return;
        runtime_audio_resource=0;
    }
    runtime_impact_camera.active=false;runtime_impact_camera_owner=0;
    runtime_feedback_reset();
    runtime_shell001_factory=(DireShell001Factory){0};
    runtime_shell_closing=false;
}
static void runtime_shell001_delete_hook(Cpu *c) {
    DireShell001Runtime *slot=runtime_shell001_find(c->r[0]);
    bool tracked=slot!=NULL;
    if(slot) {
        runtime_capture_shell(slot,"destructor",true);
        Cpu *old=active_cpu;active_cpu=c;runtime_shell005_close(slot);runtime_shell054_close(slot);active_cpu=old;
    }
    /* Class231 EADF98 -> 3FB0A4 and base3FB0BC both enter43B488.
     * Hook their common destructor before either releasing allocator runs;
     * the old3FB0BC hook never observed actual class231 retirement. */
    forward_original(c,MAIN+0x43b488);
    if(tracked) {
        *slot=(DireShell001Runtime){0};
        if(runtime_shell_closing) {
            Cpu *old=active_cpu;active_cpu=c;runtime_shell_close();active_cpu=old;
        }
    }
}
static void runtime_shell001_cancel_hook(Cpu *c) {
    DireShell001Runtime *slot=runtime_shell001_find(c->r[0]);
    forward_original(c,MAIN+0x3fbed0);
    if(slot) {
        /* virtual148 is cancellation, not deallocation. Native scheduler
         * virtual4 releases storage later; keep tracking until that callback. */
        Cpu *old=active_cpu;active_cpu=c;unsigned result;
        runtime_shell005_close(slot);
        runtime_shell054_close(slot);
        runtime_native(0x4a247c,&slot->shell,1,&result);
        slot->source.phase=3;slot->source.live=0;active_cpu=old;
    }
}
/* Only the scoped native reaction interpreter may call the existing source
 * playback adapter from a native callback. Preserve that callback's complete
 * Cpu and spill space; all other reentrant native requests remain rejected. */
static bool runtime_nested_native(void *context,unsigned rva,const unsigned *args,unsigned n,
        const float *fp,unsigned nf,unsigned *result) {
    (void)context;
    if(!runtime_reaction.reaction.active || !runtime_reaction_playing || !active_cpu || nf>3)return dmcap_false(__FILE__,__func__,__LINE__);
    uint8_t saved[12];memcpy(saved,active_cpu->simd,sizeof saved);
    if(nf)memcpy(active_cpu->simd,fp,4*nf);
    bool ok=runtime_native(rva,args,n,result);
    memcpy(active_cpu->simd,saved,sizeof saved);return ok;
}
static bool runtime_reaction_native_call(void *context,unsigned rva,const unsigned *args,unsigned n,
        const float *fp,unsigned nf,unsigned *result) {
    (void)context;
    if(rva==0xc1628 && n==2) {
        unsigned id=args[1],mapped[]={args[0],id};
        if(id==UINT32_MAX || dire_source_bone_map[id&255u]==255)mapped[1]=UINT32_MAX;
        return engine.native.call(engine.native.context,rva,mapped,n,fp,nf,result);
    }
    return engine.native.call(engine.native.context,rva,args,n,fp,nf,result);
}
static bool runtime_reaction_query(unsigned actor,unsigned query,unsigned *result) {
    return dire_reaction_native_event(&runtime_reaction.reaction,actor,DIRE_REACTION_QUERY,query,result);
}
static void runtime_reaction_finish_hook(Cpu *c) {
    if(!dire_reaction_native_event(&runtime_reaction.reaction,c->r[0],DIRE_REACTION_COMPLETE,0,&c->r[0]))
        forward_original(c,MAIN+0xd81bb0);
}
static void runtime_reaction_species_hook(Cpu *c) {
    if(!dire_reaction_native_event(&runtime_reaction.reaction,c->r[0],DIRE_REACTION_SPECIES,c->r[1],&c->r[0]))
        forward_original(c,MAIN+0x6bff0);
}
static void runtime_reaction_timer_hook(Cpu *c) {
    if(!dire_reaction_native_timer(&runtime_reaction.reaction,c->r[0],c->r[3],&c->r[0]))
        forward_original(c,MAIN+0xa0d10);
}
static bool runtime_reaction_play(Cpu *c,unsigned clip,int blend,int start,unsigned flags) {
    Cpu *saved=active_cpu;active_cpu=c;runtime_reaction_playing=true;
    DireBattleCommand q={.api=DM_PLAY,.a={clip,(unsigned)blend,(unsigned)start,flags}};
    bool ok=dire_engine_playback_call(&engine.playback,&q);
    runtime_reaction_playing=false;active_cpu=saved;
    if(!ok)runtime_reaction.reaction.callback_failed=true;
    c->r[0]=0;return ok;
}
static void runtime_reaction_play_hook(Cpu *c) {
    if(!runtime_reaction.reaction.active || c->r[0]!=engine.native.actor || runtime_reaction_playing) {
        forward_original(c,MAIN+0xafda4);return;
    }
    float blend,start;memcpy(&blend,c->simd,4);memcpy(&start,c->simd+4,4);
    runtime_reaction_play(c,c->r[1],(int)blend,(int)start,c->r[2]);
}
static void runtime_reaction_model_hook(Cpu *c) {
    if(!runtime_reaction.reaction.active || c->r[0]!=engine.native.actor || runtime_reaction_playing || c->r[1]) {
        forward_original(c,MAIN+0x53a1dc);return;
    }
    float blend,start;memcpy(&blend,c->simd,4);memcpy(&start,c->simd+4,4);
    runtime_reaction_play(c,c->r[2],(int)blend,(int)start,c->r[3]);
}
/* Reuse WaterAbyssal's native request/owner reference and draw consumers.
 * Source handles are the real native parent, never a fabricated ready ID. */
static bool runtime_fx_alive_parent(unsigned p) {
    if(!span(p,344) || read32(p)!=MAIN+0x1731578)return dmcap_false(__FILE__,__func__,__LINE__);
    unsigned life=read32(p+12)&7u;return life==1 || life==2;
}
static bool runtime_fx_live(unsigned p) {
    return runtime_fx_alive_parent(p) && read32(p+48)!=2;
}
static void runtime_fx_track_stopping(unsigned p) {
    if(!runtime_fx_alive_parent(p))return;
    for(unsigned i=0;i<MH3U_FX_MAX_ACTIVE;i++)
        if(runtime_fx.slots[i].active && runtime_fx.slots[i].handle==p)return;
    unsigned free_slot=128;
    for(unsigned i=0;i<128;i++) {
        if(runtime_fx_stopping[i]==p)return;
        if(!runtime_fx_stopping[i] || !runtime_fx_alive_parent(runtime_fx_stopping[i])) {
            runtime_fx_stopping[i]=0;
            if(free_slot==128)free_slot=i;
        }
    }
    if(free_slot<128)runtime_fx_stopping[free_slot]=p;
}
static bool runtime_fx_set_shell_flag(unsigned parent) {
    if(!parent)return true;
    /* GU native 0x4a1e30..0x4a1e40: parent->vt[0xd4](parent, 0x10) (0x434fc)
     * sets parent+0x1a0 |= 0x10 so uMhEffectEfl::init defers attach eval. */
    unsigned fn=read32(read32(parent)+0xd4),result=0;
    if(fn<MAIN)return dmcap_false(__FILE__,__func__,__LINE__);
    unsigned args[]={parent,0x10u};
    return runtime_native(fn-MAIN,args,2,&result);
}
static bool runtime_fx_sync_position(unsigned parent,const float pos[3]) {
    /* parent+0x50 is sEffectAttachInfo (+0x20 = parent+0x70);
     * parent+0x80 is sEffectParam (+0xb0 = parent+0x130, copied to draw+0x40
     * at 0x32ab50 when 0x329908 spawns child uMhEffectEfl on tick 0). */
    memcpy((void*)(GB+parent+0x70),pos,12);
    memcpy((void*)(GB+parent+0x130),pos,12);
    for(unsigned j=0;j<2;j++) {
        unsigned draw=read32(parent+0x150+4*j);
        if(draw) {
            memcpy((void*)(GB+draw+0x240),pos,12);
            if(u8(draw+0x370))memcpy((void*)(GB+draw+0x330),pos,12);
        }
    }
    memcpy((void*)(GB+runtime_scratch+432),pos,12);
    unsigned args[]={parent,runtime_scratch+432,0},result;
    return runtime_native(0x32a45c,args,3,&result);
}
/* 32AB50/32AB80 consume the delayed merged request, while327608 caches
 * world TRS separately. Synchronize both producers before native postMove. */
static bool runtime_fx_sync_components(unsigned parent,const float pos[3],
        const float degrees[3],const float scale[3]) {
    float radians[3];for(unsigned k=0;k<3;k++)radians[k]=degrees[k]*.017453292519943295f;
    memcpy((void*)(GB+parent+0xa0),degrees,12);
    memcpy((void*)(GB+parent+0xb0),scale,12);
    put32(parent+0x84,read32(parent+0x84)|0x40000002u);
    for(unsigned j=0;j<2;j++) {
        unsigned draw=read32(parent+0x150+4*j);
        if(!draw)continue;
        memcpy((void*)(GB+draw+0x60),scale,12);
        if(u8(draw+0x370)) {
            memcpy((void*)(GB+draw+0x320),scale,12);
            memcpy((void*)(GB+draw+0x340),radians,12);
        }
    }
    memcpy((void*)(GB+runtime_scratch+432),degrees,12);
    unsigned rotate[]={parent,runtime_scratch+432,0},result;
    return runtime_native(0x32a4c4,rotate,3,&result) && runtime_fx_sync_position(parent,pos);
}
static bool runtime_fx_sync_transform(unsigned parent,const float matrix[16],
        const float local[3],const float multiplier[3]) {
    float basis[16],scale[3],pos[3];memcpy(basis,matrix,64);
    for(unsigned axis=0;axis<3;axis++) {
        float length=sqrtf(fmaf(matrix[axis*4],matrix[axis*4],
            fmaf(matrix[axis*4+1],matrix[axis*4+1],matrix[axis*4+2]*matrix[axis*4+2])));
        if(!(length>0))return dmcap_false(__FILE__,__func__,__LINE__);
        scale[axis]=length*(multiplier?multiplier[axis]:1.f);
        for(unsigned k=0;k<3;k++)basis[axis*4+k]/=length;
    }
    for(unsigned k=0;k<3;k++)pos[k]=matrix[12+k]+(local?
        fmaf(local[0],matrix[k],fmaf(local[1],matrix[4+k],local[2]*matrix[8+k])):0.f);
    memcpy((void*)(GB+runtime_scratch+16),basis,64);
    unsigned convert[]={runtime_scratch+80,runtime_scratch+16},result;
    if(!runtime_native(0x7c6778,convert,2,&result))return dmcap_false(__FILE__,__func__,__LINE__);
    float radians[3],degrees[3];memcpy(radians,(void*)(GB+runtime_scratch+80),12);
    for(unsigned k=0;k<3;k++)degrees[k]=radians[k]*57.29577951308232f;
    return runtime_fx_sync_components(parent,pos,degrees,scale);
}
static bool runtime_fx_poll(void) {
    unsigned manager=read32(MAIN+0x2126a64),effects=read32(MAIN+0x188a0d4),result;
    if(!manager || !effects || runtime_fx_closing)return dmcap_false(__FILE__,__func__,__LINE__);
    if(!runtime_fx_resource) {
        const char path[]="miralis\\fx\\bank";
        memcpy((void*)(GB+runtime_scratch+384),path,sizeof path);
        unsigned fn=read32(read32(manager)+0x30);
        unsigned args[]={manager,MAIN+0x1889fdc,runtime_scratch+384,1};
        if(fn<MAIN || !runtime_native(fn-MAIN,args,4,&runtime_fx_resource) || !runtime_fx_resource)return dmcap_false(__FILE__,__func__,__LINE__);
    }
    if(read32(runtime_fx_resource)!=MAIN+0x175261c ||
       (u8(runtime_fx_resource+0x50)&0x51)!=1)return dmcap_false(__FILE__,__func__,__LINE__);
    if(!runtime_fx_bank) {
        unsigned args[]={effects,runtime_fx_resource};
        if(!runtime_native(0x3268d8,args,2,&result) || !result)return dmcap_false(__FILE__,__func__,__LINE__);
        /* 3268D8 also returns manager+6C's fallback on a full pool.
         * Its index is FFFFFFFF; a nonzero pointer alone is not acceptance.
         * Release this request's reference and leave it pending for retry. */
        unsigned index=read32(result+4);
        if(index>=read32(effects+0x5c) ||
           read32(read32(effects+0x60)+4*index)!=runtime_fx_resource) {
            unsigned release[]={effects,result};
            runtime_native(0x326c78,release,2,&result);
            return dmcap_false(__FILE__,__func__,__LINE__);
        }
        runtime_fx_bank=result;
    }
    return true;
}
static uint32_t runtime_fx_owner(void *context,uint32_t actor) {
    (void)context;unsigned fn=read32(read32(actor)+0x130),result=0;
    if(fn>=MAIN)runtime_native(fn-MAIN,&actor,1,&result);
    return result;
}
static const DireEffectSelector *runtime_effect_entry(unsigned bank,unsigned selector) {
    const DireEffectSelector *table=NULL;unsigned count=0;
    if(bank==3){table=dire_effect_selectors;count=sizeof dire_effect_selectors/sizeof *table;}
    else if(bank==36){table=dire_common_effect_selectors;count=sizeof dire_common_effect_selectors/sizeof *table;}
    for(unsigned i=0;i<count;i++)if(table[i].selector==selector)return table+i;
    return NULL;
}
static uint32_t runtime_fx_spawn(void *context,uint32_t ref,uint16_t bank,uint16_t selector) {
    const DireRuntimeFxPlacement *placement=context;
    const DireEffectSelector *entry=runtime_effect_entry(bank,selector);
    if(!entry || !runtime_fx_poll())return 0;
    unsigned request=runtime_scratch+128,result,parent=0;
    unsigned args[]={request};
    if(!runtime_native(0x40b10,args,1,&result))return 0;
    put32(request+208,ref);put32(request+28,read32(request+28)|3u);
    memcpy((void*)(GB+request+192),placement?placement->point:
        resident.actor.update.flow.battle.position,12);
    put32(request+204,0);
    if(placement && placement->oriented) {
        /* Same native request rotation transport as ceadeus_attack_fx.h. */
        put32(request+20,read32(request+20)|2u);
        memcpy((void*)(GB+request+48),placement->degrees,12);put32(request+60,0);
    }
    /* Source descriptor multiplier is independent of its scene-colour kind.
     * PEL already contains the source group mask; do not shift it again. */
    put32(request+20,read32(request+20)|0x40000000u);
    for(unsigned i=0;i<3;i++) {
        float scale=entry->scale*(placement?placement->scale[i]:1.f);
        memcpy((void*)(GB+request+64+4*i),&scale,4);
    }
    put32(request+76,0);
    unsigned post[]={engine.native.actor,runtime_fx_bank,2,entry->record_id,request,0};
    bool ok=runtime_native(0x53b500,post,6,&parent);
    bool cleaned=runtime_native(0x40b50,args,1,&result);
    return ok && cleaned?parent:0;
}
static bool runtime_fx_remove(unsigned parent) {
    if(!span(parent,344) || read32(parent)!=MAIN+0x1731578)return true;
    unsigned life=read32(parent+12)&7u;
    if(life!=1 && life!=2)return true;
    /*427E0..427F0: A4 pauses children; only the subsequent virtual40
     * unregisters/releases them. State30=2 alone is NOT a pool return. */
    unsigned result,args[]={parent,1},fn=read32(read32(parent)+0x40);
    return runtime_native(0x32a400,args,2,&result) && fn>=MAIN &&
        runtime_native(fn-MAIN,&parent,1,&result);
}
static void runtime_fx_stop(void *context,uint32_t parent) {
    (void)context;runtime_fx_remove(parent);
}
static const Mh3uFxOps runtime_fx_ops={runtime_fx_owner,runtime_fx_spawn,runtime_fx_stop};
static unsigned runtime_fx_emit_world_owned(const DireRuntimeFxPlacement *placement,
        unsigned owner,uint16_t bank,uint16_t selector) {
    unsigned parent=mh3u_fx_emit_owned(&runtime_fx,&runtime_fx_ops,(void*)placement,
        owner,bank,selector);
    if(parent)return parent;
    /* Fallback when 32 active slots are saturated during dense intro/rain barrages:
     * still require a real owner ref and track in runtime_fx_stopping for teardown. */
    unsigned ref=runtime_fx_owner(NULL,owner);
    if(!ref)return 0;
    parent=runtime_fx_spawn((void*)placement,ref,bank,selector);
    if(parent)runtime_fx_track_stopping(parent);
    return parent;
}
static bool runtime_fx_visibility(unsigned parent,float alpha) {
    unsigned draw=read32(parent+336),result;
    if(!draw)return true; /* native parent accepted, draw is still pending */
    if(!in_call)return call(0x9bcd00,&draw,1,&alpha,1,&result);
    if(!active_cpu)return dmcap_false(__FILE__,__func__,__LINE__);
    uint32_t saved;memcpy(&saved,active_cpu->simd,4);
    memcpy(active_cpu->simd,&alpha,4);
    bool ok=runtime_native(0x9bcd00,&draw,1,&result);
    memcpy(active_cpu->simd,&saved,4);return ok;
}
static bool runtime_fx_tick(void) {
    bool classified=false,underwater=false;
    for(unsigned i=0;i<MH3U_FX_MAX_ACTIVE;i++) {
        Mh3uFxRecord *p=&runtime_fx.slots[i];
        if(!p->active)continue;
        /* Source handles cease to resolve while the native parent stops.
         * Native task/destructor still owns its resource and admission refs. */
        if(!runtime_fx_alive_parent(p->handle)) {
            *p=(Mh3uFxRecord){0};runtime_fx_flags[i]=runtime_fx_bones[i]=0;
            continue;
        }
        /* Move state==2 tail-stopping parents to runtime_fx_stopping so active
         * tracker slots stay free while teardown still destroys them cleanly. */
        if(!runtime_fx_live(p->handle)) {
            unsigned h=p->handle;
            *p=(Mh3uFxRecord){0};runtime_fx_flags[i]=runtime_fx_bones[i]=0;
            runtime_fx_track_stopping(h);
            continue;
        }
        if(runtime_fx_bones[i]) {
            float matrix[16];
            if(runtime_fx_bones[i]==0x10000u) {
                if(!engine_native_read(NULL,engine.native.actor+0xb0,matrix,64))return dmcap_false(__FILE__,__func__,__LINE__);
            } else if(!dire_engine_aim_native_bone(&engine.aim,runtime_fx_bones[i]-1,matrix))return dmcap_false(__FILE__,__func__,__LINE__);
            if(!runtime_fx_sync_transform(p->handle,matrix,runtime_fx_local[i],runtime_fx_local_scale[i]))return dmcap_false(__FILE__,__func__,__LINE__);
        }
        /* Source236F740 treats210 bit16 as draw ENABLE. The private
         * marker records that054 owns this bit; ordinary FX do not.
         * Reapply at the real tick so a pending native draw receives it. */
        float alpha=(runtime_fx_flags[i]&0x1000000u)?
            ((runtime_fx_flags[i]&16u)?1.f:0.f):1.f;
        if(runtime_fx_flags[i]&0x8000u) {
            if(!classified) {
                if(!runtime_camera_underwater(&underwater))return dmcap_false(__FILE__,__func__,__LINE__);
                classified=true;
            }
            if(!underwater)alpha=0;
        }
        if((runtime_fx_flags[i]&0x1008000u) &&
           !runtime_fx_visibility(p->handle,alpha))return dmcap_false(__FILE__,__func__,__LINE__);
    }
    return true;
}
static void runtime_fx_close(void) {
    runtime_fx_closing=true;
    /* Release children through virtual40 before dropping our references.
     * The original scheduler retains responsibility for420DC/4201C. */
    unsigned result;
    for(unsigned i=0;i<MH3U_FX_MAX_ACTIVE;i++)if(runtime_fx.slots[i].active) {
        runtime_fx_stop(NULL,runtime_fx.slots[i].handle);
        runtime_fx.slots[i]=(Mh3uFxRecord){0};runtime_fx_flags[i]=runtime_fx_bones[i]=0;
    }
    for(unsigned i=0;i<128;i++)if(runtime_fx_stopping[i]) {
        runtime_fx_stop(NULL,runtime_fx_stopping[i]);
        runtime_fx_stopping[i]=0;
    }
    if(runtime_fx_bank) {
        unsigned args[]={read32(MAIN+0x188a0d4),runtime_fx_bank};
        if(!runtime_native(0x326c78,args,2,&result))return;
        runtime_fx_bank=0;
    }
    if(runtime_fx_resource) {
        if(!runtime_native(0x887660,&runtime_fx_resource,1,&result))return;
        runtime_fx_resource=0;
    }
    runtime_fx_closing=false;
}
static void runtime_fx_destroy_hook(Cpu *c) {
    unsigned parent=c->r[0];bool tracked=false;
    for(unsigned i=0;i<MH3U_FX_MAX_ACTIVE;i++)if(runtime_fx.slots[i].active && runtime_fx.slots[i].handle==parent) {
        runtime_fx.slots[i]=(Mh3uFxRecord){0};runtime_fx_flags[i]=runtime_fx_bones[i]=0;tracked=true;
    }
    for(unsigned i=0;i<128;i++)if(runtime_fx_stopping[i]==parent) {
        runtime_fx_stopping[i]=0;tracked=true;
    }
    forward_original(c,MAIN+0x4201c);
    if(tracked && runtime_fx_closing) {
        Cpu *old=active_cpu;active_cpu=c;runtime_fx_close();active_cpu=old;
    }
}
/*2135E78's type2 query precedes type1. Use the native segment solver,
 * preserving its real constructor, result and world coordinates. Attributes
 * are decoded before1815A4, which packs them for GU actors. */
static bool runtime_shell_segment(const float previous[3],const float current[3],
        unsigned area,float point[3],unsigned *category,unsigned *attributes) {
    if(!active_cpu || area>=32)return dmcap_false(__FILE__,__func__,__LINE__);
    unsigned saved_sp=active_cpu->r[13],storage=(saved_sp-1024)&~15u;
    if(!span(storage,1024))return dmcap_false(__FILE__,__func__,__LINE__);
    uint8_t saved[1024];memcpy(saved,(void*)(GB+storage),1024);
    active_cpu->r[13]=storage;
    unsigned filter=storage+64,hit=storage+288,segment=storage+480,result;
    float line[8]={previous[0],previous[1],previous[2],0,
        current[0],current[1],current[2],0};
    memcpy((void*)(GB+segment),line,sizeof line);
    *category=*attributes=0;bool ok=true;
    for(unsigned type=2;type && ok;type--) {
        unsigned construct[]={filter,0x7fffffff,0x3fffffff,0,0,0,10,0,1,1,0,1};
        /* Installed m62 SBC groups cleared source bit 0x40000000 (inversion);
         * mirror that inversion on the query mask, just like dire_engine_wall_native.h
         * and runtime_route_select, so C47EF4 evaluates 0x400 in source EXCLUDE mode. */
        unsigned configure[]={filter,type,0x400u^0x40000000u,1u<<area,1};
        unsigned query[]={read32(MAIN+0x21270e0),segment,0,hit,filter};
        ok=query[0] && runtime_native(0xc178c0,construct,12,&result) &&
            runtime_native(0xc17aa0,configure,5,&result) &&
            runtime_native(0xc1c3b8,&hit,1,&result) &&
            runtime_native(0xc33cac,query,5,&result);
        bool found=ok && result!=0;
        if(found) {
            unsigned custom=read32(hit+0x34),dynamic=read32(hit+0x18);
            if(custom) {
                unsigned group=read32(hit+0x40);
                unsigned words[5];
                ok=group && engine_native_read(NULL,group,words,sizeof words) &&
                    dire_engine_query_source_words(engine_native_read,NULL,hit,words);
                if(ok)*attributes=words[1];
            } else if(dynamic)ok=false;
            else {
                unsigned args[]={hit,0};
                ok=runtime_native(0xc1c26c,args,2,attributes);
            }
            if(ok){memcpy(point,(void*)(GB+hit+0x70),12);*category=type==2?1:2;}
        }
        unsigned ignored;
        if(!runtime_native(0xc1bb28,&hit,1,&ignored) ||
           !runtime_native(0xc179e4,&filter,1,&ignored))ok=false;
        if(found)break;
    }
    active_cpu->r[13]=saved_sp;memcpy((void*)(GB+storage),saved,1024);
    return ok;
}
static bool runtime_shell005_effect(DireShell001Runtime *slot,unsigned selector,
        const float point[3],unsigned *out) {
    DireRuntimeFxPlacement placement={.point={point[0],point[1],point[2]},.scale={1,1,1}};
    /* Attached flight FX (out!=NULL) follows slot->shell; world splash/impact
     * FX (out==NULL) must be owned by the monster actor so 0x4a247c shell
     * destruction does not kill the explosion 1 frame later via 0x4327c. */
    unsigned owner=out?slot->shell:slot->source.launch.owner;
    unsigned parent=out?mh3u_fx_emit_owned(&runtime_fx,&runtime_fx_ops,&placement,
        owner,(uint16_t)(resident.actor.update.sound_owner+3),selector):
        runtime_fx_emit_world_owned(&placement,owner,
            (uint16_t)(resident.actor.update.sound_owner+3),selector);
    if(host_log)host_log("[DireBreathFx] shell=%08x kind=%u selector=%u parent=%08x owner=%08x xyz=(%.3f,%.3f,%.3f)\n",
        slot->shell,slot->source.launch.kind,selector,parent,owner,point[0],point[1],point[2]);
    if(out)*out=parent?parent:UINT32_MAX;
    if(!parent)return true; /* original invalid handle is an allocation result */
    if(out && !runtime_fx_set_shell_flag(parent))return dmcap_false(__FILE__,__func__,__LINE__);
    return runtime_fx_sync_position(parent,point);
}
static bool runtime_shell005_vectors(DireShell001Runtime *slot) {
    DireShell005 *s=&slot->projectile;DireShell054Flight *f=&s->flight;
    slot->source.time=s->elapsed;slot->source.previous_time=s->previous_elapsed;
    return dire_shell054_native_endpoints(slot->native,slot->shell,f) &&
        dire_shell001_runtime_sync(slot);
}
static bool runtime_shell005_init(DireShell001Runtime *slot) {
    if(slot->projectile.flight.kind!=slot->source.launch.kind)return dmcap_false(__FILE__,__func__,__LINE__);
    return runtime_shell005_vectors(slot) &&
        runtime_shell005_effect(slot,16,slot->projectile.flight.position,&slot->projectile.effect);
}
static void runtime_shell005_close(DireShell001Runtime *slot) {
    if(slot->family!=5)return;
    runtime_fx_stop(NULL,slot->projectile.effect);
    slot->projectile.effect=UINT32_MAX;
}
static bool runtime_shell005_finish(DireShell001Runtime *slot,float linger) {
    DireShell005 *s=&slot->projectile;
    runtime_fx_stop(NULL,s->effect);s->effect=UINT32_MAX;
    s->phase=2;s->flight.remaining=s->flight.previous_remaining=linger;
    return true;
}
/*2131218(mask22) collects a vertical column, not distance to the water.
 * Reuse the installed raw-scene callbacks and native ray construction.
 * This callback can run under the native shell scheduler's guest invocation. */
static bool runtime_scene_column(const float point[3],unsigned area,DireQueryNative *out) {
    if(!active_cpu || scene_query || area>=32)return dmcap_false(__FILE__,__func__,__LINE__);
    DireQueryNative query=engine.query_native;
    /* The ray only needs the established actor transport's write callback.
     * FX may precede child-root streaming; do not depend on shell poll's
     * later initialization of runtime_shell_native. Decoding retains the
     * actual callback Cpu through engine_scene_hit_hook. */
    query.native=&engine.native;query.manager=read32(MAIN+0x21270e0);
    query.active=true;query.upper=query.prepared=query.failed=false;query.count=query.seen=0;
    memset(query.hits,0,sizeof query.hits);memcpy(query.start,point,12);
    if(!query.manager || !dire_engine_query_native_top(&query,&query.start[1]))return dmcap_false(__FILE__,__func__,__LINE__);
    unsigned saved_sp=active_cpu->r[13],storage=(saved_sp-32)&~15u,result;
    if(!span(storage,32))return dmcap_false(__FILE__,__func__,__LINE__);
    uint8_t saved[32];memcpy(saved,(void*)(GB+storage),32);
    memcpy((void*)(GB+storage),query.start,12);active_cpu->r[13]=storage;
    scene_query=&query;scene_query_thread=active_cpu->thread;
    unsigned args[]={query.manager,storage,0,area,0,0,0,0,0};
    bool ok=runtime_native(0x1819b8,args,9,&result);
    scene_query=NULL;scene_query_thread=NULL;active_cpu->r[13]=saved_sp;
    memcpy((void*)(GB+storage),saved,32);
    if(!ok || !query.prepared || query.failed)return dmcap_false(__FILE__,__func__,__LINE__);
    *out=query;return true;
}
static bool runtime_shell005_near(const float point[3],unsigned area,bool *found) {
    DireQueryNative query;
    if(!runtime_scene_column(point,area,&query))return dmcap_false(__FILE__,__func__,__LINE__);
    *found=false;
    for(unsigned i=0;i<query.count;i++) {
        const DireQueryHit *h=query.hits+i;
        unsigned attributes=h->attribute[0]?h->attribute[0]:0x20;
        if(h->valid && (attributes&0x22)){*found=true;break;}
    }
    return true;
}
/*227EA94 ->2135D4C ->2123114: classify the current camera's own column.
 * Unlike the monster query this call has NO water/other output pointers;
 * source2135330 therefore excludes only10, retaining water4 and2000.
 * Keep this classification out of the actor's floor/height state. */
static bool runtime_camera_underwater(bool *underwater) {
    *underwater=false;
    unsigned manager=read32(MAIN+0x2126504),camera=manager?read32(manager+0x54):0;
    if(!camera)return true;
    float eye[3];memcpy(eye,(void*)(GB+camera+0x40),sizeof eye);
    unsigned area;
    if(!runtime_native(0x4971c,NULL,0,&area))return dmcap_false(__FILE__,__func__,__LINE__);
    DireQueryNative query;
    if(!runtime_scene_column(eye,area,&query))return dmcap_false(__FILE__,__func__,__LINE__);
    unsigned category=0;float floor=0,threshold=eye[1]+50.f;bool accepted=false;
    for(unsigned i=0;i<query.count;i++) {
        const DireQueryHit *h=query.hits+i;
        unsigned attributes=h->attribute[0]?h->attribute[0]:0x20;
        if(!h->valid || !(attributes&0xffef))continue;
        if(accepted && !(!(h->y>threshold) && (threshold<floor || floor<h->y)))continue;
        floor=h->y;category=attributes;accepted=true;
    }
    *underwater=accepted && (category&7) && eye[1]<0;
    return true;
}
static bool runtime_shell005_step(DireShell001Runtime *slot,bool owner_valid) {
    DireShell005 *s=&slot->projectile;DireShell054Flight *f=&s->flight;
    unsigned args[]={slot->shell,0},result;float dt;
    if(!slot->read(NULL,slot->shell+0x1c,&dt,4))return dmcap_false(__FILE__,__func__,__LINE__);
    if(!owner_valid || s->phase==3) {
        runtime_fx_stop(NULL,s->effect);s->effect=UINT32_MAX;
        slot->source.phase=3;slot->source.live=0;
        return runtime_native(0x4a2a50,args,2,&result) &&
            runtime_native(0x4a247c,args,1,&result);
    }
    if(s->phase==2) {
        /*27CDFA0..D0 ->27CEA14:67/69/76 clear and enter3 immediately.
         * The25/10 value set by contact/expiry is NOT a phase2 delay. */
        if(!runtime_native(0x4a2a50,args,2,&result))return dmcap_false(__FILE__,__func__,__LINE__);
        s->phase=3;slot->source.phase=3;slot->source.live=0;
        return true;
    }
    f->previous_remaining=f->remaining;f->remaining-=dt*.5f;
    if(f->remaining<0) {
        /*27C3300..36D4 moves into the original10-clock removal phase. */
        if(!runtime_shell005_finish(slot,10))return dmcap_false(__FILE__,__func__,__LINE__);
    } else {
        if(!runtime_native(0x4a2a34,args,2,&result))return dmcap_false(__FILE__,__func__,__LINE__);
        memcpy(f->previous,f->position,12);
        bool hunter=u8(slot->shell+0x13ae)!=255;
        unsigned category=0,attributes=0;float point[3];
        memcpy(point,f->position,12);
        if(!hunter) {
            dire_shell054_integrate(f,dt);
            if(!runtime_shell_segment(f->previous,f->position,s->area,point,&category,&attributes))return dmcap_false(__FILE__,__func__,__LINE__);
        }
        if(hunter || category) {
            /*76's own27CAB28 does not emit67's impact FX or child71. */
            if(f->kind==76) {
                memcpy(f->position,point,12);
                if(!runtime_shell005_finish(slot,25))return dmcap_false(__FILE__,__func__,__LINE__);
            } else if(f->kind==69) {
                /*27C2F34: actual2187850 ctor is uShell003, not006.
                 * Stage14 has water;27AE584 classifies the shell's own Y. */
                memcpy(f->position,point,12);
                if(!runtime_shell005_finish(slot,25))return dmcap_false(__FILE__,__func__,__LINE__);
                bool underwater=f->position[1]<0;
                DireRuntimeFxPlacement placement={.point={point[0],point[1],point[2]},
                    .scale={3.375f,3.375f,3.375f}};
                runtime_fx_emit_world_owned(&placement,slot->source.launch.owner,
                    (uint16_t)(resident.actor.update.sound_owner+3),underwater?112:37);
                /* Source reads generated colliderB4, not requestA6=FFFF.
                 * Both children share the accepted parent's native serial. */
                DireShell001Launch child={s->owner,22,s->area,read16(slot->shell+0x13dc),{0,0,0}};
                memcpy(child.position,point,12);
                if(underwater) {
                    if(!engine.common_pose.ready)return dmcap_false(__FILE__,__func__,__LINE__);
                    runtime_shell001_factory.pending_scale=
                        engine.common_pose.base_scale*engine.common_pose.scale_rate/2.f*3.375f;
                    if(!dire_shell_native_submit(&runtime_shell001_factory,&child,3,&result))return dmcap_false(__FILE__,__func__,__LINE__);
                }
                child.kind=82;
                if(!dire_shell001_native_submit(&runtime_shell001_factory,&child,&result))return dmcap_false(__FILE__,__func__,__LINE__);
            } else {
                bool surface_found=false;
                if(category==2 && !runtime_shell005_near(point,s->area,&surface_found))return dmcap_false(__FILE__,__func__,__LINE__);
                if(category==2 && !surface_found && (attributes&4) && !s->wet) {
                    bool underwater;
                    if(!runtime_camera_underwater(&underwater))return dmcap_false(__FILE__,__func__,__LINE__);
                    s->wet=1;s->elapsed=s->previous_elapsed=0;
                    /*27CA350..488 retains the integrated flight position,
                     * attack and owner. Only the entry FX uses contactY-8. */
                    if(underwater)point[1]-=8.f;
                    if(!runtime_shell005_effect(slot,underwater?39:3,point,NULL))return dmcap_false(__FILE__,__func__,__LINE__);
#ifdef DIRE_RUNTIME_SHELL_WATER_OBSERVER
                    DIRE_RUNTIME_SHELL_WATER_OBSERVER(slot->shell,underwater?39:3,point);
#endif
                } else {
                    memcpy(f->position,point,12);
                /*27AE584: original stage14 has water; shellY<0 selects66.
                 * Branch1 ordinary surface contact has no64/66 emission. */
                    if((hunter || category==1) &&
                       !runtime_shell005_effect(slot,f->position[1]<0?66:64,point,NULL))return dmcap_false(__FILE__,__func__,__LINE__);
                    if(!runtime_shell005_finish(slot,25))return dmcap_false(__FILE__,__func__,__LINE__);
                    if(!hunter) {
                        DireShell001Launch child={s->owner,71,s->area,s->serial,{0,0,0}};
                        memcpy(child.position,point,12);
                        if(!runtime_shell005_effect(slot,20,point,NULL) ||
                           !dire_shell001_native_submit(&runtime_shell001_factory,&child,&result))return dmcap_false(__FILE__,__func__,__LINE__);
                    }
                }
            }
        }
        s->previous_elapsed=s->elapsed;s->elapsed+=dt*.5f;
    }
    if(!runtime_shell005_vectors(slot))return dmcap_false(__FILE__,__func__,__LINE__);
    if(runtime_fx_live(s->effect)) {
        if(!runtime_fx_sync_position(s->effect,f->position))return dmcap_false(__FILE__,__func__,__LINE__);
    }
    return runtime_native(0x4a2360,args,1,&result);
}
/* Private source SRQR, with native asynchronous retain/release. A missing
 * sound is the original allocation result, never a source-action failure. */
static bool runtime_audio_poll(void) {
    unsigned manager=read32(MAIN+0x2126a64),type=0;
    if(!manager)return dmcap_false(__FILE__,__func__,__LINE__);
    if(!runtime_audio_resource) {
        const char path[]="miralis\\audio\\combat";
        memcpy((void*)(GB+runtime_scratch+384),path,sizeof path);
        unsigned fn=read32(read32(manager)+0x30);
        if(!runtime_native(0xb68308,NULL,0,&type) || !type || fn<MAIN)return dmcap_false(__FILE__,__func__,__LINE__);
        unsigned args[]={manager,type,runtime_scratch+384,1};
        if(!runtime_native(fn-MAIN,args,4,&runtime_audio_resource) || !runtime_audio_resource)return dmcap_false(__FILE__,__func__,__LINE__);
    }
    return (read32(runtime_audio_resource+0x50)&17u)==1;
}
static bool runtime_audio_world(void *context,unsigned request,const float *point) {
    unsigned owner=context?*(unsigned*)context:engine.native.actor;
    unsigned manager=read32(MAIN+0x1896f5c),result;
    if(request==UINT32_MAX || !manager || !runtime_audio_poll())return true;
    memcpy((void*)(GB+runtime_scratch+432),point,12);
    unsigned args[]={manager,11,runtime_audio_resource,request,owner,runtime_scratch+432,owner};
    return runtime_native(0x4ee980,args,7,&result);
}
static bool runtime_listener_underwater(void) {
    unsigned stage=read32(MAIN+0x188ca48);
    if(!stage || u8(stage+0x49)==0)return dmcap_false(__FILE__,__func__,__LINE__);
    unsigned registry=read32(MAIN+0x1885b58),hunter=0;
    if(!registry)return dmcap_false(__FILE__,__func__,__LINE__);
    unsigned args[]={registry,0};
    if(!runtime_native(0x274ce4,args,2,&hunter) || !hunter)return dmcap_false(__FILE__,__func__,__LINE__);
    return u8(hunter+0x2505)==2;
}
static void runtime_mss_command_hook(Cpu *c) {
    unsigned slot=c->r[0],comp=c->r[1],cmd=c->r[2];
    if(!comp || !cmd || u8(cmd+1)!=1 || slot>4) {
        forward_original(c,MAIN+0x4d74f8);return;
    }
    unsigned owner=read32(comp+356);
    if(!target(owner)) {
        forward_original(c,MAIN+0x4d74f8);return;
    }
    /* Isolate Dire Miralis completely from Fatalis SRQR / VIB13 / species offsets. */
    if(!managed(owner)) {
        c->r[0]=0;return;
    }
    unsigned channel=read32(comp+48+4*slot);
    if(channel>4){c->r[0]=0;return;}
    unsigned sel=read32(comp+336+4*channel);
    unsigned res=sel?read32(sel+100):0;
    if(!res || u8(res+11)!=1){c->r[0]=0;return;}
    unsigned op=u8(cmd),argc=u8(cmd+2);
    unsigned p=cmd+4*argc+4;
    Cpu *old=active_cpu;active_cpu=c;
    if(op==0x40u) {
        /* 3U 020C6094 & uEm075::virtual_79 (025D2168): query 73 = underwater mode==2. */
        unsigned query=read32(p),cond=read32(p+4),skip=read32(p+8);
        unsigned val=(query==73u)?(resident.actor.update.flow.battle.phase.mode==2u?1u:0u):0u;
        bool do_skip=(val==0u)?(cond==1u):(cond==0u);
        if(do_skip) {
            put32(comp+360,0);
            put32(comp+364,skip);
            put32(comp+12,read32(comp+12)|8u);
        }
        c->r[0]=val;active_cpu=old;return;
    }
    int sound_id=-1;unsigned bone=0xffffu;
    if(op==0x5cu || op==0x62u) {
        /* 3U 020B9770: op 92/98 pick water vs land request ID for listener state. */
        int16_t id_land=(int16_t)read16(p),id_water=(int16_t)read16(p+2);
        bone=read16(p+4);
        sound_id=runtime_listener_underwater()?id_water:id_land;
    } else if(op==0x5eu) {
        /* 3U/GU op 94: optional 3-bit random alternate request ID. */
        int16_t id0=(int16_t)read16(p),id_alt=(int16_t)read16(p+8);
        bone=read16(p+2);
        unsigned rand_en=u8(p+6);
        int8_t p0=(int8_t)u8(p+7),p1=(int8_t)u8(p+10);
        if(rand_en!=1u) {
            sound_id=id0;
        } else {
            unsigned rval=0,rng_arg=MAIN+0x191ebb8;
            if(runtime_native(0x7cc110,&rng_arg,1,&rval)) {
                unsigned roll=rval&7u;
                if((int)roll<(int)p0)sound_id=id0;
                else if((int)roll<(int)p0+(int)p1)sound_id=id_alt;
            }
        }
    } else if(op==0x63u) {
        /* 3U/GU op 99: direct bone-attached sound request. */
        sound_id=(int16_t)read16(p);
        bone=read16(p+2);
    }
    if(sound_id>=0) {
        float pos[3],matrix[16];
        if(bone!=0xffffu && dire_engine_aim_native_bone(&engine.aim,bone,matrix))
            memcpy(pos,matrix+12,12);
        else if(!engine_native_read(NULL,owner+0x40,pos,12))
            memset(pos,0,12);
        runtime_audio_world(&owner,(unsigned)sound_id,pos);
    }
    c->r[0]=0;active_cpu=old;
}
static void runtime_bgm_table_hook(Cpu *c) {
    unsigned species_ptr=c->r[1],has_ptr=c->r[2],id_ptr=c->r[3];
    forward_original(c,MAIN+0x4e60d4);
    if(!species_ptr || !has_ptr || !id_ptr)return;
    if((read16(species_ptr)&255u)!=13u)return;
    uint32_t q=read32(MAIN+0x188ae38),qid=q?read32(q+0xd68):0;
    if(!qid){q=read32(MAIN+0x188ad90);qid=q?read32(q+0xe0):0;}
    uint32_t stage=read32(MAIN+0x188ca48);
    if(!dire_quest_id(qid) || !stage || (read32(stage+0x48)&255u)!=1u)return;
    /* Private quest 298/11497 Dire Miralis battle BGM (3U seq 0x68 MQ_FIGHTLB -> GU bgm_bt 0x9e1). */
    *(uint8_t*)(GB+has_ptr)=1;
    put32(id_ptr,0x9e7u);
    c->r[0]=1;
}
static void runtime_feedback_step(void) {
    if(!runtime_feedback.active)return;
    DireBattleFlow *f=&resident.actor.update.flow;
    bool suppressed=f->category==11 || f->category==14 ||
        (f->category==12 && f->action==255);
    unsigned stage=read32(MAIN+0x188ca48);
    if(suppressed || (stage && u8(stage+0x49)!=u8(engine.native.actor+0x1054))) {
        runtime_feedback_reset();return;
    }
    bool underwater=f->battle.phase.mode==2u;
    float half=engine.motion.frame.dt*0.5f;
    if(half<0.0f)half=0.0f;
    if(runtime_feedback.phase==0) {
        runtime_feedback.phase=1;
        runtime_feedback.intensity=16.0f;
        runtime_feedback.timer=10.0f;
        runtime_feedback.rate=underwater?5.0f:7.0f;
    } else if(runtime_feedback.phase==1) {
        runtime_feedback.timer-=half;
        if(runtime_feedback.timer<=0.0f) {
            runtime_feedback.phase=2;
            runtime_feedback.timer=underwater?30.0f:20.0f;
            runtime_feedback.rate=underwater?2.0f:4.0f;
        } else {
            runtime_feedback.intensity+=runtime_feedback.rate*half;
            if(runtime_feedback.intensity>80.0f)runtime_feedback.intensity=80.0f;
        }
    } else if(runtime_feedback.phase==2) {
        runtime_feedback.timer-=half;
        if(runtime_feedback.timer<=0.0f || runtime_feedback.intensity<=0.0f) {
            runtime_feedback_reset();return;
        }
        if(runtime_feedback.intensity<runtime_feedback.rate)
            runtime_feedback.intensity=0.0f;
        else {
            runtime_feedback.intensity-=runtime_feedback.rate*half;
            if(runtime_feedback.intensity<0.0f)runtime_feedback.intensity=0.0f;
        }
    } else {
        runtime_feedback_reset();return;
    }
    if(runtime_feedback.intensity<=0.0f)return;
    unsigned effect_mgr=read32(MAIN+0x2126554);
    if(!effect_mgr || !runtime_scratch)return;
    unsigned desc_addr=runtime_scratch+128u;
    if(!span(desc_addr,240))return;
    float pos[3],matrix[16];
    if(dire_engine_aim_native_bone(&engine.aim,runtime_feedback.bone,matrix))
        memcpy(pos,matrix+12,12);
    else if(!engine_native_read(NULL,engine.native.actor+0x40,pos,12))
        memset(pos,0,12);
    /* Populate 240-byte uMultiBlurFilter/uRadialBlurFilter descriptor matching
     * GU A855F4 case 0 + 8B8A9C constructor + 3U 25D6E14 (1/1024 blur width). */
    uint32_t d[60];memset(d,0,sizeof d);
    float *df=(float*)d;
    float alpha=(underwater?(100.0f/255.0f):(128.0f/255.0f))*(runtime_feedback.intensity/80.0f);
    d[0]=1u; /* main camera view bit 0 */
    d[3]=0x444d4642u; /* stable owner tag "DMFB" for slot reuse in C63E8C */
    d[4]=1u;
    df[16]=0.5f;df[17]=0.5f; /* mCenter fallback */
    df[20]=pos[0];df[21]=pos[1];df[22]=pos[2]; /* mWPos (3D bone world position) */
    df[24]=1.0f;df[25]=1.0f;df[26]=1.0f;df[27]=alpha; /* mColor */
    df[30]=1.0f;df[31]=1.0f; /* lt=(0,0) rb=(1,1) */
    d[32]=0x01000f02u; /* mode=2 (3D world + distance falloff), 15 samples, blend=0 */
    df[33]=1.0f; /* mBlurStart */
    df[34]=-(runtime_feedback.intensity*0.0009765625f); /* mBlurWidth (-intensity/1024) */
    df[36]=0.0f;df[37]=10000.0f; /* mStartZ, mEndZ */
    df[38]=0.5f;df[39]=1.0f;df[40]=0.5f;df[41]=1.0f; /* mStartH..mEndW */
    df[42]=1.0f;
    df[55]=1.0f;df[56]=1.0f;df[57]=0.0f;
    memcpy((void*)(GB+desc_addr),d,sizeof d);
    unsigned args[]={effect_mgr,desc_addr,0},result=0;
    if(runtime_native(0xb92024,args,3,&result))runtime_feedback.submissions++;
}
/* Source2131218 uses raw source masks and closest-below(pointY+50)
 * selection. It returns pointY on a miss; water and seabed remain distinct. */
static bool runtime_shell054_query(void *context,const float *point,unsigned mask,
        unsigned area,bool *found,float *height) {
    (void)context;DireQueryNative query;
    if(!runtime_scene_column(point,area,&query))return dmcap_false(__FILE__,__func__,__LINE__);
    *found=false;*height=point[1];float threshold=point[1]+50.f;
    for(unsigned i=0;i<query.count;i++) {
        const DireQueryHit *hit=query.hits+i;
        unsigned attributes=hit->attribute[0]?hit->attribute[0]:0x20;
        if(!hit->valid || !(attributes&mask))continue;
        if(!*found || (!(*height<=threshold) && hit->y<=threshold) ||
           (*height<hit->y && hit->y<=threshold))*height=hit->y;
        *found=true;
    }
    return true;
}
static bool runtime_shell054_effect(void *context,const DireShell054Effect *e,
        unsigned *handle,bool *present) {
    DireShell001Runtime *slot=context;
    DireRuntimeFxPlacement placement={.scale={1,1,1}};
    memcpy(placement.point,e->attached?slot->projectile.flight.position:e->value,12);
    if(e->attached) {
        memcpy(placement.scale,e->value,12);placement.oriented=true;
        for(unsigned i=0;i<3;i++)placement.degrees[i]=
            (float)(uint16_t)slot->projectile.flight.angle[i]*(360.f/65536.f);
    }
    /* Source054 already owns BOTH native handles in meteor_scene. The
     * actor's32-slot persistent-effect tracker is a different owner; putting
     * every projectile there prevents later054 initialization/attack arm.
     * Retain the real native attachment/request and source failure behavior. */
    unsigned ref=runtime_fx_owner(NULL,slot->shell);
    unsigned parent=ref?runtime_fx_spawn(&placement,ref,(uint16_t)e->bank,(uint16_t)e->selector):0;
    if(parent && !runtime_fx_set_shell_flag(parent))return dmcap_false(__FILE__,__func__,__LINE__);
    /*236C55C's actual constructor sets210 bit16 at236C77C/798.
     * Mirror that default only after the native consumer accepts this parent,
     * before scene_init applies flags4 or clears16 for a missing shadow floor.
     * A zero mirror would hide every054 effect on its first flags operation. */
    if(parent)slot->meteor_fx_flags[e->attached?0:1]=16u;
    *present=parent!=0;*handle=parent?parent:UINT32_MAX;
    return true;
}
static bool runtime_shell054_flags(void *context,unsigned handle,unsigned set,unsigned clear) {
    DireShell001Runtime *slot=context;
    unsigned handles[]={slot->meteor_scene.attached,slot->meteor_scene.shadow};
    for(unsigned i=0;i<2;i++)if(handles[i]==handle && runtime_fx_live(handle)) {
        unsigned flags=slot->meteor_fx_flags[i]=(slot->meteor_fx_flags[i]|set)&~clear;
        bool underwater=true;
        if((flags&0x8000u) && !runtime_camera_underwater(&underwater))return dmcap_false(__FILE__,__func__,__LINE__);
        return runtime_fx_visibility(handle,(flags&16u) && underwater?1.f:0.f);
    }
    return true; /* native handle may already have retired */
}
static bool runtime_shell054_effect_state(void *context,unsigned handle,bool *present,unsigned *controller) {
    (void)context;*present=runtime_fx_live(handle);
    /* Source1E0 and GU15C are child counts. Native32A034/32A258
     * iterate15C;336 is only the first child pointer and can be pending. */
    *controller=*present?read32(handle+0x15c):0;return true;
}
static bool runtime_shell054_effect_end(void *context,unsigned handle,bool stop) {
    (void)context;
    /*20D8AC0 leaves the native controller tail running,20D8A68 removes.
     * Never turn a tail into setPause(true), or discard a paused child. */
    if(!stop)return runtime_fx_remove(handle);
    unsigned result,args[]={handle,0};
    if(!runtime_fx_live(handle))return true;
    runtime_fx_track_stopping(handle);
    return runtime_native(0x32a400,args,2,&result);
}
static bool runtime_shell054_clear(void *context) {
    DireShell001Runtime *slot=context;
    return dire_shell054_native_clear(slot->native,slot->shell);
}
static bool runtime_shell054_destroy(void *context) {
    DireShell001Runtime *slot=context;unsigned result;
    slot->source.phase=3;slot->source.live=0;
    return runtime_native(0x4a247c,&slot->shell,1,&result);
}
static bool runtime_shell054_sweep(void *context,const float *a,const float *b,unsigned area,
        float *point,bool *found,unsigned *category,unsigned *attributes) {
    (void)context;
    if(!runtime_shell_segment(a,b,area,point,category,attributes))return dmcap_false(__FILE__,__func__,__LINE__);
    *found=*category!=0;return true;
}
static bool runtime_shell054_operation(void *context,DireShell054Command *q) {
    DireShell001Runtime *slot=context;unsigned result,args[]={slot->shell,0};
    switch(q->op) {
    case DS054_BASE_UPDATE:
        slot->source.previous_time=slot->source.time;
        slot->source.time+=*(float*)(GB+slot->shell+0x1c)*.5f;return true;
    case DS054_HIT_PREPARE:return runtime_native(0x4a2a34,args,2,&result);
    case DS054_HIT_LAST:
        q->result[0]=u8(slot->shell+0x13ae);
        q->result[1]=read32(slot->shell+0x1458);return true;
    case DS054_WATER_SOUND: {
        /*20BE50C ->2135DF8 uses ordinary-ground mask1, not water4.
         *21928D0's stage14 branch excludes only area0. This adapter is
         *scoped to the private source-stage14 task, never a general map API. */
        q->result[0]=0;
        if(!slot->source.launch.area || q->point[1]>0.f)return true;
        bool found;float ground;
        if(!runtime_shell054_query(slot,q->point,1,slot->source.launch.area,&found,&ground))return dmcap_false(__FILE__,__func__,__LINE__);
        q->result[0]=found;return true;
    }
    case DS054_SOUND:return runtime_audio_world(&slot->source.launch.owner,q->arg,q->point);
    case DS054_ENVIRONMENT: {
        unsigned manager=read32(MAIN+0x2126504),camera=manager?read32(manager+0x54):0;
        if(!camera)return true;
        if(q->arg>1)return dmcap_false(__FILE__,__func__,__LINE__);
        runtime_impact_camera=(WaterLbgCameraShot){.active=true,
            .remaining=q->arg?20.f:10.f,.previous=q->arg?20.f:10.f};
        memcpy(runtime_impact_camera.position,q->point,12);
        runtime_impact_selector=q->arg;runtime_impact_camera_owner=camera;return true;
    }
    case DS054_ALTERNATE:
        q->result[0]=slot->source.launch.area && slot->projectile.flight.position[1]<0;return true;
    case DS054_EFFECT:case DS054_EFFECT_SCALED: {
        DireRuntimeFxPlacement placement={.point={q->point[0],q->point[1],q->point[2]},
            .scale={q->scalar,q->scalar,q->scalar}};
        /* 3U 0x280B180->0x258A86C: world contact/explosion FX is owned by the
         * monster actor, NOT slot->shell (which retires immediately via 0x4a247c
         * and would trigger GU sEffect::move 0x4327c 1-frame force-kill). */
        unsigned parent=runtime_fx_emit_world_owned(&placement,slot->source.launch.owner,
            (uint16_t)(resident.actor.update.sound_owner+3),(uint16_t)q->arg);
        q->result[0]=parent?parent:UINT32_MAX;return true;
    }
    case DS054_EFFECT_EXTRA:
        for(unsigned i=0;i<MH3U_FX_MAX_ACTIVE;i++)if(runtime_fx.slots[i].active &&
                runtime_fx.slots[i].handle==q->arg)runtime_fx_flags[i]|=(unsigned)q->scalar;
        return runtime_fx_tick();
    case DS054_CHILD: {
        DireShell001Launch launch={slot->source.launch.owner,q->arg,
            slot->source.launch.area,slot->source.launch.serial,{q->point[0],q->point[1],q->point[2]}};
        return dire_shell001_native_submit(&runtime_shell001_factory,&launch,&result);
    }
    case DS054_ORIENT: {
        float horizontal=sqrtf(fmaf(q->point[0],q->point[0],q->point[2]*q->point[2]));
        q->result[0]=(uint16_t)(int)((atan2f(-q->point[1],horizontal)*65536.f)/6.2831854820251465f+.5f);
        q->result[1]=(uint16_t)(int)((atan2f(q->point[0],q->point[2])*65536.f)/6.2831854820251465f+.5f);
        return true;
    }
    case DS054_SHADOW_POSITION:
        if(!runtime_fx_live(q->arg))return true;
        return runtime_fx_sync_position(q->arg,q->point);
    case DS054_END_FRAME:
        return dire_shell054_native_endpoints(slot->native,slot->shell,&slot->projectile.flight) &&
            dire_shell001_runtime_sync(slot) && runtime_native(0x4a2360,args,1,&result);
    }
    return dmcap_false(__FILE__,__func__,__LINE__);
}
static void runtime_shell054_hosts(DireShell001Runtime *slot,DireShell054SceneHost *scene,
        DireShell054FinishHost *finish,bool negative) {
    *scene=(DireShell054SceneHost){slot,resident.actor.update.sound_owner+3,
        slot->source.launch.area,negative,runtime_shell054_query,runtime_shell054_effect,runtime_shell054_flags};
    *finish=(DireShell054FinishHost){slot,runtime_shell054_effect_state,runtime_shell054_effect_end,
        runtime_shell054_clear,runtime_shell054_destroy};
}
static bool runtime_shell054_init(DireShell001Runtime *slot) {
    float matrix[16]={0};bool negative;unsigned seed=0;
    if(!runtime_camera_underwater(&negative))return dmcap_false(__FILE__,__func__,__LINE__);
    if(slot->meteor_launch.kind<2) {
        /*2809D78 samples the live owner matrix inside native construction.
         * Use the shell callback bridge on its actual Cpu, as for endpoints
         * and attack registration below. The ordinary engine bridge rejects
         * recursive non-reaction requests; keep that restriction intact. */
        DireEngineAim aim=engine.aim;
        DireEnginePlayback playback=*aim.playback;
        playback.native=&runtime_shell_native;aim.playback=&playback;
        if(!dire_engine_aim_native_bone(&aim,slot->meteor_launch.bone,matrix))return dmcap_false(__FILE__,__func__,__LINE__);
    }
    /*2809D78 obtains the task RNG at actual construction, even for kind0. */
    if(!runtime_native(0x496f0,NULL,0,&seed))return dmcap_false(__FILE__,__func__,__LINE__);
    DireShell054SceneHost scene;DireShell054FinishHost finish;
    runtime_shell054_hosts(slot,&scene,&finish,negative);
    slot->meteor_scene=(DireShell054Scene){.attached=UINT32_MAX,.shadow=UINT32_MAX};
    slot->meteor_active=(DireShell054Active){0};
    if(!dire_shell054_scene_begin(&slot->meteor_launch,matrix,engine.common_pose.angle,
            (uint16_t)seed,dire_shell054_rotate,NULL,&slot->projectile.flight,&slot->meteor_scene,&scene))return dmcap_false(__FILE__,__func__,__LINE__);
    if(slot->meteor_scene.dead)return runtime_shell054_destroy(slot);
    if(!dire_shell054_native_endpoints(slot->native,slot->shell,&slot->projectile.flight))return dmcap_false(__FILE__,__func__,__LINE__);
    /* Appended private HDS rows12/13; original054 has two rows, not4. */
    unsigned args[]={slot->shell,0,12+dire_shell054_hit_rows[slot->meteor_launch.kind],
        UINT32_MAX,0x1f,2,slot->source.launch.serial},result;float scale=1;
    return runtime_shell_call(NULL,0x4a2790,args,7,&scale,1,&result);
}
static bool runtime_shell054_step(DireShell001Runtime *slot,bool valid) {
    bool negative;float dt;
    if(!slot->source.live)return true;
    if(!runtime_camera_underwater(&negative) || !slot->read(NULL,slot->shell+0x1c,&dt,4))return dmcap_false(__FILE__,__func__,__LINE__);
    DireShell054SceneHost scene;DireShell054FinishHost finish;
    runtime_shell054_hosts(slot,&scene,&finish,negative);
    DireShell054ActiveHost host={slot,valid,dt*.5f,dt,&scene,&finish,
        runtime_shell054_operation,runtime_shell054_sweep};
    if(!dire_shell054_update(&slot->projectile.flight,&slot->meteor_scene,&slot->meteor_active,&host))return dmcap_false(__FILE__,__func__,__LINE__);
    /* Native draw allocation may complete after source scene initialization.
     * Reapply each still-owned handle's authored draw flags at its real tick. */
    if(!runtime_shell054_flags(slot,slot->meteor_scene.attached,0,0) ||
       !runtime_shell054_flags(slot,slot->meteor_scene.shadow,0,0))return dmcap_false(__FILE__,__func__,__LINE__);
    if(runtime_fx_live(slot->meteor_scene.attached)) {
        unsigned parent=slot->meteor_scene.attached;
        /* Native327608 reconsumes cached TRS every postMove. Updating only
         * draw60 /32A4C4 is overwritten by320/340, and pending draws also
         * consume the merged parent request. Keep all producers coherent. */
        float degrees[3],scale3[3];
        for(unsigned i=0;i<3;i++)degrees[i]=
            (float)(uint16_t)slot->projectile.flight.angle[i]*(360.f/65536.f);
        unsigned selector=slot->projectile.flight.kind>=2?0x17:slot->meteor_scene.wet?5:1;
        const DireEffectSelector *entry=runtime_effect_entry(3,selector);
        float scale=(slot->projectile.flight.kind>=2?2.f:1.3f)*(entry?entry->scale:1.f);
        for(unsigned k=0;k<3;k++)scale3[k]=scale;
        if(!runtime_fx_sync_components(parent,slot->projectile.flight.position,degrees,scale3))return dmcap_false(__FILE__,__func__,__LINE__);
    }
    return true;
}
static void runtime_shell054_close(DireShell001Runtime *slot) {
    if(slot->family!=54)return;
    runtime_shell054_effect_end(slot,slot->meteor_scene.attached,false);
    runtime_shell054_effect_end(slot,slot->meteor_scene.shadow,false);
    slot->meteor_scene.attached=slot->meteor_scene.shadow=UINT32_MAX;
}
static bool runtime_shell054_submit(void *context,const DireShell054Launch *meteor) {
    (void)context;unsigned result;
    if(!runtime_shell001_poll())return true;
    DireShell001Launch launch={engine.native.actor,meteor->kind,
        resident.actor.update.flow.battle.area,65535,{0,0,0}};
    /* Native factory uses this for common construction only; source054's
     * initializer samples the live matrix and publishes its actual flight. */
    memcpy(launch.position,meteor->kind<2?resident.actor.update.flow.battle.position:meteor->local,12);
    runtime_shell001_factory.pending_meteor=*meteor;
    return dire_shell_native_submit(&runtime_shell001_factory,&launch,54,&result);
}
static bool runtime_shell054_bone(void *context,unsigned bone,float *point) {
    (void)context;float matrix[16];
    if(!dire_engine_aim_native_bone(&engine.aim,bone,matrix))return dmcap_false(__FILE__,__func__,__LINE__);
    memcpy(point,matrix+12,12);return true;
}
/* Reuse the water project's verified final-camera insertion point. The
 * owner is the current camera, never the enemy's mode or its floor state. */
static void runtime_impact_camera_hook(Cpu *c) {
    unsigned camera=c->r[0];
    if(c->r[14]==MAIN+0x220a8 && runtime_impact_camera.active &&
       runtime_impact_camera_owner==camera && target(engine.native.actor)) {
        Cpu *old=active_cpu;active_cpu=c;
        float step=*(float*)(GB+camera+0x1c)*.5f;
        water_lbg_camera_shot_tick(&runtime_impact_camera,step);
        if(runtime_impact_camera.active && !runtime_intro_active()) {
            float eye[3],target_point[3];unsigned area;
            memcpy(eye,(void*)(GB+camera+0x40),12);
            memcpy(target_point,(void*)(GB+camera+0x60),12);
            bool hit=false;float ground=0;
            bool ok=runtime_native(0x4971c,NULL,0,&area) &&
                runtime_shell054_query(NULL,eye,0x22,area,&hit,&ground);
            if(ok && !(hit && eye[1]<ground+15.f && eye[1]>ground-15.f)) {
                float length=runtime_camera_lengths[runtime_impact_selector&31u];
                float angle=(fmaf(runtime_impact_camera.remaining/length,180.f,90.f)*
                    6.2831854820251465f)/360.f;
                float envelope=fmaf(-(water_lbg_camera_shot_sine(angle)+1.f),.5f,1.f);
                float distance=0;
                for(unsigned k=0;k<3;k++) {
                    float delta=runtime_impact_camera.position[k]-eye[k];
                    distance=fmaf(delta,delta,distance);
                }
                distance=sqrtf(distance);
                float delta=runtime_camera_amplitudes[runtime_impact_selector&31u]*envelope*
                    (distance>2000.f?0:1.f-distance/2000.f);
                if(((int)runtime_impact_camera.remaining>>1)&1)delta=-delta;
                eye[1]+=delta;target_point[1]+=delta;
                memcpy((void*)(GB+camera+0x40),eye,12);
                memcpy((void*)(GB+camera+0x60),target_point,12);
            }
        }
        active_cpu=old;
    }
    forward_original(c,MAIN+0x22350);
}
static bool runtime_target_step(void) {
    DireBattleState *b=&resident.actor.update.flow.battle;
    DireBattleHost services={NULL,runtime_service,NULL};
    bool ok;
    if(runtime_target.selector==8) {
        if(!runtime_route.active || runtime_route.route>=4 || runtime_route.index>=2)return dmcap_false(__FILE__,__func__,__LINE__);
        const DireRuntimeWaypoint *p=&runtime_waypoints[runtime_route.route][runtime_route.index];
        float point[4];
        if(!dire_engine_target_point(14,(b->area<<8)|p->point,point))return dmcap_false(__FILE__,__func__,__LINE__);
        b->target_kind=(uint8_t)runtime_route.index;
        *(uint8_t*)(GB+engine.native.record+0x234)=b->target_kind;
        memcpy(b->target,point,12);
        ok=dire_engine_target_offset(&runtime_target,b->target,&services,false);
    } else if(runtime_target.selector<5) {
        unsigned r=engine.native.record,result;
        /* Native raw target producer, with its genuine manager lookup and
         * eligibility; avoid C46C8's donor-specific automatic facing tail. */
        unsigned args[]={engine.native.actor,0,r+0x1d0,r+0x230,r+0x232,
            r+0x234,r+0x236,r+0x238,r+0x240};
        if(!runtime_native(0xc4ba8,args,9,&result) ||
           !engine_native_read(NULL,r+0x1d0,b->target,12))return dmcap_false(__FILE__,__func__,__LINE__);
        ok=dire_engine_target_offset(&runtime_target,b->target,&services,false);
    } else {
        ok=dire_engine_target_step(&runtime_target,b,&services,NULL);
    }
    if(!ok)return dmcap_false(__FILE__,__func__,__LINE__);
    memcpy((void*)(GB+engine.native.record+0x1d0),b->target,12);
    return true;
}
/*25A3B14 selector8: first eligible visible point, fallback index0. Reuse
 * Ceadeus' native segment adapter, with em075's own class and source mask. */
static bool runtime_route_select(void) {
    DireBattleFlow *f=&resident.actor.update.flow;DireBattleState *b=&f->battle;
    if(!active_cpu || !runtime_route.active)return dmcap_false(__FILE__,__func__,__LINE__);
    unsigned saved_sp=active_cpu->r[13],storage=(saved_sp-1024)&~15u;
    if(!span(storage,1024))return dmcap_false(__FILE__,__func__,__LINE__);
    uint8_t saved[1024];memcpy(saved,(void*)(GB+storage),1024);
    active_cpu->r[13]=storage;
    float from[4]={b->position[0],b->position[1],b->position[2],0};
    float lift=b->phase.mode==1 || b->phase.mode==2?0:200.f;from[1]+=lift;
    memcpy((void*)(GB+storage+64),from,16);
    DireWallSource mask={.flags=b->record_flags,.mode=b->phase.mode,
        .variant=b->phase.flag_ee,.category=f->category};
    unsigned flags=dire_engine_wall_flags(&mask)^0x40000000u;
    runtime_route.index=0;bool ok=true;
    for(unsigned i=0;b->area && i<2;i++) {
        const DireRuntimeWaypoint *p=&runtime_waypoints[runtime_route.route][i];
        if(p->point==0xffff)break;
        if(p->ground!=(engine.query.primary[2]&127))continue;
        float to[4];
        if(!dire_engine_target_point(14,(b->area<<8)|p->point,to)){ok=false;break;}
        to[1]+=lift;memcpy((void*)(GB+storage+80),to,16);
        unsigned result,args[]={read32(MAIN+0x21270e0),storage+64,storage+80,b->area,
            storage+96,storage+112,storage+128,2,flags,0};
        if(!runtime_native(0x182f70,args,10,&result)){ok=false;break;}
        if(!result){runtime_route.index=i;break;}
    }
    active_cpu->r[13]=saved_sp;memcpy((void*)(GB+storage),saved,1024);return ok;
}
static bool runtime_route_script(unsigned actor) {
    (void)actor;
    unsigned selected;
    const DireRuntimeWaypoint *p=&runtime_waypoints[runtime_route.route][runtime_route.index];
    return runtime_target_step() &&
        dire_script_native_select(&runtime_script_native,2,p->slot,&selected) && selected;
}
/* Called before the retained interpreter fetches its token. No hand-written
 * replacement interpreter: native scanners, action requests and yield remain. */
static bool runtime_route_token(unsigned actor) {
    for(unsigned count=0;count<=1000;count++) { /* source25C5B04 command bound */
        unsigned cursor=read32(actor+0x72f8),op=u8(cursor);
        if(op==6) {
            unsigned route=u8(cursor+1);if(route>=4 || u8(cursor+2))return dmcap_false(__FILE__,__func__,__LINE__);
            *(uint8_t*)(GB+actor+0x733c)=route;
            *(uint8_t*)(GB+actor+0x733d)=0;
            *(uint8_t*)(GB+actor+0x733e)=u8(cursor+2);
            *(uint8_t*)(GB+actor+0x7340)=u8(actor+0x72fc);
            *(uint8_t*)(GB+actor+0x7341)=u8(actor+0x72fd);
            put32(actor+0x7344,cursor+3);
            /* Mirror the raw EMG offset; never dereference it as a GU pointer. */
            put32(actor+0x7348,0x50+16*route);
            runtime_route.route=route;runtime_route.index=0;runtime_route.active=true;
            if(!runtime_route_select())return dmcap_false(__FILE__,__func__,__LINE__);
            runtime_target.selector=8;runtime_target.group=0;
            if((runtime_target.offset_flags&127)==2)runtime_target.offset_flags=0;
            runtime_target.field_3d8=0;
            *(uint8_t*)(GB+engine.native.record+0x230)=8;
            *(uint8_t*)(GB+engine.native.record+0x232)=0;
            if(!runtime_route_script(actor))return dmcap_false(__FILE__,__func__,__LINE__);
        } else if(runtime_route.active && u8(actor+0x72fc)==2 && op==93) {
            *(uint8_t*)(GB+actor+0x733f)=1;put32(actor+0x72f8,cursor+1);
        } else if(runtime_route.active && u8(actor+0x72fc)==2 && op==255) {
            DireBattleState *b=&resident.actor.update.flow.battle;
            const DireRuntimeWaypoint *p=&runtime_waypoints[runtime_route.route][runtime_route.index];
            unsigned tries=u8(actor+0x733d)+1;*(uint8_t*)(GB+actor+0x733d)=tries;
            float x=b->target[0]-b->position[0],z=b->target[2]-b->position[2];
            bool reached=tries>=10 || sqrtf(fmaf(x,x,z*z))<=p->radius;
            if(reached && runtime_route.index==0) {
                /*25A765C FC ->25C5258: restore parent without touching pose. */
                *(uint8_t*)(GB+actor+0x72fc)=u8(actor+0x7340);
                *(uint8_t*)(GB+actor+0x72fd)=u8(actor+0x7341);
                put32(actor+0x72f8,read32(actor+0x7344));runtime_route.active=false;
                runtime_script.state.field_104=0;
            } else {
                if(reached){runtime_route.index--;*(uint8_t*)(GB+actor+0x733d)=0;}
                if(!runtime_route_script(actor))return dmcap_false(__FILE__,__func__,__LINE__);
            }
        } else return true;
    }
    return dmcap_false(__FILE__,__func__,__LINE__);
}
/* Restore the omitted real producers before the chooser. Native visibility,
 * manager eligibility and script handoff retain their own execution. Source
 * mode/category/alert and clocks are explicit semantic transport;24D is NEVER
 * synthesized from a supplied hunter or an assumed proximity. */
static bool runtime_perception(void) {
    DireCombatOwner *a=&resident.actor;DireBattleState *b=&a->update.flow.battle;
    unsigned actor=engine.native.actor,r=engine.native.record,result,args[]={actor};
    uint8_t mode=u8(r+0x1ba),category=u8(actor+0x73e0);
    float native_dt;memcpy(&native_dt,(void*)(GB+actor+0x1c),4);
    float source_step=native_dt*0.5f;
    /* 3U em075 em_status00 (+0x18 = 0x000c8031) sets bit 15 (0x8000): full-area
     * sight bypass in 3U 0x25A9AF0 and GU 0xC3144 (record+425 & 0x80). Donor
     * em013 has 0x400c0001 (bit 15 clear), whereas GU arena boss em087 has
     * 0x400c8001. Mirror source bit 0x8000 so C3144 discovers hunters across
     * Tainted Sea area 1 immediately after de067 without faking distances. */
    put32(r+0x1a8,read32(r+0x1a8)|0x8000u);
    *(uint8_t*)(GB+r+0x1ba)=b->phase.mode;
    *(uint8_t*)(GB+actor+0x73e0)=a->update.flow.category;
    *(uint8_t*)(GB+r+0x2c0)=b->idle_kind;
    *(uint8_t*)(GB+actor+0x72f0)=a->tail.rethink;
    memcpy((void*)(GB+r+0x59c),&a->tail.field_a94,4);
    runtime_perceiving=true;
    /*25A913C/9238 produce the live distances used by25A9AF0. Initial
     *negative distances deliberately suppress visibility until produced. */
    bool ok=runtime_native(0xa5524,args,1,&result) &&
        runtime_native(0xa5694,args,1,&result) &&
        runtime_native(0xc3144,args,1,&result);
    /*3U accumulation uses actor1C * .5; GU's native accumulators use1C.
     * Do not alter the animation/model clock or the enclosing task clock. */
    memcpy((void*)(GB+actor+0x1c),&source_step,4);
    if(ok)ok=runtime_native(0xbadac,args,1,&result) &&
        runtime_native(0xbbf98,args,1,&result);
    memcpy((void*)(GB+actor+0x1c),&native_dt,4);
    if(ok)ok=runtime_native(0x7fda8,args,1,&result) &&
        runtime_native(0x7f0cc,args,1,&result);
    runtime_perceiving=false;
    *(uint8_t*)(GB+r+0x1ba)=mode;
    *(uint8_t*)(GB+actor+0x73e0)=category;
    if(!ok)return dmcap_false(__FILE__,__func__,__LINE__);
    b->idle_kind=u8(r+0x2c0);
    a->tail.field_33c=u8(r+0x24c);a->tail.field_33d=u8(r+0x24d);
    a->tail.field_33e=u8(r+0x24e);a->tail.field_33f=u8(r+0x24f);
    a->tail.rethink=u8(actor+0x72f0);
    return dire_script_native_capture(&runtime_script_native);
}
static void runtime_alert_hook(Cpu *c) {
    if(!runtime_perceiving || !managed(c->r[0])) {
        forward_original(c,MAIN+0xbcb9c);return;
    }
    /* 3U 25A48A4 has no donor C4354 route side effect, while GU BCB9C invokes
     * A4444(actor, alert) BEFORE updating record+0x2c0 so virtual[115](22/23)
     * notifies HUD red-eye discovery and battle BGM (0x4e60d4 -> 0x9e1).
     * Preserve A4444 while continuing to exclude donor C4354 route resets. */
    DireCombatOwner *a=&resident.actor;DireBattleState *b=&a->update.flow.battle;
    uint8_t next=(uint8_t)c->r[1];
    if(b->idle_kind!=next) {
        unsigned r=engine.native.record,args[]={c->r[0],next},res=0;
        *(uint8_t*)(GB+r+0x2c0)=b->idle_kind;
        Cpu *old=active_cpu;active_cpu=c;
        runtime_native(0xa4444,args,2,&res);
        active_cpu=old;
        b->idle_kind=next;a->tail.idle_timer=0;
        *(uint8_t*)(GB+r+0x2c0)=b->idle_kind;
        put32(r+0x2c4,0);
        if(b->idle_kind==1)*(uint8_t*)(GB+r+0x2bf)=0;
    }
}
static bool runtime_think(void *context) {
    (void)context;unsigned result;bool previous=engine.interpreting;
    runtime_execution.ready=u8(engine.native.actor+0x7420)!=0;
    /* Source25C0EE8 reads source EC; GU847A4 reads native1BA for the
     * same opcode0C mode predicate. Transport the live source mode only
     * across this interpreter invocation; GU physics keeps its own mode. */
    unsigned mode_address=engine.native.record+0x1ba;
    uint8_t native_mode=u8(mode_address);
    *(uint8_t*)(GB+mode_address)=resident.actor.update.flow.battle.phase.mode;
    engine.interpreting=true;
    bool ok=dire_script_execution_step(&runtime_execution,engine.motion.frame.dt,&result);
    *(uint8_t*)(GB+mode_address)=native_mode;
    if(!ok && host_log)host_log("[DireMiralisRuntime] think failed callback=%u engine=%u\n",
        runtime_execution.callback_failed,engine.failed);
    engine.interpreting=previous;
    if(ok){
        /*25C6E5C/82F68: accepted token stops this think interval. The
         *source frame must consume the real native exit producer too;
         *otherwise its same-frame action group selects a second action. */
        resident.actor.tail.rethink=u8(engine.native.actor+0x72f0);
        runtime_thinks++;runtime_think_result=result;
    }
    return ok;
}

static bool runtime_capture(void *context,DireCombatOwner *actor,float *dt) {
    (void)context;
    return actor==&resident.actor && engine_native_read(NULL,engine.native.actor+0x1c,dt,4) &&
        isfinite(*dt) && *dt>=0 &&
        dire_engine_inputs_capture(actor,&engine.native,engine_native_read,NULL);
}
static bool runtime_publish(void *context,const DireCombatOwner *actor) {
    (void)context;
    /* Source yaw owns record94; GU C27CC consumes record54. Position is
     * committed by resident_publish. Do not restore a pre-model snapshot. */
    return actor==&resident.actor && engine_native_write(NULL,engine.native.record+0x54,
        &actor->update.flow.battle.direction,4) &&
        engine_native_write(NULL,engine.native.record+0x384,&actor->common.attack_rate,4) &&
        engine_native_write(NULL,engine.native.record+0x388,&actor->common.defense_rate,4) &&
        /*16DDDC->16DE70->BE5D4 consumes native1AC*1B0 for HTS
         *radius. Source A0/A4 already own the model/pose scale; publish
         *those same live values, never the native constructor's zero. */
        engine_native_write(NULL,engine.native.record+0x1ac,&engine.common_pose.base_scale,4) &&
        engine_native_write(NULL,engine.native.record+0x1b0,&engine.common_pose.scale_rate,4);
}
static bool runtime_scene_gate(void *context,bool *value) {
    (void)context;
    /* This explicit integration mode runs collision every active frame.
     * It is NOT an implementation of source global211120C. */
    *value=target(engine.native.actor) && read32(MAIN+0x21270e0)!=0;
    return *value;
}
static bool runtime_resource(void *context,unsigned instance,unsigned variant,unsigned *out) {
    (void)context;
    if(instance!=75 || variant || !dm.bank)return dmcap_false(__FILE__,__func__,__LINE__);
    *out=dm.bank;return true;
}
static bool runtime_resource_kind(void *context,unsigned token,uint8_t *out) {
    (void)context;
    if(!dm.bank || token!=dm.bank)return dmcap_false(__FILE__,__func__,__LINE__);
    /*21AD110 initialized em075 metadata10221EC4: byteF remains zero.
     * This is the source resource kind, not GU dtbase's unrelated offsetF. */
    *out=0;return true;
}
static bool runtime_esq_gate(void *context,float frame,unsigned *result) {
    (void)context;DireBattleCommand q={.api=DM_PRESENTATION_FRAME,.fp={frame,0}};
    if(!dire_engine_motion_call(&engine.motion,&q))return dmcap_false(__FILE__,__func__,__LINE__);
    *result=q.result;return true;
}
static bool runtime_esq_emit(void *context,const DireEsqEffect *e) {
    (void)context;
    const DireEffectSelector *entry=runtime_effect_entry(e->bank,e->selector);
    if(!entry)return true; /* Explicit unsupported bank/selector, never a private alias. */
    float matrix[16];
    if(!dire_engine_aim_native_bone(&engine.aim,(unsigned)e->joint,matrix))return dmcap_false(__FILE__,__func__,__LINE__);
    DireRuntimeFxPlacement placement={.scale={1,1,1}};
    memcpy(placement.point,matrix+12,12);
    unsigned parent=runtime_fx_emit_world_owned(&placement,engine.native.actor,e->bank,e->selector);
    if(!parent)return true;
    float scale[3];for(unsigned k=0;k<3;k++)scale[k]=e->scale[k]*entry->scale;
    if(!runtime_fx_sync_transform(parent,matrix,e->pos,scale))return dmcap_false(__FILE__,__func__,__LINE__);
    for(unsigned i=0;i<MH3U_FX_MAX_ACTIVE;i++)if(runtime_fx.slots[i].active && runtime_fx.slots[i].handle==parent) {
        /* Source ESQ mode1 follows its authored joint; mode0 retains the
         * sampled world transform. All currently admitted rows have zero
         * local Euler, as checked against the locked source table. */
        runtime_fx_bones[i]=e->mode==1?(unsigned)(uint16_t)e->joint+1:0;
        memcpy(runtime_fx_local[i],e->pos,12);memcpy(runtime_fx_local_scale[i],scale,12);
    }
    return true;
}
static bool runtime_service(void *context,DireBattleCommand *q) {
    (void)context;DireBattleState *b=&resident.actor.update.flow.battle;
    switch(q->api) {
    case 0x2375c58: {
        unsigned area;
        if(!runtime_native(0x4971c,NULL,0,&area))return dmcap_false(__FILE__,__func__,__LINE__);
        return dire_esq_step(read16(engine.native.actor+0x4b4),b->material,false,
            b->phase.mode==1 && (b->phase.flag_ee==1 || b->phase.flag_ee==2),
            b->area==area,runtime_esq_gate,runtime_esq_emit,NULL);
    }
    case DM_PRESENTATION_EVENT: {
        if(q->a[0]>=sizeof dire_presentation_events/sizeof *dire_presentation_events)return dmcap_false(__FILE__,__func__,__LINE__);
        const DirePresentationEvent *e=dire_presentation_events+q->a[0];
        unsigned bit=1u<<((b->phase.mode==2?2:0)+((b->paired_flags&1u)!=0));
        if(!(e->context_mask&bit))return true;
        DireBattleCommand gate={.api=DM_PRESENTATION_FRAME,.fp={e->frame,0}};
        if(!dire_engine_motion_call(&engine.motion,&gate))return dmcap_false(__FILE__,__func__,__LINE__);
        if(!gate.result)return true;
        DireBattleCommand event={0};memcpy(event.a,e->a,sizeof e->a);
        switch(e->kind) {
        case DP_ATTACK: {
            unsigned r=0;float f=0;
            return dire_combat_native_service(&engine.native,DM_ATTACK,e->a[0],e->a[1],0,0,0,0,&r,&f);
        }
        case DP_PART_QUEUE:event.api=0x2592ec0;break;
        case DP_CAMERA_CUE:event.api=0x25be5ac;break; /* Source bone-position camera cue, NOT a sound ID. */
        case DP_SOUND_PAIR:
            if(e->site==0x2595684)b->charge_state=1;
            if(e->site==0x25956fc)b->charge_state=0;
            event.api=0x20b9770;break;
        case DP_EFFECT_REQUEST:
            event.api=0x2375104;
            if(!runtime_service(NULL,&event))return dmcap_false(__FILE__,__func__,__LINE__);
            b->effects[e->site==0x25955ec?0:1]=event.result;
            if(e->site==0x259563c && event.result!=UINT32_MAX) {
                if(!runtime_effect_flags(NULL,event.result,0x80000u))return dmcap_false(__FILE__,__func__,__LINE__);
            }
            return true;
        case DP_EFFECT_TAIL_STOP: {
            unsigned slot=e->a[0];event.api=0x20d8ac0;event.a[0]=b->effects[slot];
            b->effects[slot]=UINT32_MAX;
            return runtime_service(NULL,&event);
        }
        case DP_SHELL_TRANSFORM:
            event.api=0x21878c0;memcpy(event.local,e->local,12);event.fp[0]=e->scale;break;
        default:return dmcap_false(__FILE__,__func__,__LINE__);
        }
        return runtime_service(NULL,&event);
    }
    case 0x21878c0: {
        if(dire_shell_carrier_row(3,q->a[0])==UINT32_MAX)return dmcap_false(__FILE__,__func__,__LINE__);
        if(!runtime_shell001_poll()){q->result=0;return true;}
        float matrix[16];
        if(!dire_engine_aim_native_bone(&engine.aim,q->a[1],matrix))return dmcap_false(__FILE__,__func__,__LINE__);
        DireShell001Launch launch={engine.native.actor,q->a[0],b->area,q->a[2],{0,0,0}};
        for(unsigned k=0;k<3;k++)launch.position[k]=matrix[12+k]+
            fmaf(q->local[0],matrix[k],fmaf(q->local[1],matrix[4+k],q->local[2]*matrix[8+k]));
        runtime_shell001_factory.pending_scale=q->fp[0]*engine.common_pose.base_scale*engine.common_pose.scale_rate*.5f;
        return dire_shell_native_submit(&runtime_shell001_factory,&launch,3,&q->result);
    }
    case 0x25be5ac: {
        /*25BE5AC->21237DC posts the source camera cue at a live bone.
         * Source197 unique calls are NOT197 audio requests. */
        if(q->a[1]>=10)return dmcap_false(__FILE__,__func__,__LINE__);
        unsigned area;
        if(!runtime_native(0x4971c,NULL,0,&area))return dmcap_false(__FILE__,__func__,__LINE__);
        if(b->area!=area)return true; /*25AD40C same-area acceptance*/
        float matrix[16];
        if(!dire_engine_aim_native_bone(&engine.aim,q->a[0],matrix))return dmcap_false(__FILE__,__func__,__LINE__);
        unsigned manager=read32(MAIN+0x2126504),camera=manager?read32(manager+0x54):0;
        if(!camera)return true;
        runtime_impact_camera_owner=camera;
        float length=runtime_camera_lengths[q->a[1]];
        runtime_impact_camera=(WaterLbgCameraShot){.active=true,.remaining=length,.previous=length};
        memcpy(runtime_impact_camera.position,matrix+12,12);runtime_impact_selector=q->a[1];
        return true;
    }
    case 0x219753c:
        /* The optional death-camera notification is retained by755B4's
         * real5B78C below, together with its own stage admission. */
        return q->a[0]==19 && q->a[1]==0;
    case 0x25cc734:
        /* Initialized source table102852DC[0/10]=1; metadata+F=0. */
        if(q->a[1] || (q->a[0]!=0 && q->a[0]!=10))return dmcap_false(__FILE__,__func__,__LINE__);
        q->result=0;return true;
    case 0x20fc638:
        /*755B4 owns the corresponding4951C accounting, once, at the
         * following source2177834 notification. Do not double-count. */
        return resident.actor.update.flow.category==11 && q->a[0]==1;
    case 0x2177834: {
        DireBattleFlow *f=&resident.actor.update.flow;
        if(f->category!=11 || (f->action!=0 && f->action!=10) ||
           q->a[0] || q->a[1])return dmcap_false(__FILE__,__func__,__LINE__);
        if(runtime_death_notified)return true;
        unsigned args[]={engine.native.actor,11,f->action==10?2:0},result;
        /* Source admission has already accepted/installed11 and cleared
         * its real attack slots. Reuse GU's accepted common death tail,
         * including native task notification; never run a second76154. */
        *(uint8_t*)(GB+engine.native.actor+0x73e0)=11;
        *(uint8_t*)(GB+engine.native.actor+0x73e1)=f->action;
          /* Source accepted25A4E24 reset the source action phase. Native
           *76154 normally clears REC1A1 at7684C before755B4. This source
           * admission bypasses that native entry: transport its accepted
           * phase0 now, or A134C later resumes the previous recoil script. */
          if(!engine_native_write(NULL,engine.native.record+0x1a1,
                                  &f->battle.phase.phase,1))return dmcap_false(__FILE__,__func__,__LINE__);
        if(!runtime_native(0x755b4,args,3,&result))return dmcap_false(__FILE__,__func__,__LINE__);
        runtime_death_notified=true;return true;
    }
    case 0x205d76c:
        /* Natural burst target0 shares the original XZ rotation already
         * used by wall/aim. This synchronous service leaves Y unchanged. */
        dire_engine_wall_rotate(q->local,q->a[0]);return true;
    case 0x25ba8d4:runtime_stagger_hold=2;return true;
    case 0x20b9770: {
        /* Source type1/flags1 emits BOTH authored requests. Their later
         * environment mixing is not implemented here; never choose one
         * from monster mode, or restart sustained voices every frame. */
        if(q->a[3]!=1 || q->a[4]!=0 || q->a[5]!=1)return dmcap_false(__FILE__,__func__,__LINE__);
        float matrix[16];
        if(!dire_engine_aim_native_bone(&engine.aim,q->a[2],matrix))return dmcap_false(__FILE__,__func__,__LINE__);
        return runtime_audio_world(NULL,q->a[0],matrix+12) &&
               runtime_audio_world(NULL,q->a[1],matrix+12);
    }
    case 0x20907f0:
        if(q->a[0]!=(unsigned)resident.actor.update.sound_owner+63)return dmcap_false(__FILE__,__func__,__LINE__);
        q->a[1]=runtime_audio_poll()?runtime_audio_resource:0;
        q->a[2]=q->a[0];return true;
    case 0x20939ac: {
        if(q->a[1]!=(unsigned)resident.actor.update.sound_owner+63 ||
           q->a[3]!=resident.actor.update.sound_owner || q->a[4]!=0)return dmcap_false(__FILE__,__func__,__LINE__);
        unsigned manager=read32(MAIN+0x1896f38),result;
        if(!q->a[0] || !manager)return true;
        if(q->a[0]!=runtime_audio_resource)return dmcap_false(__FILE__,__func__,__LINE__);
        memcpy((void*)(GB+runtime_scratch+432),q->local,12);
        unsigned args[]={manager,runtime_audio_resource,q->a[2],engine.native.actor,
            runtime_scratch+432,0};
        return runtime_native(0xbf0a84,args,6,&result);
    }
    case 0x25b5f68:
        /*25B5F68 ->227AF6C;4B4 is the live primary source identity,
         * already published by the installed playback adapter. */
        q->result=read32(engine.native.actor+0x4b4)&65535u;return true;
    case 0x2131218: {
        /*258EA64's land sweep consumes only the found byte for FX40/101.
         * Reuse the actual raw column and original selector already used
         * by054; never feed its height into monster floor/position state. */
        bool found;float height;
        if(!runtime_shell054_query(NULL,q->local,q->a[0],q->a[1],&found,&height))return dmcap_false(__FILE__,__func__,__LINE__);
        q->result=found;q->float_result=height;return true;
    }
    case 0x215b5c8: {
        /*258AC8C uses the LIVE hunter record, not the monster's selected
         * target. Reuse GU C53E4..C5534's registry/activity/pose ABI while
         * retaining the source CURRENT SCENE area comparison. */
        q->result=q->a[1]=q->a[2]=0;
        if(!runtime_native(0x4971c,NULL,0,&q->a[3]))return dmcap_false(__FILE__,__func__,__LINE__);
        if(q->a[0]>3)return true;
        unsigned registry=read32(MAIN+0x1885b58),hunter=0,active=0;
        if(!registry)return true;
        unsigned args[]={registry,q->a[0]};
        if(!runtime_native(0x274ce4,args,2,&hunter))return dmcap_false(__FILE__,__func__,__LINE__);
        if(!hunter)return true;
        unsigned fn=read32(read32(hunter)+0x88);
        if(fn<MAIN || !runtime_native(fn-MAIN,&hunter,1,&active))return dmcap_false(__FILE__,__func__,__LINE__);
        q->result=hunter;q->a[1]=active==1;q->a[2]=u8(hunter+0x1054);
        return engine_native_read(NULL,hunter+0x40,q->local,12);
    }
    case 0x258a7f4: {
        unsigned demo;
        DireBattleCommand current={.api=0x21119b8};
        if(!runtime_service(NULL,&current))return dmcap_false(__FILE__,__func__,__LINE__);
        demo=current.result;
        /*258A368 consumes25AD3CC, the normalized A0*A4/metadata08.
         * Display/model scale is twice that source geometric factor. */
        DireShell054PartHost host={NULL,demo,
            (engine.common_pose.base_scale*engine.common_pose.scale_rate)/2.f,
            runtime_shell054_bone,runtime_audio_world,runtime_shell054_submit};
        if(!dire_shell054_part_fire(&host,q->a[0],(int)q->a[1],q->a[2]))return dmcap_false(__FILE__,__func__,__LINE__);
#ifdef DIRE_RUNTIME_QUEUE_OBSERVER
        DIRE_RUNTIME_QUEUE_OBSERVER(1,q->a[0],q->a[1],q->a[2]);
#endif
        return true;
    }
    case 0x2189bf4: {
        if(q->a[0]<2 || q->a[0]>3 || q->a[1]!=0)return dmcap_false(__FILE__,__func__,__LINE__);
        DireShell054Launch launch={.kind=q->a[0],.bone=q->a[2],
            .pitch_offset=(uint16_t)q->a[3],.yaw_offset=(uint16_t)q->a[4]};
        memcpy(launch.local,q->local,12);return runtime_shell054_submit(NULL,&launch);
    }
    case 0x2187bdc:case 0x2187bd0: {
        unsigned kind=q->a[0];float matrix[16];DireShell005 projectile;
        if(dire_shell005_row(kind)==UINT32_MAX || q->a[1]!=0)return dmcap_false(__FILE__,__func__,__LINE__);
        if(!runtime_shell001_poll()){q->result=0;return true;}
        /*27CEE30 records the launch recipe,27BFD18 samples the bone/target
         * at actual construction. Neither is the actor's origin or a pose
         * cached when an earlier presentation event was enqueued. */
        if(!dire_engine_aim_native_bone(&engine.aim,q->a[2],matrix) ||
           !dire_shell005_begin(&projectile,kind,engine.native.actor,b->area,
               q->api==0x2187bdc?q->a[5]:65535,matrix,engine.common_pose.angle,
               q->local,q->a[3],q->a[4],b->target))return dmcap_false(__FILE__,__func__,__LINE__);
        DireShell001Launch launch={engine.native.actor,kind,b->area,projectile.serial,{0,0,0}};
        memcpy(launch.position,projectile.flight.position,12);
        runtime_shell001_factory.pending_projectile=projectile;
        return dire_shell_native_submit(&runtime_shell001_factory,&launch,5,&q->result);
    }
    case 0x21872e8: {
        /* Only the verified source005/054 children use this private root. */
        if(dire_shell001_row(q->a[0])==UINT32_MAX)return dmcap_false(__FILE__,__func__,__LINE__);
        if(!runtime_shell001_poll()){q->result=0;return true;}
        DireShell001Launch launch={engine.native.actor,q->a[0],q->a[1],q->a[2],{0,0,0}};
        memcpy(launch.position,q->local,12);
        return dire_shell001_native_submit(&runtime_shell001_factory,&launch,&q->result);
    }
    case 0x25be8a8:q->result=resident.actor.update.sound_owner+3u;return true;
    case 0x258a2b8: {
        if(q->a[0]>=5)return dmcap_false(__FILE__,__func__,__LINE__);
        unsigned selector=dire_part_flare_selector((int)q->a[0],read16(engine.native.actor+0x4b4));
        DireBattleCommand bank={.api=0x25be8a8};
        if(!runtime_service(NULL,&bank))return dmcap_false(__FILE__,__func__,__LINE__);
        DireBattleCommand effect={.api=0x2375104,.a={bank.result,selector}};
        if(!runtime_service(NULL,&effect))return dmcap_false(__FILE__,__func__,__LINE__);
        q->result=effect.result;return true;
    }
    case 0x2592ec0: {
        DireBattleHost services={NULL,runtime_service,NULL};
        DirePartServices parts={&services,dire_update_counter,dire_update_flare,dire_update_fire};
        if(!dire_parts_enqueue(&resident.actor.update.parts,q->a[0],(int)q->a[1],
            (b->paired_flags&1u)!=0,&parts))return dmcap_false(__FILE__,__func__,__LINE__);
#ifdef DIRE_RUNTIME_QUEUE_OBSERVER
        DIRE_RUNTIME_QUEUE_OBSERVER(0,q->a[0],q->a[1],0);
#endif
        return true;
    }
    case 0x2375104: {
        unsigned parent=mh3u_fx_emit_owned(&runtime_fx,&runtime_fx_ops,NULL,
            engine.native.actor,(uint16_t)q->a[0],(uint16_t)q->a[1]);
        q->result=parent?parent:UINT32_MAX;
        if(parent)for(unsigned i=0;i<MH3U_FX_MAX_ACTIVE;i++)if(runtime_fx.slots[i].handle==parent) {
            runtime_fx_bones[i]=0x10000u;
            memset(runtime_fx_local[i],0,12);
            const DireEffectSelector *entry=runtime_effect_entry(q->a[0],q->a[1]);
            for(unsigned k=0;k<3;k++)runtime_fx_local_scale[i][k]=entry?entry->scale:1.f;
        }
        return runtime_fx_tick();
    }
    case 0x2371a54: {
        unsigned parent=mh3u_fx_emit_owned(&runtime_fx,&runtime_fx_ops,NULL,
            engine.native.actor,(uint16_t)q->a[0],(uint16_t)q->a[1]);
        q->result=parent?parent:UINT32_MAX;
        if(!parent)return true;
        for(unsigned i=0;i<MH3U_FX_MAX_ACTIVE;i++)if(runtime_fx.slots[i].handle==parent) {
            runtime_fx_bones[i]=q->a[2]+1;
            runtime_fx_flags[i]=q->a[5];
            memset(runtime_fx_local[i],0,12);
            const DireEffectSelector *entry=runtime_effect_entry(q->a[0],q->a[1]);
            for(unsigned k=0;k<3;k++)runtime_fx_local_scale[i][k]=entry?entry->scale:1.f;
        }
        return runtime_fx_tick();
    }
    case 0x227afcc:case 0x25a9460:case 0x20be7a4: {
        float matrix[16];
        if(!dire_engine_aim_native_bone(&engine.aim,q->a[0],matrix))return dmcap_false(__FILE__,__func__,__LINE__);
        memcpy(q->local,matrix+12,12);q->result=1;return true;
    }
    case 0x25c7874:case 0x25c7888:
        if(q->a[0]>=8)return dmcap_false(__FILE__,__func__,__LINE__);
        q->result=u8(engine.native.record+0x3bc+12*q->a[0]+(q->api==0x25c7888));return true;
    case 0x25c77f8: {
        if(q->a[0]>=8)return dmcap_false(__FILE__,__func__,__LINE__);
        unsigned cell=engine.native.record+0x3bc+12*q->a[0],result;
        *(uint8_t*)(GB+cell)=0;*(uint8_t*)(GB+cell+1)=0;
        unsigned args[]={engine.native.actor,q->a[0],0};
        if(!runtime_native(0x99db8,args,3,&result))return dmcap_false(__FILE__,__func__,__LINE__);
        args[2]=1;return runtime_native(0x99db8,args,3,&result);
    }
    case 0x20d8a34:
        q->result=0;
        for(unsigned i=0;i<MH3U_FX_MAX_ACTIVE;i++)
            if(runtime_fx.slots[i].active && runtime_fx.slots[i].handle==q->a[0] &&
               runtime_fx_live(q->a[0]))q->result=q->a[0];
        return true;
    case 0x20d8ac0:case 0x20d8a68:
        return runtime_shell054_effect_end(NULL,q->a[0],q->api==0x20d8ac0);
    case 0x2592854:return runtime_intro_action();
    case DM_FEEDBACK:
        /* 3U 20DB7E8(sApp, actor, bone=4, duration=120) -> 25D749C arms uBlurFilter. */
        runtime_feedback.active=true;
        runtime_feedback.phase=0;
        runtime_feedback.bone=(uint16_t)q->a[0];
        runtime_feedback.timer=(float)q->a[1];
        runtime_feedback.intensity=0.0f;
        runtime_feedback.rate=0.0f;
        return true;
    case DM_READY:
        /* GU76154 reads the native action authority byte7420 before
         * accepting kinds0/5 (762A8..762B8), not fatigue getter816D0. */
        q->result=u8(engine.native.actor+0x7420)!=0;return true;
    case 0x218cf68:
        if(!target(engine.native.actor))return dmcap_false(__FILE__,__func__,__LINE__);
        q->result=14;return true; /* private GU stage1 carries source stage14 */
    case 0x21119b8:
        if(!target(engine.native.actor))return dmcap_false(__FILE__,__func__,__LINE__);
        q->result=runtime_intro_active()?692:12801;return true;
    case 0x211acf4: {
        if(q->a[0]!=1)return dmcap_false(__FILE__,__func__,__LINE__);
        if(!runtime_seeded) {
            unsigned seed;
            if(!call(0x496f0,NULL,0,NULL,0,&seed))return dmcap_false(__FILE__,__func__,__LINE__);
            runtime_random=(uint16_t)seed;runtime_seeded=true;
        }
        /* Exact211ACF4 unsigned arithmetic/modulus. The runtime stream is
         * seeded from the native task RNG; it is not a fixed fixture value. */
        unsigned seed=runtime_random?runtime_random:1;
        runtime_random=(uint16_t)((seed*176u)%65363u);
        q->result=runtime_random;return true;
    }
    case 0x25a25dc:return target(engine.native.actor) &&
        dire_engine_target_point(14,q->a[0],q->local);
    case 0x25a3b14: {
        DireBattleHost services={NULL,runtime_service,NULL};
        if(q->a[0]==8) {
            runtime_target.selector=8;runtime_target.group=(uint8_t)q->a[1];
            if(!runtime_route_select())return dmcap_false(__FILE__,__func__,__LINE__);
            b->target_kind=(uint8_t)runtime_route.index;runtime_target.field_3d8=0;
            if((runtime_target.offset_flags&127)==2)runtime_target.offset_flags=0;
        } else if(q->a[0]<5) {
            runtime_target.selector=(uint8_t)q->a[0];runtime_target.group=(uint8_t)q->a[1];
            b->target_kind=(uint8_t)q->a[2];runtime_target.field_3d8=0;
        } else if(!dire_engine_target_select(&runtime_target,b,q->a[0],q->a[1],q->a[2],&services)) {
            return dmcap_false(__FILE__,__func__,__LINE__);
        }
        unsigned r=engine.native.record;
        *(uint8_t*)(GB+r+0x230)=runtime_target.selector;
        *(uint8_t*)(GB+r+0x232)=runtime_target.group;
        *(uint8_t*)(GB+r+0x234)=b->target_kind;
        /* GU 0x86530->0x86548 unconditionally refreshes target XYZ after selection,
         * including selector=5 group=8 shore/sea points consumed by op=29/op=46. */
        return runtime_target_step();
    }
    case 0x25a2cbc:return runtime_target_step();
    case 0x25c5484:
        if(!runtime_think(NULL))return dmcap_false(__FILE__,__func__,__LINE__);
        q->result=runtime_think_result;return true;
    case 0x25a2774:
        /* Original em075 EAR has a single stageFF sentinel and no route
         * records (32 bytes).25A2774 therefore returns NULL for stage14. */
        q->result=0;return true;
    case 0x25ac338:
        /* Original25AC338's first branch returns when record9C bit0=0.
         * Do not silently erase a future routed/remote owner. */
        return !(b->record_flags&1u);
    case 0x25a5f7c:
        q->float_result=engine.common_pose.base_scale*engine.common_pose.scale_rate;
        return true;
    default:
        if(host_log)host_log("[DireMiralisRuntime] missing service %08x; action=%u/%u phase=%u\n",
            q->api,resident.actor.update.flow.category,resident.actor.update.flow.action,b->phase.phase);
        return dmcap_false(__FILE__,__func__,__LINE__);
    }
}
static bool runtime_effect_flags(void *context,unsigned object,unsigned flags) {
    (void)context;
    if(flags&~0x88000u)return dmcap_false(__FILE__,__func__,__LINE__);
    for(unsigned i=0;i<MH3U_FX_MAX_ACTIVE;i++)if(runtime_fx.slots[i].active &&
            runtime_fx.slots[i].handle==object) {
        runtime_fx_flags[i]|=flags;return runtime_fx_tick();
    }
    return dmcap_false(__FILE__,__func__,__LINE__);
}
static bool runtime_reset_after_initialize(void) {
    unsigned accepted;
    /*25A66CC sets102, then25A67D4 forces common0/0. Species spawn
     * follows later at25A6D70 and may replace it with water idle0/4. */
    resident.actor.tail.rethink=1;
    if(!dire_combat_owner_request(&resident.actor,0,0,1,&accepted) ||
       accepted!=DIRE_ADMISSION_ACCEPTED)return dmcap_false(__FILE__,__func__,__LINE__);
    dire_source_common_reset_post(&resident,2,1);
    return dire_script_native_initialize(&runtime_script_native,
        read32(engine.native.actor+0x72f4),u8(engine.native.actor+0x7420)!=0);
}
static bool runtime_reset_scene(void) {
    /*25A7014 is AFTER spawn and initial position caches. Read actual native
     * area/pose before selecting ground; zero constructor area is not SET. */
    float dt;
    if(!runtime_capture(NULL,&resident.actor,&dt) ||
       !dire_engine_owner_query_step(&engine))return dmcap_false(__FILE__,__func__,__LINE__);
    /* Original de067 manager starts category13/0 before ordinary think.
     * Waiting preserves hunter/camera initialization; accepted push owns it. */
    memset(&runtime_intro,0,sizeof runtime_intro);
    runtime_feedback_reset();
    mh3u_cam_begin_wait(&runtime_intro.owner,0);
    /*20FF2AC ->25B5D88 ->25BFB04(reason1) ->25A3F28 ->25A0D50.
     * Restart the actual EMC owner, not just the source action bytes. */
    if(!runtime_intro_request(0) || !dire_script_native_restart(&runtime_script_native,1,
            u8(engine.native.actor+0x7420)!=0))return dmcap_false(__FILE__,__func__,__LINE__);
    resident.actor.tail.rethink=0;
    resident.action.flag_1=1;
    resident.actor.tail.rage_count=0;
    resident.actor.common.rage=0;resident.actor.tail.rage_elapsed=0;
    return true;
}
static unsigned runtime_key_state(void) {
#if defined(MHGU_GUEST_NRO)
    return 0;
#elif defined(DIRE_RUNTIME_KEYS_BOUNDARY)
    /* Offline executor supplies ONLY the external OS key sample. The
     * installed frame, selector, admission and action paths still execute. */
    return DIRE_RUNTIME_KEYS_BOUNDARY();
#else
    DWORD pid=0;HWND window=GetForegroundWindow();
    if(!window || !GetWindowThreadProcessId(window,&pid) || pid!=GetCurrentProcessId() ||
       !(GetAsyncKeyState(VK_CONTROL)&0x8000))return 0;
    const int keys[]={VK_LEFT,VK_RIGHT,VK_RETURN,VK_HOME,VK_UP,VK_DOWN,VK_END};unsigned bits=0;
    for(unsigned i=0;i<sizeof keys/sizeof *keys;i++)
        if(GetAsyncKeyState(keys[i])&0x8000)bits|=1u<<i;
    return bits;
#endif
}
static bool runtime_request(unsigned category,unsigned action) {
    /* Explicit operator command, source kind3: no claim that a player or
     * natural chooser selected the target. The admission owner still owns
     * guards, cleanup, phase reset and the accepted action tail. */
    runtime_disposition=DIRE_ADMISSION_REJECTED;
    bool ok=dire_combat_owner_request(&resident.actor,category,action,3,&runtime_disposition);
    if(ok && runtime_disposition!=DIRE_ADMISSION_ACCEPTED && host_log)
        host_log("[DireMiralisRuntime] command %u/%u refused; current action retained\n",category,action);
    /* A source refusal is an ordinary result. Do not poison the enclosing
     * frame/engine owner as though a native service had failed. */
    return ok;
}
typedef struct {
    DireEngineTarget selector;
    float point[3];
    uint8_t kind;
} DireRuntimeTargetBackup;
static DireRuntimeTargetBackup runtime_target_backup(void) {
    const DireBattleState *b=&resident.actor.update.flow.battle;
    DireRuntimeTargetBackup saved={.selector=runtime_target,.kind=b->target_kind};
    memcpy(saved.point,b->target,12);return saved;
}
static bool runtime_command_result(bool ok,const DireRuntimeTargetBackup *saved) {
    if(ok && runtime_disposition!=DIRE_ADMISSION_ACCEPTED) {
        DireBattleState *b=&resident.actor.update.flow.battle;
        runtime_target=saved->selector;b->target_kind=saved->kind;
        memcpy(b->target,saved->point,12);
    }
    return ok;
}
/* An operator point is still a real source selection. Kind3 intentionally
 * skips the admission target refresh; retain6 so later ordinary refreshes
 * cannot replace the command with FF's forward1000. */
static bool runtime_request_target(unsigned action,const float target[3]) {
    DireRuntimeTargetBackup saved=runtime_target_backup();
    DireBattleState *b=&resident.actor.update.flow.battle;
    DireBattleHost services={NULL,runtime_service,NULL};
    if(!dire_engine_target_step(&runtime_target,b,&services,target) ||
       !dire_engine_target_select(&runtime_target,b,6,255,0,&services))return dmcap_false(__FILE__,__func__,__LINE__);
    return runtime_command_result(runtime_request(2,action),&saved);
}
static bool runtime_request_point(unsigned action,unsigned point) {
    DireRuntimeTargetBackup saved=runtime_target_backup();
    DireBattleCommand select={.api=0x25a3b14,.a={5,8,point}};
    DireBattleCommand refresh={.api=0x25a2cbc};
    /*25A3B14(5,8) stores a selector, not its XYZ. Kind3 does not produce
     * the refresh which ordinary source admission performs. */
    return runtime_service(NULL,&select) && runtime_service(NULL,&refresh) &&
        runtime_command_result(runtime_request(2,action),&saved);
}
static bool runtime_operator(unsigned keys) {
    unsigned pressed=keys&~runtime_keys;runtime_keys=keys;
    unsigned count=sizeof runtime_actions/sizeof *runtime_actions;
    if(pressed&1)runtime_selection=(runtime_selection+count-1)%count;
    if(pressed&2)runtime_selection=(runtime_selection+1)%count;
    if(pressed&16)runtime_point=runtime_point==1?3:1;
    if(pressed&32)runtime_point=runtime_point==1?3:1;
    if((pressed&51) && host_log)
        host_log("[DireMiralisRuntime] selected action=2/%u point=%u; Ctrl+Enter executes\n",
            runtime_actions[runtime_selection],runtime_point);
    if(pressed&4) {
        unsigned action=runtime_actions[runtime_selection];
        bool scripted=action==21 || action==22 || action==23 || action==24 ||
            action==25 || action==27 || action==30 || action==31;
        if(scripted)return runtime_request_point(action,runtime_point);
        DireBattleState *b=&resident.actor.update.flow.battle;
        unsigned desired=(b->direction+24000)&65535;
        float point[3]={0,0,1200};dire_engine_wall_rotate(point,desired);
        for(unsigned i=0;i<3;i++)point[i]+=b->position[i];
        return runtime_request_target(action,point);
    }
    if(pressed&8)return runtime_request(0,4);
    /*2591930 is an original action-owned melee registration (row33), not
     * an animation-only preview. Keep its real admission, playback, window,
     * slot construction and finish-to-water-idle path. */
    if(pressed&64)return runtime_request(7,30);
    return true;
}
/*25AE954..9C8 publishes D21 BEFORE2277D08. The model-only951168/
 *94E250 path deliberately excludes71A40, so it must retain this separate
 * handoff to GU's draw scheduler. Material-update byte168 is unrelated. */
static bool runtime_draw_eligibility(void) {
    DireBattleFlow *f=&resident.actor.update.flow;
    unsigned area,result,args[]={engine.native.actor,0};
    if(!runtime_native(0x4971c,NULL,0,&area))return dmcap_false(__FILE__,__func__,__LINE__);
    resident.common_frame.current_area=(uint8_t)area;
    uint8_t draw=(uint8_t)(!(f->category==12 && f->action==255) &&
        f->battle.area==(uint8_t)area && resident.action.flag_1);
    resident.common_frame.draw_d21=draw;
    *(uint8_t*)(GB+engine.native.actor+0x139c)=draw;
    args[1]=draw;
    /* Exact native bit11 setter; preserve constructor/registration bit14,
     * task lifecycle, masks, alpha and all other actor flags. */
    if(!runtime_native(0x8881d0,args,2,&result))return dmcap_false(__FILE__,__func__,__LINE__);
    if(runtime_draw_area!=area && host_log) {
        float xyz[3],scale[3];
        memcpy(xyz,(void*)(GB+engine.native.record+0x40),12);
        memcpy(scale,(void*)(GB+engine.native.actor+0x60),12);
        host_log("[DireMiralisRuntime] draw handoff current=%u actorArea=%u nativeRecordEB=%u sourceArea=%u draw=%u flags=%08x model=%08x xyz=(%.3f,%.3f,%.3f) scale=(%.3f,%.3f,%.3f) failed=%u\n",
            area,u8(engine.native.actor+0x1054),u8(engine.native.record+0xeb),f->battle.area,
            draw,read32(engine.native.actor+0xc),read32(engine.native.actor+0xf0),
            xyz[0],xyz[1],xyz[2],scale[0],scale[1],scale[2],engine.failed);
    }
    runtime_draw_area=area;
    return true;
}
/* Retain GU's actual incoming accumulator/HP/part-threshold consumer. Its
 * final donor selector is a separate boundary: capture that result here,
 * return from the native call, then use source admission on this resident.
 * In particular a captured event is not an accepted source action. */

static void runtime_incoming_ips_bridge(Cpu *c) {
    if(runtime_incoming_active && c->r[0]==engine.native.actor) {
        runtime_incoming_dispatch_hook(c);
        if(host_log && runtime_incoming_event)host_log("[DireIncoming] IPS tail captured event=%u part=%u source=%u/%u mode=%u\n",
            runtime_incoming_event,runtime_incoming_part,resident.actor.update.flow.category,
            resident.actor.update.flow.action,resident.actor.update.flow.battle.phase.mode);
        return;
    }
    if(!runtime_incoming_dispatch_forwarding){runtime_incoming_dispatch_hook(c);return;}
    c->pc=DIRE_INCOMING_NRO;runtime_dispatch(c);
}
static void runtime_incoming_dispatch_hook(Cpu *c) {
    if(!runtime_incoming_active || c->r[0]!=engine.native.actor) {
        bool previous=runtime_incoming_dispatch_forwarding;
        runtime_incoming_dispatch_forwarding=true;
        forward_original(c,MAIN+0x9a828);
        runtime_incoming_dispatch_forwarding=previous;return;
    }
    runtime_incoming_event=read16(engine.native.record+0x3ae);
    runtime_incoming_part=u8(engine.native.record+0x3b2);
    runtime_incoming_captured=true;c->r[0]=0;
}
static void runtime_part_break_hook(Cpu *c) {
    if(runtime_incoming_active && c->r[0]==engine.native.actor) {
        unsigned part=c->r[1];
        if(part<8) {
            unsigned rank=u8(engine.native.record+0x3bc+12*part);
            DireBattleState *s=&resident.actor.update.flow.battle;
#ifdef DIRE_RUNTIME_PART_OBSERVER
            float before=s->phase_meter;
#endif
            dire_battle_part_break(s,part,rank);
#ifdef DIRE_RUNTIME_PART_OBSERVER
            DIRE_RUNTIME_PART_OBSERVER(part,rank,before,s->phase_meter);
#endif
        }
    }
    /* GU99F98's generic visual/quest table tail remains native. Its
     * em013 virtual24C is6BF8C (empty); no donor species side effect. */
    forward_original(c,MAIN+0x99f98);
}
static bool runtime_incoming(unsigned *changed) {
    DireBattleFlow *f=&resident.actor.update.flow;*changed=0;
    /* Original25A08B4 excludes these action owners from ordinary damage
     * selection; the real intro owner is also excluded by the caller. */
    if(f->category==11 || f->category==13 || f->category==14 ||
       (f->category==12 && f->action==255))return true;
    unsigned result;
    bool guard=runtime_stagger_hold>0;
    int16_t counter=f->state_9dc;
    *(uint8_t*)(GB+engine.native.record+0x3a3)=(uint8_t)guard;
    if(guard) {
        /*25CB8CC resets9DC immediately for EACH actual part accumulator;
         * GU98330 instead leaves1 until98EBC. Preserve the source residual
         * separately; the native consumer still produces its own threshold
         * flag and event28. A retained source9E0 supplies a zero threshold,
         * not a hit or a selected event: native444/priority still decide. */
        *(int16_t*)(GB+engine.native.record+0x5d30)=runtime_stagger_ready?0:counter;
        *(int16_t*)(GB+engine.native.record+0x5d32)=f->state_9de;
        *(uint8_t*)(GB+engine.native.record+0x5d34)=0;
        for(unsigned i=0;i<8;i++) {
            counter=(int16_t)(counter-(int16_t)read16(engine.native.record+0x488+2*i));
            if(counter<=0){counter=f->state_9de;runtime_stagger_ready=1;}
        }
    }
    runtime_incoming_captured=false;runtime_incoming_active=true;
    bool ok=runtime_native(0x97ddc,&engine.native.actor,1,&result);
    runtime_incoming_active=false;
    if(!ok)return dmcap_false(__FILE__,__func__,__LINE__);
    if(guard)f->state_9dc=counter;
    /* A5900's real post-consumer defaults, followed by ADB3C ADE74..7C.
     *16B15C ->17260C consumes bit30 and calls9D67C BEFORE new contacts.
     *Without this handoff the full-frame replacement retains yesterday's
     *444/488 pending damage; clearing those here would instead erase hits
     *at the wrong scheduler phase. Keep that reset with its native owner. */
    put32(engine.native.actor+0x142c,0x3f800000);
    *(uint16_t*)(GB+engine.native.actor+0x1430)=0;
    *(uint8_t*)(GB+engine.native.actor+0x1432)=255;
    put32(engine.native.actor+0x1408,read32(engine.native.actor+0x1408)|0x40000000u);
    /*25CC160/25CB310: GU8208C intentionally has no type34 selector.
     * The actual consumed contact remains in444/484 until the manager's
     * next9D67C reset. Do not infer a gun hit from HP deltas or facility time.
     * Initialized em075 metadata30/REC964=40002 permits this reaction. */
    bool gun=u8(engine.native.record+0x444) && u8(engine.native.record+0x484)==34 &&
        read32(engine.native.record+0x370)!=0 && !guard &&
        !(f->category==10 && (f->action==241 || f->action==242 || f->action==252)) &&
        (f->battle.phase.mode==0 || f->battle.phase.mode==2 || f->battle.phase.mode==4);
    if(!runtime_incoming_captured || (!runtime_incoming_event && !gun))return true;
    uint8_t ranks[8];
    for(unsigned i=0;i<8;i++)ranks[i]=u8(engine.native.record+0x3bc+12*i);
    unsigned category=10,action;
    if(runtime_incoming_event==1 && engine.common_pose.variant==0 &&
       (f->battle.phase.mode==0 || f->battle.phase.mode==2)) {
        /*25C9224 ordinary source death: mode2 ->11/10, land ->11/0.
         * The event comes from97DDC's actual HP consumer, not HP polling. */
        category=11;action=f->battle.phase.mode==2?10:0;
    } else if(gun) {
        category=10;action=f->battle.phase.mode==2?252:f->battle.phase.mode==4?242:241;
    } else if(runtime_incoming_event==28 && guard) {
        /*25CC48C clears9E0 before the normal source admission request.
         * This event was captured from native9A828, never synthesized. */
        runtime_stagger_ready=0;action=f->battle.phase.mode==2?253:249;
    } else if(!dire_battle_incoming_action(runtime_incoming_event,runtime_incoming_part,
            f->battle.phase.mode,engine.common_pose.variant,f->battle.phase.flag_ee,
            resident.actor.actions.cleanup.reset_flags[3]!=0,ranks,&action)) {
        /* Ordinary2/3 are the verified mapping, not all GU status/death IDs.
         * Keep the unsupported selection visible as a production gap. */
        if(runtime_incoming_unhandled!=runtime_incoming_event && host_log)
            host_log("[DireMiralisRuntime] native incoming event=%u has no source selector yet\n",runtime_incoming_event);
        runtime_incoming_unhandled=runtime_incoming_event;return true;
    }
    unsigned disposition=DIRE_ADMISSION_REJECTED;
    /* The actual source selectors call25B5DF4 ->25A53E8(kind5).
     * em075's25ACF44 adjustment table is NULL. Keep the real readiness,
     * RNG and species pre-callback: kind3 skips2592A78, leaving charge
     * sounds/state alive when a real incoming hit interrupts7/16..22. */
    if(!dire_combat_owner_request(&resident.actor,category,action,5,&disposition))return dmcap_false(__FILE__,__func__,__LINE__);
    *changed=disposition==DIRE_ADMISSION_ACCEPTED;return true;
}
/* Retain GU's corpse timers, registration and terminal-category request,
 * after (and only after) the source death animation really finishes.
 * The four-word terminal descriptor is the existing fortress adaptation:
 * no donor clip, invented timeout, stage write or synthetic task clear. */
static bool runtime_death_step(bool *handled) {
    DireBattleFlow *f=&resident.actor.update.flow;
    *handled=false;
    if(!runtime_death_notified)return true;
    if(!runtime_death_native) {
        if(f->category!=11 || f->battle.phase.phase!=1)return true;
        unsigned done;
        if(!runtime_native(0xb0a84,&engine.native.actor,1,&done))return dmcap_false(__FILE__,__func__,__LINE__);
        if(!done)return true;
        runtime_death_native=true;
    }
    *handled=true;
    unsigned script=runtime_scratch+512+DIRE_REACTION_BYTES,result;
    const unsigned terminal[]={21,4,255,0};
    memcpy((void*)(GB+script),terminal,sizeof terminal);
    unsigned args[]={engine.native.actor,script,0};
    if(!runtime_native(u8(engine.native.actor+0x73e0)==12?0x76144:0xa134c,
                      args,3,&result))return dmcap_false(__FILE__,__func__,__LINE__);
    /* A rejected native request keeps category11. Publish only what the
     * native controller actually installed; never force corpse category12. */
    f->category=u8(engine.native.actor+0x73e0);
    f->action=u8(engine.native.actor+0x73e1);
    return true;
}
static bool runtime_frame(void *context) {
    (void)context;bool proceed=false;unsigned changed=0;
    runtime_capture_frames++;runtime_capture_state("frame-entry",0,false);
    /* Retained AD7B4 initializes5AC/528 to1. ADB3C's replaced A5198
     * prefix must retire those transient inhibits BEFORE the next scan.
     * BDD and native hit/push managers are unchanged; this is not a new
     * collision registration path. Do not run donor A5198's AI/timers. */
    unsigned a=engine.native.actor,r=engine.native.record,result;
    bool frozen=u8(a+0x73e4) || u8(a+0x73e5);
    memcpy((void*)(GB+r),(void*)(GB+r+0x40),12);put32(r+12,0);
    const unsigned transient[]={0x1b9,0x36a,0x341,0x342,0x343,0x918,0x919,0x91a,0x990};
    for(unsigned i=0;i<sizeof transient/sizeof transient[0];i++)
        *(uint8_t*)(GB+r+transient[i])=0;
    if(!frozen) {
        *(uint8_t*)(GB+r+0x991)=0;
        for(unsigned i=0;i<3;i++)*(uint8_t*)(GB+r+0x528+i)=0;
    }
    if(!runtime_native(0xbd4bc,&a,1,&result))return dmcap_false(__FILE__,__func__,__LINE__);
    /* A59FC's collision outputs only. Keep its native category permissions
     * and809FC death-action predicate without re-entering donor selection. */
    unsigned category=u8(a+0x73e0);
    if((category==8 || category==9 || category==16))*(uint8_t*)(GB+r+0x52a)=1;
    if(!u8(a+0x1054)) {
        unsigned fn=read32(read32(a)+0x9c);
        if(fn<MAIN || !runtime_native(fn-MAIN,&a,1,&result))return dmcap_false(__FILE__,__func__,__LINE__);
        if(result)*(uint8_t*)(GB+r+0x5ac)=1;
    }
    if(category==11 || category==14) {
        if(!(u8(r+0x1a8)&1))*(uint8_t*)(GB+r+0x5ac)=1;
        unsigned args[]={a,category,u8(a+0x73e1)};
        if(!runtime_native(0x809fc,args,3,&result))return dmcap_false(__FILE__,__func__,__LINE__);
        if(result==1)*(uint8_t*)(GB+r+0x5ac)=1;
        if(u8(a+0x1404)&4)*(uint8_t*)(GB+r+0x528)=1;
    }
    /* Request the private child root while the intro/action is running, not
     * for the first time at an impact. Pending is a native resource state;
     * it neither locks the actor nor fabricates a successful allocation. */
    runtime_shell001_poll();runtime_audio_poll();runtime_fx_poll();
    if(!runtime_fx_tick())return dmcap_false(__FILE__,__func__,__LINE__);
    if(!runtime_frames && host_log)host_log("[DireMiralisRuntime] frame entry failed=%u action=%u/%u mode=%u material=%04x\n",engine.failed,
        resident.actor.update.flow.category,resident.actor.update.flow.action,
        resident.actor.update.flow.battle.phase.mode,resident.actor.update.flow.battle.material);
    if(!runtime_operator(runtime_key_state()))return dmcap_false(__FILE__,__func__,__LINE__);
    if(runtime_intro_active() && resident.actor.update.flow.category!=13)
        runtime_intro_release(false);
    if(!dire_engine_resident_frame_begin(&resident))return dmcap_false(__FILE__,__func__,__LINE__);
    runtime_reaction_scale=(DireReactionScale){engine.common_pose.base_scale,engine.common_pose.scale_rate};
    runtime_reaction.reaction.source_step=engine.motion.frame.dt*.5f;
    /*25AE3C0 clears source8AA on every ordinary frame, BEFORE a new
     * encounter/reaction can set it through25AB514. GU record36A carries
     * that same interrupt-backup flag. Leaving the previous frame's1
     * makes82F80 save/clear734C again after an accepted action and loses
     * its still-live opcode14 return. Native stack push/pop stays native. */
    *(uint8_t*)(GB+engine.native.record+0x36a)=0;
    /* Source movie global211120C suppresses the encounter prefix. It must
     * not interrupt13/0 with a proximity roar while the film owns control. */
    if(!runtime_intro_active() && !runtime_death_native) {
        /*25A9030 ->25A8398 decrements once per main frame, not by dt. */
        if(!resident.actor.admission.field_f2 && !resident.actor.update.flow.pending &&
           runtime_stagger_hold>0)runtime_stagger_hold--;
        if(!runtime_perception())return dmcap_false(__FILE__,__func__,__LINE__);
        if(!runtime_incoming(&changed))return dmcap_false(__FILE__,__func__,__LINE__);
    }
    /*258AE20 also runs during de067/category13. Only the encounter and
     * incoming prefix above belongs behind the movie gate: suppressing
     * species here strands2592EC0's shoulder queues for the whole film.
     *21119B8=692 already suppresses the source phase-meter increment. */
    if(!runtime_death_native) {
        /*25AE574's species producer belongs before selection, not to the
         * native virtual hook omitted by this entire-frame replacement. */
        DireBattleUpdate *u=&resident.actor.update;
        if(!engine_native_read(NULL,engine.native.record+0x370,&u->part_health,4) ||
           !engine_native_read(NULL,engine.native.record+0x374,&u->part_max,4) ||
           !dire_combat_owner_species(&resident.actor,engine.motion.frame.dt))return dmcap_false(__FILE__,__func__,__LINE__);
        /* Source212D19C ->25AFFA8 excludes a BDD when REC976 intersects
         * its +0C condition mask. GU16C30C ->virtual370/A3CB0 consumes
         * the unchanged converted mask against native REC3B4. Publish
         * after the real part/HP producers and source258AE20 update,
         * before the retained native contact scan; keep meat/HP native. */
        *(uint16_t*)(GB+engine.native.record+0x3b4)=u->body_flags;
        unsigned char ranks[6];
        for(unsigned i=0;i<6;i++)ranks[i]=u8(engine.native.record+0x3bc+12*i);
        unsigned index=dire_visibility_index(ranks,resident.actor.tail.field_846);
        memcpy((void*)(GB+engine.native.actor+0x110),dire_visible[index],sizeof dire_visible[index]);
    }
    /* Native717B8 constructs1408 bit2 SET; B8C54 retains it and C3144
     * rejects sensing while it is set. The replaced ADB3C clears ONLY
     * this bit at ADBB8, AFTER A5198/perception, before action selection.
     * Retain that first-frame rejection and the genuine sight producer;
     * otherwise the constructor's one-frame gate becomes permanent. */
    put32(engine.native.actor+0x1408,read32(engine.native.actor+0x1408)&~4u);
    if(!runtime_death_native && !dire_engine_resident_frame_select(&resident,changed)) {
        if(host_log)host_log("[DireMiralisRuntime] frame selection failed\n");return dmcap_false(__FILE__,__func__,__LINE__);
    }
    bool death_handled;
    if(!runtime_death_step(&death_handled))return dmcap_false(__FILE__,__func__,__LINE__);
    if(death_handled)proceed=true;
    else if(!dire_engine_resident_action_group(&resident,&proceed)) {
        if(host_log)host_log("[DireMiralisRuntime] action group failed action=%u/%u\n",
            resident.actor.update.flow.category,resident.actor.update.flow.action);
        return dmcap_false(__FILE__,__func__,__LINE__);
    }
    /* Source25A47B0 installs EF/F0 only after admission. The retained
     * AD7B4 outer frame consumes the corresponding native identity at
     *73E0/73E1 BEFORE calling us next frame. Leaving constructor0/4 here
     * makes its real unchanged-action watchdog invoke donor D81BB0 and
     * relocate a monster whose source actions have actually progressed.
     * Publish the accepted current pair, including early-return groups;
     * never alter its clocks, cached previous pair, or pending request. */
    *(uint8_t*)(GB+engine.native.actor+0x73e0)=resident.actor.update.flow.category;
    *(uint8_t*)(GB+engine.native.actor+0x73e1)=resident.actor.update.flow.action;
    if(!proceed){runtime_capture_state("action-return",0,false);return true;}
#ifdef DIRE_RUNTIME_ACTION_OBSERVER
    DIRE_RUNTIME_ACTION_OBSERVER();
#endif
    dire_engine_resident_common_holds(&resident);
    if(!dire_engine_resident_pre_model(&resident)) {
        if(host_log)host_log("[DireMiralisRuntime] pre-model failed\n");return dmcap_false(__FILE__,__func__,__LINE__);
    }
    if(!runtime_draw_eligibility() || !dire_engine_owner_model_step(&engine)) {
        if(host_log)host_log("[DireMiralisRuntime] model failed\n");return dmcap_false(__FILE__,__func__,__LINE__);
    }
    if(!dire_engine_owner_position_store(&engine)) {
        if(host_log)host_log("[DireMiralisRuntime] position store failed\n");return dmcap_false(__FILE__,__func__,__LINE__);
    }
    if(!dire_engine_owner_motion_finish(&engine)) {
        if(host_log)host_log("[DireMiralisRuntime] motion finish failed mode=%u material=%04x\n",
            resident.actor.update.flow.battle.phase.mode,resident.actor.update.flow.battle.material);
        return dmcap_false(__FILE__,__func__,__LINE__);
    }
    runtime_capture_state("frame-exit",0,false);
    runtime_frames++;
    if(runtime_frames==1 && host_log)
        host_log("[DireMiralisRuntime] source natural EMC/action/model frame consumed\n");
    return true;
}
/* Completion re-enters source mode/admission/cleanup services. Capture the
 * fully installed resident/motion chain, not prepare's raw external leaves. */
static bool runtime_after_attach(void) {
    runtime_reaction_backend=(DireCombatNative){NULL,engine.native.actor,engine.native.record,
        runtime_reaction_native_call,engine_native_write};
    DireReactionNative reaction={.native=&runtime_reaction_backend,.read=engine_native_read,
        .scale=&runtime_reaction_scale};
    dire_combat_reaction_owner_bind(&runtime_reaction,&resident.actor,&reaction);
    return dire_reaction_native_upload(&runtime_reaction.reaction,runtime_scratch+512);
}
static DireEnginePrepareResult runtime_prepare(void *context,const DireCombatNative *native,
        unsigned bank,DireEngineOwner *out) {
    (void)context;
    if(out!=&engine || out->actor!=&resident.actor || !bank || !runtime_scratch)
        return DIRE_PREPARE_REJECTED;
    unsigned root,args[]={native->actor,0},row;
    if(!runtime_native(0x7109c,args,1,&root) || !root)return DIRE_PREPARE_PENDING;
    if(!runtime_native(0xbaaac,args,2,&row) || !row)return DIRE_PREPARE_PENDING;
    args[1]=1;
    if(!runtime_native(0xbaaac,args,2,&row) || !row ||
       !engine_native_read(NULL,row+4,&runtime_parameters.attack,4))return DIRE_PREPARE_PENDING;
    args[1]=2;
    if(!runtime_native(0xbaaac,args,2,&row) || !row ||
       !engine_native_read(NULL,row+8,&runtime_parameters.defense,4))return DIRE_PREPARE_PENDING;
    const DireActionTailHost services={.other={NULL,runtime_service,runtime_effect_flags},
        .resource=runtime_resource,.resource_kind=runtime_resource_kind};
    dire_engine_resident_configure(&resident,&services,NULL,runtime_capture,runtime_publish,
        runtime_think,runtime_frame);
    runtime_script=(DireCombatScriptOwner){.actor=&resident.actor,.read=engine_native_read};
    runtime_script_native=(DireScriptNative){&runtime_script,&engine.native};
    runtime_execution=(DireScriptExecution){.script=&runtime_script_native};
    runtime_root=(DireScriptRoot){.execution=&runtime_execution};
    runtime_schedule=(DireScriptSchedule){.root=&runtime_root};
    put32(native->actor+0x72f4,root);
    resident.actor.tail.instance_id=75;
    /* Scale2 comes from em075 status14; Size100/Sizeparam0 is fixed in the
     * actual assembled quest. Never scale mesh vertices a second time. */
    dire_source_common_reset_pre(&resident,&runtime_parameters,14);
    dire_engine_target_construct(&runtime_target);
    dire_engine_target_reset(&runtime_target,&resident.actor.update.flow.battle);
    memset(&runtime_route,0,sizeof runtime_route);
    engine.common_pose.global=runtime_scene_gate;
    engine.read=engine_native_read;
    dire_engine_owner_native_root_bind(&engine,runtime_scratch);
    runtime_keys=runtime_selection=runtime_frames=runtime_thinks=runtime_tokens=0;
    runtime_capture_frames=0;memset(&runtime_capture_last,0,sizeof runtime_capture_last);
    memset(runtime_damage_hunters,0,sizeof runtime_damage_hunters);
    runtime_damage_scan_samples=0;runtime_damage_last_scan=0;
    memset(&runtime_material,0,sizeof runtime_material);
    runtime_feedback_reset();
    runtime_incoming_active=runtime_incoming_captured=false;
    runtime_incoming_event=runtime_incoming_part=runtime_incoming_unhandled=0;
    runtime_stagger_hold=0;runtime_stagger_ready=0;
    runtime_draw_area=255;
    runtime_death_notified=runtime_death_native=false;
    runtime_point=1;runtime_seeded=false;
    runtime_disposition=DIRE_ADMISSION_REJECTED;
    if(!engine_native_read(NULL,native->record+0x40,
            resident.actor.update.flow.battle.position,12))return DIRE_PREPARE_REJECTED;
    resident.actor.update.flow.battle.phase.y=resident.actor.update.flow.battle.position[1];
    if(host_log)host_log("[DireMiralisRuntime] provider configured task298 actor=%08x; action integration only\n",native->actor);
    return DIRE_PREPARE_READY;
}

static bool runtime_script_scope(unsigned actor) {
    return runtime_execution.active && managed(actor);
}
static void runtime_interpreter_hook(Cpu *c) {
    if(!runtime_script_scope(c->r[0])){forward_original(c,MAIN+0x82f80);return;}
    Cpu *old=active_cpu;active_cpu=c;bool handled=false;
    unsigned a=c->r[0],guard=read32(a+0xba44);
    if(!dire_script_schedule_begin(&runtime_schedule,a,&handled)) {
        runtime_execution.callback_failed=true;c->r[0]=0;active_cpu=old;return;
    }
    /* Source group12 FF restart has no GU BA44 bit2 veto. Restore only
     * that donor bit afterwards, preserving real interpreter mutations. */
    put32(a+0xba44,guard&~2u);original(c,MAIN+0x82f80);
    put32(a+0xba44,(read32(a+0xba44)&~2u)|(guard&2u));active_cpu=old;
}
static void runtime_token_hook(Cpu *c) {
    if(runtime_script_scope(c->r[8]) && c->r[14]==MAIN+0x83778) {
        Cpu *old=active_cpu;active_cpu=c;
        unsigned resume;bool handled=false;
        if(!dire_script_schedule_native(&runtime_schedule,c->r[8],&resume,&handled) ||
           !runtime_route_token(c->r[8])) {
            runtime_execution.callback_failed=true;c->r[0]=0;active_cpu=old;return;
        }
        /* 83778 re-reads72F8 after this helper returns. Its return value
         * is the actual token operand length, never an opcode substitute. */
        c->r[0]=read32(c->r[8]+0x72f8);runtime_tokens++;
        active_cpu=old;
    }
    forward_original(c,MAIN+0x50ce0);
}
static void runtime_rng_hook(Cpu *c) {
    if(runtime_execution.active) {
        unsigned site=c->r[14]-MAIN;
        if(site==0x83290 || site==0x83764){c->r[0]=runtime_schedule.random;return;}
        if(site==0x8585c) {
            bool handled=false;
            if(!dire_script_schedule_redraw(&runtime_schedule,engine.native.actor,&c->r[0],&handled))
                runtime_execution.callback_failed=true;
            return;
        }
    }
    forward_original(c,MAIN+0x496f0);
}
static void runtime_scan_hook(Cpu *c) {
    if(runtime_script_scope(c->r[0]) && c->r[14]==MAIN+0x8584c && c->r[3]==1) {
        int operand;bool handled=false;
        if(!dire_script_schedule_percent(&runtime_schedule,c->r[0],&operand,&handled))
            runtime_execution.callback_failed=true;
        /*8583C keeps r2=opcode2;85840 passes the scan operand as the
         *fifth argument at caller SP. Changing r2 makes8E144 scan for a
         *random opcode and can dispatch its probability bytes as actions. */
        put32(c->r[13],(unsigned)operand);
    }
    forward_original(c,MAIN+0x8e144);
}
static void runtime_restart_hook(Cpu *c) {
    if(!runtime_script_scope(c->r[0])){forward_original(c,MAIN+0x8282c);return;}
    bool handled=false;
    if(!dire_script_execution_restart(&runtime_execution,c->r[0],c->r[1],&handled))
        runtime_execution.callback_failed=true;
    c->r[0]=0;
}
static void runtime_root_hook(Cpu *c) {
    if(runtime_script_scope(c->r[0])){c->r[0]=0;return;}
    forward_original(c,MAIN+0xb88f8);
}
static void runtime_status_hook(Cpu *c) {
    if(runtime_script_scope(c->r[0]) && c->r[1]==16 && c->r[14]==MAIN+0x836dc) {
        c->r[0]=0;return;
    }
    forward_original(c,MAIN+0x82020);
}
static void runtime_stage_hook(Cpu *c) {
    if(runtime_execution.active && c->r[14]==MAIN+0x8e960) {
        bool handled=false;
        if(!dire_script_root_stage(&runtime_root,engine.native.actor,c->r[1],&c->r[0],&handled))
            runtime_execution.callback_failed=true;
        return;
    }
    forward_original(c,MAIN+0x49224);
}
static void runtime_target_hook(Cpu *c) {
    if(!runtime_script_scope(c->r[0])){forward_original(c,MAIN+0xc46c8);return;}
    if(c->r[2]!=0){forward_original(c,MAIN+0xc46c8);return;}
    Cpu *old=active_cpu;active_cpu=c;
    unsigned r=engine.native.record;
    runtime_target.selector=u8(r+0x230);runtime_target.group=u8(r+0x232);
    resident.actor.update.flow.battle.target_kind=u8(r+0x234);
    bool ok;
    if(c->r[1]) {
        DireBattleHost services={NULL,runtime_service,NULL};
        float point[3];
        ok=engine_native_read(NULL,c->r[1],point,12) &&
            dire_engine_target_step(&runtime_target,&resident.actor.update.flow.battle,&services,point);
        if(ok)memcpy((void*)(GB+r+0x1d0),resident.actor.update.flow.battle.target,12);
    } else ok=runtime_target_step();
    if(!ok)runtime_execution.callback_failed=true;
    active_cpu=old;c->r[0]=0;
}
static void runtime_target_command_hook(Cpu *c) {
    if(!runtime_script_scope(c->r[0])){forward_original(c,MAIN+0x862cc);return;}
    unsigned p=c->r[1];
    if(c->r[2]!=0 || u8(p)!=0){forward_original(c,MAIN+0x862cc);return;}
    Cpu *old=active_cpu;active_cpu=c;
    DireBattleCommand q={.api=0x25a3b14,.a={u8(p+1),u8(p+2),u8(p+3)}};
    if(!runtime_service(NULL,&q))runtime_execution.callback_failed=true;
    active_cpu=old;c->r[0]=0;
}
static void runtime_water_query_hook(Cpu *c) {
    unsigned actor=c->r[0],p=c->r[1];
    if(!runtime_script_scope(actor) || u8(p)!=0 || u8(p+2)!=0) {
        forward_original(c,MAIN+0x87f6c);return;
    }
    /*25C3588: selected kind32C/context32D/index32E map to GU230/232/234.
     * Context10 is a mask, not a player index. Preserve opcode flags r29
     * (GU token byte3) and use the real typed registry resolvers. */
    Cpu *old=active_cpu;active_cpu=c;
    unsigned r=engine.native.record,selected=0,result=0;
    unsigned kind=u8(r+0x230),group=u8(r+0x232),index=u8(r+0x234),flags=u8(p+3);
    bool ok=true,water=false;
    if(index!=255) {
        if(kind==1) {
            unsigned args[]={actor,group,index};
            ok=runtime_native(0xc2eb4,args,3,&selected);
            water=ok && selected && u8(selected+0x2505)==2;
        } else if(kind==3 && !(flags&0x40u)) {
            /* PPC monster branch uses the registry index directly, without
             * context10 mask expansion; GU5CEB4 owns registry lookup. */
            unsigned args[]={read32(MAIN+0x1851fe0),index};
            ok=args[0] && runtime_native(0x5ceb4,args,2,&selected);
            if(ok && selected) {
                unsigned life=read32(selected+12)&7u,record=read32(selected+0x1428);
                water=(life==1 || life==2) && (selected==engine.native.actor?
                    resident.actor.update.flow.battle.phase.mode==2:
                    (record && u8(record+0x1ba)==2));
            }
        } else if(kind==2 && !(flags&0x80u)) {
            /*25AF8E4 accepts two source buddies. D044 WaterQuestAccess
             * suppresses combat buddy construction. Resolve a present GU
             * buddy honestly; there is no WaterSwim buddy-state producer.
             * Never read the unrelated hunter2505 field from a buddy. */
            unsigned buddy_index=index;
            if(group==10)buddy_index=(index&1u)?0:(index&2u)?1:255;
            if(buddy_index<2 && index<2) {
                unsigned args[]={actor,group,index};
                ok=runtime_native(0xc2f88,args,3,&selected);
            }
        }
    }
    if(ok && !water) {
        /* Exact GU88730 false continuation: use the real nested scanner,
         * not a boolean return that would execute the wrong EMC block. */
        unsigned args[]={0x4b,u8(p)},length=0,skip=0;
        ok=runtime_native(0x50c64,args,2,&length);
        unsigned scan[]={actor,p+length,0x4b,0};
        if(ok)ok=runtime_native(0x8e044,scan,4,&skip);
        unsigned end[]={p+length+skip};
        if(ok)ok=runtime_native(0x50ce0,end,1,&result);
        if(ok)result=(unsigned)(int)(int16_t)(skip+result+1);
    }
    if(!ok)runtime_execution.callback_failed=true;
    active_cpu=old;c->r[0]=result;
}
static bool dire_runtime_register(void) {
    uint32_t (*allocate)(uint32_t)=NULL;
    *(FARPROC*)&allocate=GetProcAddress(GetModuleHandleW(NULL),"hle_alloc");
    if(!allocate)return dmcap_false(__FILE__,__func__,__LINE__);
    if(!runtime_scratch)runtime_scratch=allocate(512+DIRE_REACTION_BYTES+16);
    if(!runtime_scratch || !span(runtime_scratch,512+DIRE_REACTION_BYTES+16))return dmcap_false(__FILE__,__func__,__LINE__);
    dire_miralis_host_source_provider_async(runtime_prepare,NULL);
    return true;
}
#endif
