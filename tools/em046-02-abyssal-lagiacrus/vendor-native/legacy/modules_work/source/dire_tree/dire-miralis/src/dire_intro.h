/* de067 / event692: monster-specific DMEM transport. GU retains its event
 * camera stack, model player and first-area placement. Lifetime policy is
 * shared with mh3u-runtime; movie shells use the existing54 consumers. */
#ifndef DIRE_INTRO_H
#define DIRE_INTRO_H
#include "../../mh3u-runtime/gu_camera_event.h"
#include "dire_intro_data.h"
static struct {
    Mh3uCameraOwnership owner;
    float clock,previous;
    unsigned level,record,action,event_frame,audio_stqr;
    bool applying,audio_playing;
} runtime_intro;
static struct {unsigned root,widgets[24],visible;} runtime_intro_hud;

/* 3U de067 starts demo_67_bgm + demo_67_se (both seq 40, db=-3.00) at frame 0.
 * Mix them sample-locked into bgm_bt STQR sequence 0x9e2 (de067_intro.opus),
 * drive via GU native sSoundManager (0xbf1364 / 0xbf1af8 / 0xbf178c), and
 * release cleanly on cutscene end, skip, camera reset, or actor destruction. */
static void runtime_intro_audio_start(void) {
    if(runtime_intro.audio_playing)return;
    unsigned mgr=read32(MAIN+0x1896f38),bgm=read32(MAIN+0x1896f5c);
    unsigned stqr=bgm?read32(bgm+6788):0;
    if(!mgr || !stqr)return;
    unsigned seq_args[]={stqr,0x9e8u},seq_ptr=0;
    if(!runtime_native(0xb6d72c,seq_args,2,&seq_ptr) || !seq_ptr)return;
    unsigned play_args[]={mgr,stqr,0x9e8u,0xffffffffu,0,0},res=0;
    if(runtime_native(0xbf1364,play_args,6,&res)) {
        runtime_intro.audio_playing=true;
        runtime_intro.audio_stqr=stqr;
    }
}
static void runtime_intro_audio_stop(bool immediate) {
    if(!runtime_intro.audio_playing)return;
    unsigned mgr=read32(MAIN+0x1896f38),bgm=read32(MAIN+0x1896f5c);
    unsigned stqr=bgm?read32(bgm+6788):0,res=0;
    if(mgr && stqr && stqr==runtime_intro.audio_stqr) {
        if(immediate) {
            unsigned stop_args[]={mgr,stqr,0x9e8u,0xffffffffu,0};
            runtime_native(0xbf178c,stop_args,5,&res);
        } else {
            unsigned fade_args[]={mgr,stqr,0x9e8u,0xffffffffu,500u,0};
            runtime_native(0xbf1af8,fade_args,6,&res);
        }
    }
    runtime_intro.audio_playing=false;
    runtime_intro.audio_stqr=0;
}

