/* JP2333E54 trail controllers, carried by private PEL units. Joint positions
 * use GU's completed world-matrix copier, also used by the existing effects. */
#include "../build/weapon-hammer/effects/water_hm_effect_data.h"
static uint32_t hm_fx_bank;
static struct {uint32_t actor;unsigned generation,phase,previous;float age,timer;} hm_charge_fx[4];
typedef struct {uint32_t actor,unit;unsigned selector,joint;float remaining,scale;} WaterHmTrail;
static WaterHmTrail hm_trails[64];
static struct {uint32_t actor;unsigned generation,motion;float previous;} hm_fx_clocks[4];
/* GU virtual130 returns embedded Ref. PEL stores that handle and resolves
 * virtual4 to the actor; it is not the actor/joint matrix interface. */
static bool water_hm_fx_position(uint32_t a,unsigned joint,float length,float pos[3]) {
    uint32_t matrix=scratch+1008,r=0;
    if(!invoke(0xc1660,a,joint,matrix,0,&r))return false;
    for(unsigned i=0;i<3;i++)pos[i]=f32(matrix+48+4*i)+length*f32(matrix+32+4*i);
    return true;
}
static void water_hm_fx_wake_child(uint32_t a);
#include "water_hm_models.h"
static void water_hm_fx_stop(uint32_t a) {
    water_hm_models_stop(a);
    for(unsigned i=0;i<4;i++)if(hm_charge_fx[i].actor && (!a || hm_charge_fx[i].actor==a)) {
        water_hm_audio_charge_event(hm_charge_fx[i].actor,3);
        memset(&hm_charge_fx[i],0,sizeof hm_charge_fx[i]);
    }
    for(unsigned i=0;i<64;i++)if(hm_trails[i].unit && (!a || hm_trails[i].actor==a)) {
        uint32_t unit=hm_trails[i].unit,r=0;hm_trails[i]=(WaterHmTrail){0};
        invoke(0x32a400,unit,1,0,0,&r);
    }
    for(unsigned i=0;i<4;i++)if(!a || hm_fx_clocks[i].actor==a)
        memset(&hm_fx_clocks[i],0,sizeof hm_fx_clocks[i]);
}
static void water_hm_fx_cleanup_hook(Cpu *c) {
    for(unsigned i=0;i<64;i++)if(hm_trails[i].unit==c->r[0])hm_trails[i]=(WaterHmTrail){0};
}
/* GU327BAC consumes colour from its own embedded31D descriptor. Source
 * child+210 is NOT the same field: in GU that is the parent unit pointer. */
static void water_hm_fx_prewarm(void) {
    if(!hm_fx_bank)hm_fx_bank=water_hm_audio_load(MAIN+0x1889fdc,"water\\hmfx\\bank");
    water_hm_models_prewarm();
}
/* JP actor virtual124 reads REC128, written by2135B28's scene floor query.
 * GU2E846C uses18192C for that query. Call only the query, with a private
 * collision result, so its land-mode/position writer never runs underwater. */
