/* JP2333E54 trail controllers, carried by private PEL units. Joint positions
 * use GU's completed world-matrix copier, also used by the existing effects. */
#include "../build/weapon-longsword/effects/water_ls_effect_data.h"
static uint32_t ls_fx_bank;
typedef struct {uint32_t actor,unit;unsigned selector;float remaining;} WaterLsTrail;
static WaterLsTrail ls_trails[64];
static struct {uint32_t actor;unsigned generation,motion;float previous;} ls_fx_clocks[4];
/* GU virtual130 returns embedded Ref. PEL stores that handle and resolves
 * virtual4 to the actor; it is not the actor/joint matrix interface. */
static uint32_t water_ls_fx_parent(uint32_t a) {
    uint32_t fn=read32(read32(a)+0x130),r=0;
    if(fn)call(fn,&a,1,NULL,0,&r);
    return r;
}
static bool water_ls_fx_position(uint32_t a,unsigned joint,float length,float pos[3]) {
    uint32_t matrix=scratch+1008,r=0;
    if(!invoke(0xc1660,a,joint,matrix,0,&r))return false;
    for(unsigned i=0;i<3;i++)pos[i]=f32(matrix+48+4*i)+length*f32(matrix+32+4*i);
    return true;
}
static void water_ls_fx_wake_child(uint32_t a);
#include "water_ls_models.h"
static void water_ls_fx_stop(uint32_t a) {
    water_ls_models_stop(a);
    for(unsigned i=0;i<64;i++)if(ls_trails[i].unit && (!a || ls_trails[i].actor==a)) {
        uint32_t unit=ls_trails[i].unit,r=0;ls_trails[i]=(WaterLsTrail){0};
        invoke(0x32a400,unit,1,0,0,&r);
    }
    for(unsigned i=0;i<4;i++)if(!a || ls_fx_clocks[i].actor==a)
        memset(&ls_fx_clocks[i],0,sizeof ls_fx_clocks[i]);
}
static void water_ls_fx_cleanup_hook(Cpu *c) {
    for(unsigned i=0;i<64;i++)if(ls_trails[i].unit==c->r[0])ls_trails[i]=(WaterLsTrail){0};
}
/* GU327BAC consumes colour from its own embedded31D descriptor. Source
 * child+210 is NOT the same field: in GU that is the parent unit pointer. */
static void water_ls_fx_colour_hook(Cpu *c) {
    uint32_t child=c->r[0],parent=read32(child+528);
    for(unsigned i=0;i<64;i++)if(ls_trails[i].unit==parent && ls_trails[i].selector==7) {
        const WaterLsTrail *t=&ls_trails[i];
        unsigned age=(unsigned)(12-t->remaining),start=u32(t->actor+0x3330)==3?255:127;
        unsigned alpha=age>=12?0:start*(12-age)/12;
        put32(child+724,(alpha<<24)|0xffffff);
        *(uint8_t*)(GB+child+695)=0; /* literal colour, no palette lookup */
        *(uint8_t*)(GB+child+738)=1;*(uint8_t*)(GB+child+739)=0;
        break;
    }
    water_hh_fx_colour(child,parent);
    original(c,MAIN+0x327bac);
}
static void water_ls_fx_prewarm(void) {
    if(!ls_fx_bank)ls_fx_bank=water_ls_audio_load(MAIN+0x1889fdc,"water\\lsfx\\bank");
    water_ls_models_prewarm();
}
/* JP actor virtual124 reads REC128, written by2135B28's scene floor query.
 * GU2E846C uses18192C for that query. Call only the query, with a private
 * collision result, so its land-mode/position writer never runs underwater. */