static bool runtime_intro_active(void) {
    return runtime_intro.owner.state==MH3U_CAM_WAITING ||
        runtime_intro.owner.state==MH3U_CAM_PLAYING;
}
static bool runtime_intro_owned(void) {
    Mh3uCameraOwnership *o=&runtime_intro.owner;
    unsigned m=read32(MAIN+0x184d750);
    return o->state==MH3U_CAM_PLAYING && m && read32(m+0x54)==o->camera_ptr &&
        read32(o->stack_ptr+0x39c)>=runtime_intro.level;
}
static bool runtime_intro_request(unsigned action) {
    unsigned disposition;
    return dire_combat_owner_request(&resident.actor,13,action,1,&disposition) &&
        disposition==DIRE_ADMISSION_ACCEPTED;
}
static void runtime_intro_release(bool exit_action) {
    Mh3uCameraOwnership *o=&runtime_intro.owner;
    runtime_intro_audio_stop(!exit_action);
    if(o->state==MH3U_CAM_PLAYING && o->stack_ptr &&
       read32(o->stack_ptr+0x39c)==runtime_intro.level) {
        unsigned args[]={o->stack_ptr,0},result;float blend[]={1};
        if(!call(0x1635c,args,2,blend,1,&result))engine.failed=true;
    }
    mh3u_cam_release(o);
    /*20FE0D8 ->20FF01C only replaces the movie action it registered.
     * A reaction/destruction which already replaced it keeps its control. */
    DireBattleFlow *f=&resident.actor.update.flow;
    resident.action.flag_1=1;
    if(exit_action && f->category==13 && f->action==0 &&
       !runtime_intro_request(1))engine.failed=true;
}
static float runtime_intro_curve(const DireIntroCurveKey *k,unsigned n,float t) {
    unsigned i=0;
    while(i+1<n && (float)k[i+1].time<=t)i++;
    if(t<=(float)k[i].time || i+1==n)return k[i].value;
    /*205B814, preserving each single-precision operation and FMA order. */
    float f13=(float)k[i+1].time-(float)k[i].time;
    float f6=t-(float)k[i].time,f11=f6*f6,f8=1.f/f13;
    float f12=f11*f6;f13=3.f*f11;
    float f9=f8*f8,f10=f12*f9;f12=f13*f9;
    f13=f10+f10;f9=f11*f8;f11=f13*f8;
    f13=f10-f9;f10=f11-f12;f12=f12-f11;
    f11=f10+1.f;f12=k[i+1].value*f12;
    float f0=f13-f9;f12=fmaf(k[i].value,f11,f12);
    f0=f0+f6;f0=fmaf(k[i].outgoing,f0,f12);
    return fmaf(k[i+1].incoming,f13,f0);
}
static unsigned runtime_intro_angle(float degrees) {
    /*20FE1E4: 65535 preserves the current angle BEFORE this conversion. */
    float value=degrees<0?degrees+360.f:degrees;
    value=value*65536.f;value=value/360.f;value=value+.5f;
    return dire_common_pose_integer(value)&65535u;
}
static bool runtime_intro_pose(const float xyz[3],const float degrees[3]) {
    DireBattleState *b=&resident.actor.update.flow.battle;
    for(unsigned i=0;i<3;i++) {
        if(xyz[i]!=65535.f)b->position[i]=xyz[i];
        if(degrees[i]!=65535.f)engine.common_pose.angle[i]=runtime_intro_angle(degrees[i]);
    }
    b->phase.y=b->position[1];b->direction=engine.common_pose.angle[1];
    /*20FE190 also owns previous50. Native record50 is ANGLES, so the
     * source previous vector must go to the existing source wall owner. */
    memcpy(engine.wall.previous,b->position,12);
    return engine_native_write(NULL,engine.native.record+0x40,b->position,12);
}
static bool runtime_intro_rate(float factor) {
    /*25B93D8 ->2278ADC: do not change common movement/rage parameters.
     * Native primary4F0/4F4/50C are the verified source290/294/2AC pair.
     * Keep the source expression order rather than GU53A0F8's reassociation. */
    float rate=resident.actor.common.movement_rate*factor,remaining,duration;
    engine.playback.state.factor_8e4=factor;
    if(!engine_native_read(NULL,engine.native.actor+0x4f4,&remaining,4) ||
       !engine_native_read(NULL,engine.native.actor+0x4f0,&duration,4) ||
       !engine_native_write(NULL,engine.native.actor+0x50c,&rate,4))return dmcap_false(__FILE__,__func__,__LINE__);
    if(remaining>0 && rate!=0) {
        float ratio=remaining/duration;
        remaining=(ratio*engine.playback.state.duration_d6c)/rate;
        duration=engine.playback.state.duration_d6c/rate;
        return engine_native_write(NULL,engine.native.actor+0x4f4,&remaining,4) &&
            engine_native_write(NULL,engine.native.actor+0x4f0,&duration,4);
    }
    return true;
}
static bool runtime_intro_apply(const DireIntroRecord *r,unsigned index) {
    const DireIntroAction *a=&dire_intro_actions[r->first+index];
    if(index==0 && (r->flags&4))engine.common_pose.base_scale=r->scale;
    DireBattleCommand q={.api=a->layer?DM_PLAY:DM_PLAY_DEFAULT,
        .a={a->motion,(unsigned)(int)(a->blend*a->speed),(unsigned)(int)a->start,1}};
    return dire_engine_playback_call(&engine.playback,&q) &&
        runtime_intro_rate(a->speed) && runtime_intro_pose(a->position,a->angles);
}
static bool runtime_intro_due(float frame) {
    /*20FE0F0 truncates the half-frame threshold, not the clock. */
    return runtime_intro.clock>=(float)(int)((float)(int16_t)(int)frame*.5f);
}
/* Original2599234 is the movie-only secondary presentation consumer. It
 * must run with the accepted movie clock, not wait for13/1 battle rain.
 * The original258A714 descriptor is retained until construction samples the
 * live joint. Kind3 descriptors contain absolute world positions. */
