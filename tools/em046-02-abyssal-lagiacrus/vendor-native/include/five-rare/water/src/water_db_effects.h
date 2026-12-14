/* Private JP96 selectors on the existing GU PEL/uModel consumers. */
#include "../build/weapon-dualblades/effects/water_db_effect_data.h"
static uint32_t db_fx_bank,db_wake_resource;
static struct {uint32_t actor,unit;unsigned selector,joint;} db_fx_units[32];
static struct {uint32_t actor;unsigned motion,generation,modes;float previous;} db_fx_clocks[4];
static struct {uint32_t actor,model;WaterLsModelRule rule;} db_wakes[32];
static void water_db_presentation_hook(Cpu *c) {
    if(water_db_scope(c->r[0]) || water_db_net_remote(c->r[0])){c->r[0]=0;return;}
    original(c,MAIN+0x11c12ec);
}
static void water_db_fx_cleanup_hook(Cpu *c) {
    for(unsigned i=0;i<32;i++)if(db_fx_units[i].unit==c->r[0])memset(&db_fx_units[i],0,sizeof db_fx_units[i]);
}
static void water_db_fx_stop(uint32_t a) {
    for(unsigned i=0;i<32;i++) {
        if(db_fx_units[i].unit && (!a || db_fx_units[i].actor==a)) {
            uint32_t unit=db_fx_units[i].unit,r=0;memset(&db_fx_units[i],0,sizeof db_fx_units[i]);
            invoke(0x32a400,unit,1,0,0,&r);
        }
        if(db_wakes[i].model && (!a || db_wakes[i].actor==a)) {
            if(water_ls_model_live(db_wakes[i].model))water_ls_model_virtual(db_wakes[i].model,64,0,0,0);
            memset(&db_wakes[i],0,sizeof db_wakes[i]);
        }
    }
    for(unsigned i=0;i<4;i++)if(!a || db_fx_clocks[i].actor==a)memset(&db_fx_clocks[i],0,sizeof db_fx_clocks[i]);
}
static uint32_t water_db_fx_spawn_vectors(uint32_t a,unsigned selector,unsigned joint,const float pos[3],const float rot[3],const float scale[3]) {
    unsigned slot=0;while(slot<32 && db_fx_units[slot].unit)slot++;if(slot==32 || !db_fx_bank)return 0;
    uint32_t parent=selector==12?1:water_ls_fx_parent(a),manager=read32(MAIN+0x188a0d4),handle=0,unit=0,r=0,proof=scratch+704;
    if(!parent || !manager || !read32(MAIN+0x2126f48) || !invoke(0x40b10,proof,0,0,0,&r))return 0;
    put32(proof+0x14,joint==255?1:5);if(selector!=12){put32(proof+0x1c,2);put32(proof+0xd0,parent);}
    *(uint16_t*)(GB+proof+0x50)=(uint16_t)joint;
    memcpy((void*)(GB+proof+0x20),pos,12);
    if(rot){put32(proof+0x14,u32(proof+0x14)|2);memcpy((void*)(GB+proof+0x30),rot,12);}
    if(scale){put32(proof+0x14,u32(proof+0x14)|0x40000000);memcpy((void*)(GB+proof+0x40),scale,12);}
    if(!invoke(0x3268d8,manager,db_fx_bank,0,0,&handle) || !handle)return 0;
    uint32_t id=read32(handle+4);
    if(id!=UINT32_MAX && invoke(0x3288c4,416,16,0,0,&unit) && unit) {
        invoke(0x328900,unit,0,0,0,&r);uint32_t args[]={manager,unit,id,2,selector,proof+16};
        if(call(MAIN+0x3267d0,args,6,NULL,0,&r) && r)db_fx_units[slot]=(typeof(db_fx_units[slot])){a,unit,selector,joint};
        else {uint32_t fn=read32(read32(unit)+4);if(fn)call(fn,&unit,1,NULL,0,&r);unit=0;}
    }
    invoke(0x326c78,manager,handle,0,0,&r);return unit;
}
static uint32_t water_db_fx_spawn(uint32_t a,unsigned selector,unsigned joint,const float pos[3]) {
    return water_db_fx_spawn_vectors(a,selector,joint,pos,NULL,NULL);
}
static void water_db_blades_spawn(uint32_t a) {
    uint32_t equipment=read32(a+0x23a0),res=equipment?read32(equipment+0xf0):0;
    if(!res || !span(res+8,64))return;
    const char *path=(const char*)(GB+res+8),*name=path;
    for(unsigned k=0;k<64 && path[k];k++)if(path[k]=='\\' || path[k]=='/')name=path+k+1;
    unsigned variant=32;
    for(unsigned i=0;i<sizeof water_db_fx_models/sizeof water_db_fx_models[0];i++)
        if(!strncmp(name,water_db_fx_models[i].name,32)){variant=water_db_fx_models[i].variant;break;}
    if(variant>=32)return;
    for(unsigned blade=0;blade<2;blade++) {
        unsigned joint=blade?12:8;bool present=false;
        for(unsigned i=0;i<32;i++)if(db_fx_units[i].actor==a && db_fx_units[i].joint==joint)present=true;
        if(!present) {
            const typeof(water_db_blade_fx[0][0]) *v=&water_db_blade_fx[variant][blade];
            water_db_fx_spawn_vectors(a,v->selector,joint,v->position,v->rotation,v->scale);
        }
    }
}
static void water_db_wake_spawn(uint32_t a,unsigned pitch,unsigned spin) {
    unsigned i=0;while(i<32 && db_wakes[i].model)i++;if(i==32 || !db_wake_resource)return;
    /* Reuse the proven native constructor with a synchronous resource borrow. */
    uint32_t saved=ls_model_resources[0];ls_model_resources[0]=db_wake_resource;
    uint32_t model=water_ls_model_create(a,0);ls_model_resources[0]=saved;if(!model)return;
    uint32_t random=0;invoke(0x496f0,0,0,0,0,&random);
    db_wakes[i].actor=a;db_wakes[i].model=model;
    water_ls_model_rule_begin(&db_wakes[i].rule,0,random,u16(a+0xfe8)+pitch,u16(a+0xfec),spin);
}
static void water_db_fx_tick(uint32_t a) {
    unsigned motion=water_db_audio_motion(a);
    if(!motion){water_db_fx_stop(a);return;}
    float dt=f32(a+0x1c)*.5f;if(!(dt>0))return;
    if(!db_fx_bank)db_fx_bank=water_db_audio_load(MAIN+0x1889fdc,"water\\dbfx\\bank");
    if(!db_wake_resource)db_wake_resource=water_db_audio_load(MAIN+0x21251c8,"water\\dbfx\\wake");
    unsigned slot=4;
    for(unsigned i=0;i<4;i++)if(db_fx_clocks[i].actor==a){slot=i;break;}
    if(slot==4)for(unsigned i=0;i<4;i++)if(!db_fx_clocks[i].actor){slot=i;break;}
    if(slot==4)return;
    unsigned generation=a==s.actor?s.plays:water_db_peer(a,false)->generation,modes=water_db_modes(a);
    float frame=f32(a+0x500),previous=db_fx_clocks[slot].previous;
    if(db_fx_clocks[slot].motion!=motion || db_fx_clocks[slot].generation!=generation || frame<previous)previous=-1;
    /* JP28E8D1C underwater body aura. Persistent until mode cleanup. */
    bool aura=false;
    for(unsigned i=0;i<32;i++)if(db_fx_units[i].actor==a && db_fx_units[i].selector==10) {
        aura=true;
        if(!(modes&1)) {uint32_t unit=db_fx_units[i].unit,r=0;memset(&db_fx_units[i],0,sizeof db_fx_units[i]);invoke(0x32a400,unit,1,0,0,&r);}
    }
    if(!(modes&1))for(unsigned i=0;i<32;i++)if(db_fx_units[i].actor==a && (db_fx_units[i].joint==8 || db_fx_units[i].joint==12)) {
        uint32_t unit=db_fx_units[i].unit,r=0;memset(&db_fx_units[i],0,sizeof db_fx_units[i]);invoke(0x32a400,unit,1,0,0,&r);
    }
    if(modes&1) {
        if(!aura){float pos[]={0,40,0};water_db_fx_spawn(a,10,255,pos);}
        water_db_blades_spawn(a);
    }
    unsigned arch_selector=a==local_actor?3:4,arch_joint=a==local_actor?2:1;
    if((modes&2) && !(modes&1)) {
        bool present=false;for(unsigned i=0;i<32;i++)if(db_fx_units[i].actor==a && db_fx_units[i].selector==arch_selector)present=true;
        if(!present){float pos[]={0,0,0};water_db_fx_spawn(a,arch_selector,arch_joint,pos);}
    } else for(unsigned i=0;i<32;i++)if(db_fx_units[i].actor==a && (db_fx_units[i].selector==3 || db_fx_units[i].selector==4)) {
        uint32_t unit=db_fx_units[i].unit,r=0;memset(&db_fx_units[i],0,sizeof db_fx_units[i]);invoke(0x32a400,unit,1,0,0,&r);
    }
    if(!(modes&1) && motion==1071 && previous<0) {
        float pos[]={0,0,0};water_db_fx_spawn(a,2,1,pos);
    }
    for(unsigned i=0;i<sizeof water_db_wake_events/sizeof water_db_wake_events[0];i++) {
        const typeof(water_db_wake_events[0]) *e=&water_db_wake_events[i];
        if(e->motion==motion && previous<e->frame && frame>=e->frame)water_db_wake_spawn(a,e->pitch,e->spin);
    }
    for(unsigned i=0;i<32;i++)if(db_wakes[i].model && db_wakes[i].actor==a) {
        if(!water_ls_model_live(db_wakes[i].model) || !water_ls_model_rule_step(&db_wakes[i].rule,dt)) {
            if(water_ls_model_live(db_wakes[i].model))water_ls_model_virtual(db_wakes[i].model,64,0,0,0);
            memset(&db_wakes[i],0,sizeof db_wakes[i]);continue;
        }
        if(db_wakes[i].rule.scale_phase==1 && db_wakes[i].rule.timer==10 && a==local_actor) {
            float surface,pos[3];
            if(water_ls_surface(a,&surface) && f32(a+0x44)<surface-15 && water_ls_fx_position(a,4,0,pos)) {
                pos[1]-=3;water_db_fx_spawn(a,12,255,pos);
            }
        }
        /* Pose via the identical JP231B38C controller used by LS wakes. */
        typeof(ls_models[0]) saved=ls_models[0];
        ls_models[0].actor=a;ls_models[0].model=db_wakes[i].model;ls_models[0].rule=db_wakes[i].rule;
        water_ls_model_pose(0);ls_models[0]=saved;db_wakes[i].rule.angles[2]+=256;
    }
    db_fx_clocks[slot]=(typeof(db_fx_clocks[slot])){a,motion,generation,modes,frame};
}