static void water_hm_fx_spawn_one(uint32_t a,unsigned selector,unsigned index,float age) {
    unsigned slot=64;
    for(unsigned i=0;i<64;i++)if(!hm_trails[i].unit){slot=i;break;}
    uint32_t manager=read32(MAIN+0x188a0d4),handle=0,unit=0,r=0;
    if(slot==64 || !manager || !hm_fx_bank || !read32(MAIN+0x2126f48))return;
    float pos[3];
    unsigned joint=selector==4?4:selector==3?2:selector<2?8:1;
    if(!water_hm_fx_position(a,joint,selector<2?180:0,pos))return;
    if(selector==4)pos[1]-=3;
    if(selector==3){float surface;if(!water_ls_surface(a,&surface))return;pos[1]=surface+5;}
    uint32_t proof=scratch+704;
    if(!invoke(0x40b10,proof,0,0,0,&r))return;
    put32(proof+0x14,1);memcpy((void*)(GB+proof+0x20),pos,12);
    /* Source2379FB8 is a scalar emission multiplier (child+1B0), not
     * uCoord's XYZ transform. Apply it to the completed native child below. */
    if(!invoke(0x3268d8,manager,hm_fx_bank,0,0,&handle) || !handle)return;
    uint32_t id=read32(handle+4);
    if(id!=UINT32_MAX && invoke(0x3288c4,416,16,0,0,&unit) && unit) {
        invoke(0x328900,unit,0,0,0,&r);
        uint32_t args[]={manager,unit,id,2,index,proof+16};
        if(call(MAIN+0x3267d0,args,6,NULL,0,&r) && r)
            hm_trails[slot]=(WaterHmTrail){.actor=a,.unit=unit,.selector=selector,.joint=joint,
                .remaining=(selector==0?20.f:selector==1?40.f:-1.f)-(selector<2?age:0),
                .scale=selector==101?age:selector==113?1.5f:selector==117?2:1};
        else {
            uint32_t destroy=read32(read32(unit)+4);
            if(destroy)call(destroy,&unit,1,NULL,0,&r);
        }
    }
    invoke(0x326c78,manager,handle,0,0,&r);
}
static void water_hm_fx_spawn(uint32_t a,unsigned selector,float age) {
    unsigned index=selector<2?selector:selector==4?2:3;
    water_hm_fx_spawn_one(a,selector,index,age);

}
static void water_hm_fx_wake_child(uint32_t a) {
    float surface;
    /* Original20D247C only constructs for the local actor. */
    if(a==s.actor && water_ls_surface(a,&surface) && f32(a+0x44)<surface-15)
        water_hm_fx_spawn(a,4,0);
}
static bool water_hm_fx_scene_period(uint32_t a) {
    /* Same paused quest-clock adapter as water_abyssal_natural_fx.h:
     * GU6BCB54 ->3F83A8; JP2118B88 ->205F214 period15. */
    uint32_t game=read32(MAIN+0x188ca48),core=read32(MAIN+0x2126764);
    if(!game || !core || !(f32(a+0x1c)>0))return false;
    float now=((float)u32(game+52)*60+f32(game+56))*.5f;
    float before=now-f32(core+104)*.5f;
    return before>=0 && (uint32_t)(now/15)!=(uint32_t)(before/15);
}
static void water_hm_charge_fx_tick(uint32_t a,float dt) {
    const WaterHmRuntime *runtime=a==s.actor?&hm:&water_hm_peer(a,false)->runtime;
    bool charging=runtime->mode==HM_ACTION && ((runtime->request>=42 && runtime->request<=47) || runtime->request==55);
    unsigned slot=4;for(unsigned i=0;i<4;i++)if(hm_charge_fx[i].actor==a){slot=i;break;}
    if(!charging) {
        if(slot<4) {
            water_hm_audio_charge_event(a,3);
            memset(&hm_charge_fx[slot],0,sizeof hm_charge_fx[slot]);
        }
        for(unsigned i=0;i<64;i++)if(hm_trails[i].actor==a && hm_trails[i].selector==14) {
            uint32_t r=0;invoke(0x32a400,hm_trails[i].unit,1,0,0,&r);hm_trails[i]=(WaterHmTrail){0};
        }
        return;
    }
    if(slot==4) {
        for(unsigned i=0;i<4;i++)if(!hm_charge_fx[i].actor){slot=i;break;}
        if(slot==4)return;
        hm_charge_fx[slot].actor=a;hm_charge_fx[slot].previous=0;
        water_hm_audio_charge_event(a,0);
        water_hm_fx_spawn_one(a,14,4,0);water_hm_fx_spawn_one(a,101,5,.5f);
    }
    typeof(hm_charge_fx[0]) *state=&hm_charge_fx[slot];
    unsigned level=runtime->charge.level,phase=state->phase;
    unsigned joint=phase==2?12:1;
    float scale=phase==2?.5f:phase==1?1:fminf(.03f*(state->age+dt),.6f);
    if(!phase && level==1 && state->previous==0) {
        water_hm_audio_charge_event(a,1);
        state->phase=1;water_hm_fx_spawn_one(a,101,5,1);
        /* The source transition retains the preceding scale this update. */
        scale=fminf(.03f*state->age,.6f);
    } else if(phase==1 && level==2 && state->previous==1) {
        water_hm_audio_charge_event(a,2);
        state->phase=2;state->timer=4;
        water_hm_fx_spawn_one(a,113,6,0);water_hm_fx_spawn_one(a,115,7,0);
    } else if(phase==2 && state->timer>=0) {
        state->timer-=dt;if(state->timer<0)water_hm_fx_spawn_one(a,117,8,0);
    }
    state->previous=level;state->age+=dt;
    for(unsigned i=0;i<64;i++)if(hm_trails[i].actor==a && hm_trails[i].selector==14) {
        hm_trails[i].scale=scale;hm_trails[i].joint=joint;
    }
}
static void water_hm_fx_colour_hook(Cpu *c) {
    uint32_t child=c->r[0],parent=read32(child+528);
    for(unsigned i=0;i<64;i++)if(hm_trails[i].unit==parent && hm_trails[i].selector>=14) {
        /* GU9B9658 stores s0 into this exact uEPV scalar. No virtual call
         * or guessed entity scale offset is involved. */
        putf(child+0x1b0,hm_trails[i].scale);
        if(hm_trails[i].selector!=14)break;
        put32(child+724,0xff96ffe6);*(uint8_t*)(GB+child+695)=0;
        *(uint8_t*)(GB+child+738)=1;*(uint8_t*)(GB+child+739)=0;break;
    }
}
static void water_hm_fx_tick(uint32_t a) {
    unsigned motion=water_hm_audio_motion(a);
    if(!motion){water_hm_fx_stop(a);return;}
    float dt=f32(a+0x1c)*.5f;if(!(dt>0))return;
    water_hm_fx_prewarm();
    if(motion==1050 || motion==1051 || motion==1052 || motion==1057) {
        float surface;
        if(water_ls_surface(a,&surface) && f32(a+0x44)+50>=surface && water_hm_fx_scene_period(a))
            water_hm_fx_spawn(a,3,0);
    }
    water_hm_models_tick(a,dt);
    water_hm_charge_fx_tick(a,dt);

    for(unsigned i=0;i<64;i++) {
        WaterHmTrail *t=&hm_trails[i];if(!t->unit || t->actor!=a)continue;
        if(t->selector<2)t->remaining-=dt;
        if((t->selector<2) && t->remaining<0) {
            uint32_t unit=t->unit,r=0;*t=(WaterHmTrail){0};invoke(0x32a400,unit,1,0,0,&r);
        } else if(t->selector!=3) {
            if(t->selector>=14)for(unsigned j=0;j<2;j++) {
                uint32_t child=read32(t->unit+0x150+4*j);
                if(child)putf(child+0x1b0,t->scale);
            }
            float pos[3];uint32_t r=0;
            if(water_hm_fx_position(a,t->joint,t->selector<2?180:0,pos)) {
                if(t->selector==4) {
                    pos[1]-=3;
                    if(pos[1]>=0){uint32_t unit=t->unit;*t=(WaterHmTrail){0};invoke(0x32a400,unit,1,0,0,&r);continue;}
                }
                memcpy((void*)(GB+scratch+944),pos,12);
                /* Queued anchor plus both native draw children. */
                memcpy((void*)(GB+t->unit+144),pos,12);
                invoke(0x32a45c,t->unit,scratch+944,0,0,&r);
            }
        }
    }
    unsigned generation=s.actor==a?s.plays:water_hm_peer(a,false)->generation;
    unsigned slot=4;
    for(unsigned i=0;i<4;i++)if(hm_fx_clocks[i].actor==a){slot=i;break;}
    if(slot==4)for(unsigned i=0;i<4;i++)if(!hm_fx_clocks[i].actor){slot=i;break;}
    if(slot==4)return;
    float current=f32(a+0x500),previous=hm_fx_clocks[slot].previous;
    if(hm_fx_clocks[slot].motion!=motion || hm_fx_clocks[slot].generation!=generation || current<previous)previous=-1;
    for(unsigned i=0;i<sizeof water_hm_trail_events/sizeof water_hm_trail_events[0];i++) {
        const WaterHmTrailEvent *e=&water_hm_trail_events[i];
        float duration=e->selector==0?20.f:e->selector==1?40.f:-1.f;
        if(e->motion==motion && previous<e->frame && current>=e->frame && (duration<0 || current-e->frame<=duration)) {
            float surface;
            if(e->below_surface>0 && (!water_ls_surface(a,&surface) || f32(a+0x44)>=surface-e->below_surface))continue;
            water_hm_fx_spawn(a,e->selector,current-e->frame);
        }
    }
    for(unsigned i=0;i<sizeof water_hm_model_events/sizeof water_hm_model_events[0];i++) {
        const WaterHmModelEvent *e=&water_hm_model_events[i];
        if(e->motion==motion && previous<e->frame && current>=e->frame &&
           current-e->frame<=(e->selector==10?6:e->selector==11?21:23))water_hm_model_spawn(a,e);
    }
    hm_fx_clocks[slot].actor=a;hm_fx_clocks[slot].motion=motion;
    hm_fx_clocks[slot].generation=generation;hm_fx_clocks[slot].previous=current;
}