static bool runtime_intro_fx(void) {
    if(!runtime_intro_owned())return true;
    while(runtime_intro.event_frame<sizeof dire_intro_fx_events/sizeof *dire_intro_fx_events) {
        const DireIntroFxEvent *e=dire_intro_fx_events+runtime_intro.event_frame;
        if(runtime_intro.clock*2.f<e->time)break;
        if(e->api==0x2592ec0) {
            DireBattleCommand q={.api=e->api,.a={e->table,e->base}};
            if(!runtime_service(NULL,&q))return dmcap_false(__FILE__,__func__,__LINE__);
        } else if(e->api==0x258a8c0) {
            DireBattleHost services={NULL,runtime_service,NULL};
            if(!dire_burst_clear_effects(&resident.actor.update.flow.battle,&services))return dmcap_false(__FILE__,__func__,__LINE__);
        } else {
            DireShell054Launch launch=e->launch;
            if(launch.kind<2)for(unsigned i=0;i<3;i++)launch.local[i]*=
                (engine.common_pose.base_scale*engine.common_pose.scale_rate)/2.f;
            if(!runtime_shell054_submit(NULL,&launch))return dmcap_false(__FILE__,__func__,__LINE__);
        }
        runtime_intro.event_frame++;
    }
    return true;
}
static bool runtime_intro_action(void) {
    DireBattleFlow *f=&resident.actor.update.flow;DirePhase *p=&f->battle.phase;
    if(f->action==1) {
        if(!p->phase) {
            p->phase=1;
            if(!dire_engine_resident_mode(&resident,2) ||
               !runtime_intro_apply(&dire_intro_records[9],0))return dmcap_false(__FILE__,__func__,__LINE__);
            resident.action.flag_1=1;
            DireBattleCommand q={.api=DM_PLAY_DEFAULT,.a={1,0,0,0}};
            if(!dire_engine_playback_call(&engine.playback,&q))return dmcap_false(__FILE__,__func__,__LINE__);
            /*259279C/2592810: the rain belongs to the persistent species
             * owner, so a following roar must not cancel it. The separate
             * three dual stop-sound requests are still an audio gap. */
            DireBattleHost services={NULL,runtime_service,NULL};
            if(!dire_burst_clear_effects(&f->battle,&services))return dmcap_false(__FILE__,__func__,__LINE__);
            f->battle.charge_state=0;
            return dire_burst_start(&f->battle,7,0,&services);
        }
        DireActionTailHost tail=dire_action_owner_tail(&resident.actor.actions);
        DireBattleHost host={&tail,dire_action_tail_call,dire_action_tail_flags};
        /* Keep the same request wrapper used by the ordinary species
         * dispatcher:25B5734 ->25B5588 ->admission, then set rethink. */
        DireActionAdmissionHost admission={tail.state->admission,host};
        DireBattleHost admitted={&admission,dire_admission_call,dire_admission_flags};
        DireFlowDispatch flow={f,&admitted};
        DireBattleHost wrapped={&flow,dire_flow_service,dire_flow_effect_flags};
        return dire_battle_finish(&f->battle,true,&wrapped);
    }
    if(f->action!=0)return true;
    if(runtime_intro.owner.state!=MH3U_CAM_PLAYING)return true;
    resident.action.field_a34=1;engine.height.flag_2c0=1;
    resident.hold_translation=resident.hold_rotation=1;engine.height.flag_2c3=1;
    if(p->phase>=3)return true;
    if(!p->phase) {
        p->phase=1;runtime_intro.record=runtime_intro.action=0;
        if(!dire_engine_resident_mode(&resident,0))return dmcap_false(__FILE__,__func__,__LINE__);
    }
    const DireIntroRecord *r=&dire_intro_records[runtime_intro.record];
    if(p->phase==1) {
        if(!runtime_intro_apply(r,runtime_intro.action))return dmcap_false(__FILE__,__func__,__LINE__);
        bool visible=dire_intro_actions[r->first+runtime_intro.action].flags!=0;
        resident.action.flag_1=(uint8_t)visible;
        if(!visible) {
            const float hidden[]={10000,10000,10000},keep[]={65535,65535,65535};
            if(!runtime_intro_pose(hidden,keep))return dmcap_false(__FILE__,__func__,__LINE__);
        }
        p->phase=2;
    }
    if(r->flags&1) {
        float values[6],t=(runtime_intro.clock+runtime_intro.clock)-r->time;
        f->battle.source_d18=1;
        for(unsigned i=0;i<6;i++)values[i]=runtime_intro_curve(r->curve[i],r->keys[i],t);
        if(!runtime_intro_pose(values,values+3))return dmcap_false(__FILE__,__func__,__LINE__);
    }
    unsigned next_record=runtime_intro.record,next_action=runtime_intro.action+1;
    if(next_action>=r->count){next_record++;next_action=0;}
    if(next_record>=10)return true;
    const DireIntroRecord *next=&dire_intro_records[next_record];
    float trigger=dire_intro_actions[next->first+next_action].trigger;
    bool due=false;
    if(trigger<0) {
        if(trigger==-1)due=(u8(engine.native.actor+0x4b6)&4)!=0;
        else due=runtime_intro_due(next->time-1.f);
        if(due && trigger==-3){p->phase=10;runtime_intro.record=runtime_intro.action=0;return true;}
    } else due=runtime_intro_due((next->time+trigger)-1.f);
    if(due){p->phase=1;runtime_intro.record=next_record;runtime_intro.action=next_action;}
    return true;
}