static bool water_ls_fx_floor(uint32_t a,float pos[3]) {
    uint32_t manager=read32(MAIN+0x1839320),r=0;
    if(!manager)return false;
    memcpy((void*)(GB+scratch+704),(const void*)(GB+a+0x1060),48);
    uint32_t args[]={manager,a,a+0x40,a+0x1000,u8(a+0x1054),scratch+944,scratch+704,0,0,0};
    if(!call(MAIN+0x18192c,args,10,NULL,0,&r) || r!=1)return false;
    pos[0]=f32(a+0x40);pos[1]=f32(scratch+944);pos[2]=f32(a+0x48);
    return true;
}
static void water_ls_fx_spawn_one(uint32_t a,unsigned selector,unsigned index,float age) {
    unsigned slot=64;
    for(unsigned i=0;i<64;i++)if(!ls_trails[i].unit){slot=i;break;}
    uint32_t manager=read32(MAIN+0x188a0d4),handle=0,unit=0,r=0;
    if(slot==64 || !manager || !ls_fx_bank || !read32(MAIN+0x2126f48))return;
    float pos[3];
    if(selector==5){if(!water_ls_fx_floor(a,pos))return;}
    else if(!water_ls_fx_position(a,selector==4?4:selector==3?2:selector<3 || selector==7?8:1,selector<3?280:selector==7?300:0,pos))return;
    if(selector==4)pos[1]-=3; /* JP22FAC... table4: world offset(0,-3,0). */
    if(selector==3){float surface;if(!water_ls_surface(a,&surface))return;pos[1]=surface+5;}
    uint32_t proof=scratch+704;
    if(!invoke(0x40b10,proof,0,0,0,&r))return;
    if(selector==2) {
        uint32_t parent=water_ls_fx_parent(a);if(!parent)return;
        put32(proof+0x14,5);put32(proof+0x1c,2);put32(proof+0xd0,parent);
        putf(proof+0x28,280);*(uint16_t*)(GB+proof+0x50)=8;
    } else {
        put32(proof+0x14,1);memcpy((void*)(GB+proof+0x20),pos,12);
    }
    if(selector==7) {
        put32(proof+0x14,3);
        for(unsigned i=0;i<3;i++)putf(proof+0x30+4*i,(int16_t)u16(a+0xfe8+4*i)*(360.f/65536));
    }
    if(selector>=7 || selector==5) {
        unsigned level=u32(a+0x3330);
        float scale=selector==5?1.5f:selector==7?(level<2?.3f:level==2?.8f:1.3f):selector==8?1.3f*(level<2?.7f:level==2?1.f:1.3f):selector==9?1.8f:1.f;
        put32(proof+0x14,u32(proof+0x14)|0x40000000);
        putf(proof+0x40,scale);putf(proof+0x44,scale);putf(proof+0x48,selector==7 || selector==5?scale:1);
    }
    if(!invoke(0x3268d8,manager,ls_fx_bank,0,0,&handle) || !handle)return;
    uint32_t id=read32(handle+4);
    if(id!=UINT32_MAX && invoke(0x3288c4,416,16,0,0,&unit) && unit) {
        invoke(0x328900,unit,0,0,0,&r);
        uint32_t args[]={manager,unit,id,2,index,proof+16};
        if(call(MAIN+0x3267d0,args,6,NULL,0,&r) && r)
            ls_trails[slot]=(WaterLsTrail){a,unit,selector,(selector==1?40.f:selector==2?20.f:selector==7?12.f:-1.f)-age};
        else {
            uint32_t destroy=read32(read32(unit)+4);
            if(destroy)call(destroy,&unit,1,NULL,0,&r);
        }
    }
    invoke(0x326c78,manager,handle,0,0,&r);
}
static void water_ls_fx_spawn(uint32_t a,unsigned selector,float age) {
    unsigned index=selector==1?0:selector==2?1:selector==8?2:selector==9?4:selector==7?6:selector==5?7:selector==4?8:selector==3?9:5;
    water_ls_fx_spawn_one(a,selector,index,age);
    if(selector==8)water_ls_fx_spawn_one(a,selector,3,age);
}
static void water_ls_fx_wake_child(uint32_t a) {
    float surface;
    /* Original20D247C only constructs for the local actor. */
    if(a==s.actor && water_ls_surface(a,&surface) && f32(a+0x44)<surface-15)
        water_ls_fx_spawn(a,4,0);
}
static bool water_ls_fx_scene_period(uint32_t a) {
    /* Same paused quest-clock adapter as water_abyssal_natural_fx.h:
     * GU6BCB54 ->3F83A8; JP2118B88 ->205F214 period15. */
    uint32_t game=read32(MAIN+0x188ca48),core=read32(MAIN+0x2126764);
    if(!game || !core || !(f32(a+0x1c)>0))return false;
    float now=((float)u32(game+52)*60+f32(game+56))*.5f;
    float before=now-f32(core+104)*.5f;
    return before>=0 && (uint32_t)(now/15)!=(uint32_t)(before/15);
}
static void water_ls_fx_tick(uint32_t a) {
    unsigned motion=water_ls_audio_motion(a);
    if(!motion){water_ls_fx_stop(a);return;}
    float dt=f32(a+0x1c)*.5f;if(!(dt>0))return;
    water_ls_fx_prewarm();
    if(motion==1050 || motion==1051 || motion==1052 || motion==1057) {
        float surface;
        if(water_ls_surface(a,&surface) && f32(a+0x44)+50>=surface && water_ls_fx_scene_period(a))
            water_ls_fx_spawn(a,3,0);
    }
    water_ls_models_tick(a,dt);
    for(unsigned i=0;i<64;i++) {
        WaterLsTrail *t=&ls_trails[i];if(!t->unit || t->actor!=a)continue;
        if(t->selector<3 || t->selector==7)t->remaining-=dt;
        if((t->selector<3 || t->selector==7) && t->remaining<0) {
            uint32_t unit=t->unit,r=0;*t=(WaterLsTrail){0};invoke(0x32a400,unit,1,0,0,&r);
        } else if(t->selector!=2 && t->selector!=3 && t->selector!=5) {
            float pos[3];uint32_t r=0;
            if(water_ls_fx_position(a,t->selector==4?4:t->selector==3?2:t->selector<3 || t->selector==7?8:1,t->selector<3?280:t->selector==7?300:0,pos)) {
                if(t->selector==4) {
                    pos[1]-=3;
                    if(pos[1]>=0){uint32_t unit=t->unit;*t=(WaterLsTrail){0};invoke(0x32a400,unit,1,0,0,&r);continue;}
                }
                memcpy((void*)(GB+scratch+944),pos,12);
                /* Queued anchor plus both native draw children. */
                memcpy((void*)(GB+t->unit+144),pos,12);
                invoke(0x32a45c,t->unit,scratch+944,0,0,&r);
            }
            if(t->selector==7) {
                for(unsigned j=0;j<3;j++)putf(scratch+944+4*j,(int16_t)u16(a+0xfe8+4*j)*(360.f/65536));
                memcpy((void*)(GB+t->unit+160),(const void*)(GB+scratch+944),12);
                invoke(0x32a4c4,t->unit,scratch+944,0,0,&r);
            }
        }
    }
    unsigned generation=s.actor==a?s.plays:water_ls_peer(a,false)->generation;
    unsigned slot=4;
    for(unsigned i=0;i<4;i++)if(ls_fx_clocks[i].actor==a){slot=i;break;}
    if(slot==4)for(unsigned i=0;i<4;i++)if(!ls_fx_clocks[i].actor){slot=i;break;}
    if(slot==4)return;
    float current=f32(a+0x500),previous=ls_fx_clocks[slot].previous;
    if(ls_fx_clocks[slot].motion!=motion || ls_fx_clocks[slot].generation!=generation || current<previous)previous=-1;
    for(unsigned i=0;i<sizeof water_ls_trail_events/sizeof water_ls_trail_events[0];i++) {
        const WaterLsTrailEvent *e=&water_ls_trail_events[i];
        float duration=e->selector==1?40.f:e->selector==2?20.f:e->selector==7?12.f:-1.f;
        if(e->motion==motion && previous<e->frame && current>=e->frame && (duration<0 || current-e->frame<=duration)) {
            float surface;
            if(e->below_surface>0 && (!water_ls_surface(a,&surface) || f32(a+0x44)>=surface-e->below_surface))continue;
            water_ls_fx_spawn(a,e->selector,current-e->frame);
        }
    }
    for(unsigned i=0;i<sizeof water_ls_model_events/sizeof water_ls_model_events[0];i++) {
        const WaterLsModelEvent *e=&water_ls_model_events[i];
        if(e->motion==motion && previous<e->frame && current>=e->frame &&
           current-e->frame<=(e->selector==10?6:e->selector==11?21:23))water_ls_model_spawn(a,e);
    }
    ls_fx_clocks[slot].actor=a;ls_fx_clocks[slot].motion=motion;
    ls_fx_clocks[slot].generation=generation;ls_fx_clocks[slot].previous=current;
}