static bool runtime_intro_sample(float clock,DireIntroCameraKey *out) {
    float time=clock+clock;unsigned i=0;
    while(dire_intro_camera_keys[i].time>=0 && (float)dire_intro_camera_keys[i].time<time)i++;
    if(dire_intro_camera_keys[i].time<0)return dmcap_false(__FILE__,__func__,__LINE__);
    *out=dire_intro_camera_keys[i];
    if(i && time!=(float)out->time) {
        const DireIntroCameraKey *a=&dire_intro_camera_keys[i-1];
        float t=(time-(float)a->time)/(float)(out->time-a->time);
        for(unsigned k=0;k<3;k++) {
            out->eye[k]=fmaf(out->eye[k]-a->eye[k],t,a->eye[k]);
            out->target[k]=fmaf(out->target[k]-a->target[k],t,a->target[k]);
        }
        out->roll=fmaf(out->roll-a->roll,t,a->roll);out->fov=fmaf(out->fov-a->fov,t,a->fov);
    }
    return true;
}
static void runtime_intro_camera_record(const DireIntroCameraKey *p,float out[16]) {
    memset(out,0,64);out[0]=p->fov;
    memcpy(out+4,p->eye,12);memcpy(out+8,p->target,12);
    /*227E184 ->227D134 uses a4096-bin roll, including de067's nonzero
     * bins. Translate its rotation about view Z into GU's look-at up.
     * Native view normalization/trigonometric rounding is a boundary. */
    float radians=-(p->roll*0.01745329424738884f);
    float biased=fmaf(radians,651.8986206054688f,12582912.f);unsigned bits;
    memcpy(&bits,&biased,4);float angle=(float)(bits&4095u)*0.0015339807878856412f;
    float s=sinf(angle),c=cosf(angle),z[3],right[3],up[3];
    for(unsigned i=0;i<3;i++)z[i]=p->eye[i]-p->target[i];
    float length=sqrtf(z[0]*z[0]+z[1]*z[1]+z[2]*z[2]);
    for(unsigned i=0;i<3;i++)z[i]/=length;
    length=sqrtf(z[0]*z[0]+z[2]*z[2]);
    right[0]=z[2]/length;right[1]=0;right[2]=-z[0]/length;
    up[0]=z[1]*right[2];up[1]=z[2]*right[0]-z[0]*right[2];up[2]=-z[1]*right[0];
    for(unsigned i=0;i<3;i++)out[12+i]=fmaf(right[i],s,up[i]*c);
}
static void runtime_intro_area_hook(Cpu *c) {
    unsigned q=c->r[1];bool ours=span(q,18) && dire_quest_id(read32(q+8)) && u8(q+16)==1;
    forward_original(c,MAIN+0x3ad988);
    if(ours)c->r[0]=1; /* source descriptor101FBEA0+3; only FIRST entry */
}
static void runtime_intro_consumer_hook(Cpu *c) {
    if(runtime_intro_owned() && !runtime_intro.applying &&
       c->r[0]==runtime_intro.owner.stack_ptr && c->r[1]==runtime_intro.owner.camera_ptr) {
        c->r[0]=0;return;
    }
    forward_original(c,MAIN+0x149c0);
}
static void runtime_intro_reset_hook(Cpu *c) {
    Cpu *old=active_cpu;active_cpu=c;
    if(runtime_intro.owner.state==MH3U_CAM_PLAYING && c->r[0]==runtime_intro.owner.camera_ptr)
        runtime_intro_release(true);
    forward_original(c,MAIN+0x1e954);active_cpu=old;
}
static void runtime_intro_hunter_hook(Cpu *c) {
    if(runtime_intro.owner.state==MH3U_CAM_PLAYING && !runtime_intro_owned()) {
        Cpu *old=active_cpu;active_cpu=c;runtime_intro_release(true);active_cpu=old;
    }
    if(mh3u_cam_should_lock_hunter(&runtime_intro.owner,c->r[0])){c->r[0]=0;return;}
    forward_original(c,MAIN+0x29b8e8);
}
static void runtime_intro_hud_hook(Cpu *c) {
    Cpu *old=active_cpu;active_cpu=c;
    unsigned hud=c->r[0],table=read32(hud+0x34),result;
    bool movie=runtime_intro_owned();
    if(runtime_intro_hud.root && (!movie || runtime_intro_hud.root!=hud)) {
        if(runtime_intro_hud.root==hud && u8(hud+0xf0))for(unsigned i=0;i<24;i++)
            if((runtime_intro_hud.visible&(1u<<i)) && read32(table+4*i)==runtime_intro_hud.widgets[i])
                invoke(0x65cbe8,hud,i,0,0,&result);
        memset(&runtime_intro_hud,0,sizeof runtime_intro_hud);
    }
    forward_original(c,MAIN+0x66601c);
    if(movie) {
        runtime_intro_hud.root=hud;
        for(unsigned i=0;i<24;i++) {
            unsigned widget=read32(table+4*i);
            if(widget!=runtime_intro_hud.widgets[i]) {
                runtime_intro_hud.widgets[i]=widget;runtime_intro_hud.visible&=~(1u<<i);
                if(widget && u8(widget+0x18))runtime_intro_hud.visible|=1u<<i;
            }
            invoke(0x65cc0c,hud,i,0,0,&result);
        }
    }
    active_cpu=old;
}
static void runtime_intro_camera_hook(Cpu *c) {
    Cpu *old=active_cpu;active_cpu=c;
    unsigned camera=c->r[0],stack=camera+0x490;
    forward_original(c,MAIN+0x1de34);
    if(runtime_intro.owner.state==MH3U_CAM_PLAYING && !runtime_intro_owned())runtime_intro_release(true);
    unsigned manager=read32(MAIN+0x184d750);
    bool ours=bootstrap.complete && !dm.blocked && managed(dm.actor) && manager && read32(manager+0x54)==camera;
    if(ours && runtime_intro.owner.state==MH3U_CAM_WAITING) {
        unsigned world=read32(MAIN+0x188ca48),registry=read32(MAIN+0x1885b58),hunter=0;
        /* Source211166C..2111688 checks the CURRENT area, not GU's pending
         * or previous transition fields. Those retain history on task reentry.
         * Real bound hunter/camera and resource acceptance remain mandatory. */
        bool local=registry && invoke(0x276278,registry,0,0,0,&hunter);
        if(world && u8(world+0x49)==1 && local && hunter && u8(hunter+0x1054)==1 &&
           read32(camera+0x85c)==hunter && resident.actor.update.flow.battle.area==1 &&
           resident.actor.update.flow.category==13 && resident.actor.update.flow.action==0 &&
           runtime_fx_poll() && runtime_shell001_poll()) {
            DireIntroCameraKey p;float record[16];runtime_intro_sample(0,&p);runtime_intro_camera_record(&p,record);
            memcpy((void*)(GB+runtime_scratch+32),record,64);
            unsigned args[]={stack,runtime_scratch+32,0},result;float blend[]={1};
            if(call(0x162a8,args,3,blend,1,&result) && result) {
                runtime_intro.owner.hunter_ptr=hunter;
                mh3u_cam_on_accept(&runtime_intro.owner,camera,stack,true);
                runtime_intro.clock=runtime_intro.previous=0;runtime_intro.level=read32(stack+0x39c);
                runtime_intro_audio_start();
                if(host_log)host_log("[DireMiralisRuntime] de067 accepted native camera=%08x hunter=%08x area1 level=%u audio=%u\n",
                    camera,hunter,runtime_intro.level,(unsigned)runtime_intro.audio_playing);
            }
        }
    }
    if(ours && runtime_intro_owned()) {
        DireIntroCameraKey p;
        if(!runtime_intro_sample(runtime_intro.clock,&p))runtime_intro_release(true);
        else {
            float record[16];runtime_intro_camera_record(&p,record);
            memcpy((void*)(GB+stack+0x110+64*runtime_intro.level),record,64);
        }
        /* Even the end frame applies the popped native stack, restoring the
         * actual preceding camera owner. No synthetic movie-done flag. */
        unsigned result;runtime_intro.applying=true;
        if(!invoke(0x149c0,stack,camera,0,0,&result)){engine.failed=true;runtime_intro_release(true);}
        runtime_intro.applying=false;
        if(runtime_intro_owned()) {
            unsigned core=read32(MAIN+0x2126764);float dt;
            if(core && engine_native_read(NULL,core+104,&dt,4)) {
                runtime_intro.previous=runtime_intro.clock;runtime_intro.clock+=dt*.5f;
            }
        }
    }
    active_cpu=old;
}
#endif
