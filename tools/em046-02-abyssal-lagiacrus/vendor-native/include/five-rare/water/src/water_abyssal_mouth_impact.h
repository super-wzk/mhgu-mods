/* JP v96 27CA724 /27C34E8 /27C3594. Only native class230 private
 * mouth variants. GU owns the world query, hit history and retirement. */
static unsigned mouth_impacts,mouth_expiries,mouth_blasts;
#include "water_spit_cost.h"
static WaterCost mouth_cost[6]; /* total, owner, model/effects, collision, motion/snapshot, expiry */
static unsigned mouth_cost_reports;
static struct {uint32_t object;float position[3];unsigned kind;bool has_position;} mouth_contact;
static bool source_blast_owned(uint32_t object) {
    uint32_t ref=read32(object+4972);
    return read32(object)==MAIN+0x17cb9f0 && ref &&
        read32(ref+12)==ab.actor && private_actor(ab.actor) &&
        (read32(ref+8)&255u)==AB_SHELL005_53;
}
static bool source_mouth_owned(uint32_t object) {
    uint32_t ref=read32(object+4972),variant=ref?(read32(ref+8)&255u):UINT32_MAX;
    return read32(object)==MAIN+0x17cb9f0 && ref &&
        read32(ref+12)==ab.actor && private_actor(ab.actor) &&
        (variant==AB_SHELL005_47 || variant==AB_SHELL005_48);
}
static bool source_mouth_blast(uint32_t parent,const float position[3]) {
    uint32_t manager=read32(MAIN+0x1892550),request=0,object=0,r=0;
    if(!manager || !invoke(0x3f94a8,48,16,0,0,&request) || !span(request,48))return false;
    memset((void*)(GB+request),0,48);
    put32(request,MAIN+0x17554e8);put32(request+4,230);
    put32(request+8,AB_SHELL005_53);put32(request+12,ab.actor);
    memcpy((void*)(GB+request+16),position,12);
    *(uint8_t*)(GB+request+44)=255;
    uint16_t serial=u16(parent+5512);memcpy((void*)(GB+request+46),&serial,2);
    if(!invoke(0x48c4f0,manager,request,0,0,&object) || !span(object,5744))return false;
    /* Source001/53 row starts8, lasts80; its controller27B2680 advances
     * the source clock directly. Old source005/75 row and8-tick lifetime
     * described another projectile and truncated the explosion. */
    float life=88;memcpy((void*)(GB+object+5628),&life,4);
    memcpy((void*)(GB+object+5676),&life,4);
    memset((void*)(GB+object+4112),0,32);
    uint32_t args[]={object,0,AB_SHELL005_53_ROW,UINT32_MAX,0x1f,2,serial};
    if(!call(0x4a2790,args,7,NULL,0,&r))return false;
    /* Source005 contact/expiry creates source001/53 (27C3524/27C35D0).
     * Its initializer dispatch27B1A7C[53] ->27B22E0 posts104/105/106,
     * scale0.75 at the explosion position. GU230 is only our host class;
     * all three finite children retain their own EFL lifetime. */
    for(unsigned id=1390;id<=1392;id++)source_post_fx_pose(id,position,NULL,.75f);
    mouth_blasts++;return true;
}
static void source_mouth_end(uint32_t object,const float *contact,unsigned kind,bool expired) {
    /* +4 is the shell's native phase, not the uModel lifecycle. Retiring
     * through virtual328 makes repeated contact/expiry calls no-ops. */
    if(u8(object+4)!=1)return;
    float position[3];memcpy(position,(void*)(GB+object+64),12);
    unsigned variant=read32(read32(object+4972)+8)&255u;
    bool underwater=f32(object+4100)<0; /* m07 source world water plane +134 =0. */
    source_audio_world(position[1]<0?240:40,position);
    if(expired)source_audio_world(235,position); /*27C3540/27C35EC. */
    if(expired || underwater) {
        if(!expired || variant==AB_SHELL005_47) {
            uint32_t fx=source_post_fx_pose(1313,position,NULL,1.5f);
            source_fx_transform(fx,position,NULL,1.5f);
        }
        if(!expired || variant==AB_SHELL005_48)source_post_fx(1306,position);
    } else {
        if(contact)memcpy(position,contact,12);
        /* The common surface contacts are GU's existing surface effects.
         * Private effect selector1321+kind retains the 3U8C/8A/8B data. */
        if(kind<3) {
            uint32_t fx=source_post_fx_pose(1321+kind,position,NULL,.8f);
            source_fx_transform(fx,position,NULL,.8f);
        }
    }
    bool spawned=source_mouth_blast(object,position);
    if(!expired && !underwater) {
        uint32_t angles[3]={u32(object+4072),u32(object+4076),u32(object+4080)};
        source_model201_begin(0,2,position,angles);
    }
    /* Native3FBED0 will otherwise post field1397 as a second impact. */
    put32(object+5588,0);
    source_model200_end(object,variant==AB_SHELL005_47);
    uint32_t r=0;native_virtual(object,328,0,0,0,&r);
    if(expired)mouth_expiries++;else mouth_impacts++;
    if(log_line && mouth_impacts+mouth_expiries<=24)log_line(
        "[WaterShell] mouth end=%s variant=%u kind=%u underwater=%u blast53=%u serial=%u xyz=(%.1f,%.1f,%.1f)\n",
        expired?"expiry":"contact",variant,kind,underwater,spawned,u16(object+5512),position[0],position[1],position[2]);
}
static void shell_mouth_contact_hook(Cpu *c) {
    for(unsigned i=0;i<32;i++) {
        SpecialObject *s=&special_objects[i];
        if(s->object!=c->r[0] || s->stationary || !private_actor(s->owner) || !special_object_owned(s))continue;
        /* 27C428C/280595C query the scene, not the native230's combined
         * player+scene contact. GU43B8F8 reports a hunter hit as kind2;
         * EAD998 then destroys this moving attack. Source keeps it alive.
         * Source005/4F also skips the phase2 write on scene contact at
         * 27C4338;49/4E and050/1 still retire on walls. */
        bool keep=c->r[3]==2 || s->motion.kind==0x4f;
        static unsigned contacts;
        if(log_line && contacts++<24)log_line(
            "[WaterShell] vortex contact object=%08x source_kind=%02x contact=%u keep=%u active=%u remaining=%.2f\n",
            c->r[0],s->motion.kind,c->r[3],keep,u8(c->r[0]+5037),f32(c->r[0]+5676));
        if(keep){c->r[0]=0;return;}
        break;
    }
    if(!source_mouth_owned(c->r[0])){original(c,MAIN+0xead998);return;}
    Cpu *old=active_cpu;active_cpu=c;
    float contact[3];const float *p=NULL;
    if(span(c->r[1],12)){memcpy(contact,(void*)(GB+c->r[1]),12);p=contact;}
    if(in_call) {
        /* virtual360 can synchronously call virtual336 inside the current
         * bridge. Wait only until that query returns, not another frame. */
        mouth_contact.object=c->r[0];mouth_contact.kind=c->r[3];
        mouth_contact.has_position=p!=NULL;
        if(p)memcpy(mouth_contact.position,p,12);
    } else source_mouth_end(c->r[0],p,c->r[3],false);
    active_cpu=old;c->r[0]=0;
}
static void shell_mouth_update_hook(Cpu *c) {
    uint32_t object=c->r[0];
    bool blast=source_blast_owned(object);
    if(!blast && !source_mouth_owned(object)){
        SpecialObject *special=NULL;
        for(unsigned i=0;i<32;i++)if(special_objects[i].object==object &&
            !special_objects[i].stationary && special_object_owned(&special_objects[i])) {
            special=&special_objects[i];break;
        }
        float remaining=special?f32(object+5676):0;
        unsigned phase=special?u8(object+4):0;
        original(c,MAIN+0x3fa3a4);
        static unsigned endings;
        if(special && phase!=0xfe && u8(object+4)==0xfe && log_line && endings++<24)
            log_line("[WaterShell] vortex retire object=%08x source_kind=%02x remaining_before=%.2f dt=%.3f active=%u\n",
                object,special->motion.kind,remaining,f32(object+28),u8(object+5037));
        return;
    }
    uint64_t cost_begin=water_cost_now(),segment=cost_begin;
    uint64_t step_cost[6]={0};
    float input_dt=f32(object+28),input_remaining=f32(object+5676);
    unsigned input_phase=u8(object+4);
    Cpu *old=active_cpu;active_cpu=c;uint32_t r=0;
    /* Source27C30B8 rejects expired owners before its timer or movement.
     * GU4A1BA4 performs the native reference/lifecycle/virtual136 check.
     * An invalid owner retires quietly; it must not produce an impact. */
    if(u8(object+4)!=1)goto finished;
    if(!invoke(0x4a1ba4,object,0,0,0,&r) || !r) {
        put32(object+5588,0);
        source_model200_end(object,false);
        native_virtual(object,328,0,0,0,&r);
        goto finished;
    }
    step_cost[1]=water_cost_now()-segment;water_cost_add(&mouth_cost[1],step_cost[1]);
    /* Source lifetime is checked before movement and expires strictly<0,
     * unlike GU3FA3A4's <=0. Keep native movement and world collision calls. */
    float remaining=f32(object+5676)-f32(object+28)*(blast?1.f:.5f);
    if(remaining<0) {
        segment=water_cost_now();
        if(blast)native_virtual(object,328,0,0,0,&r);
        else source_mouth_end(object,NULL,3,true);
        step_cost[5]=water_cost_now()-segment;water_cost_add(&mouth_cost[5],step_cost[5]);
    }
    else {
        memcpy((void*)(GB+object+5676),&remaining,4);
        /* This updater owns the original motion step. Call the same source
         * leaf directly, without another hooked guest round trip. Blast53
         * remains native/stationary. Never call both motion paths. */
        segment=water_cost_now();
        if(blast)native_virtual(object,352,0,0,0,&r);
        else {
            float before[3];memcpy(before,(void*)(GB+object+64),12);
            /* JP96 27C3EC8 ->27AE840 refreshes the collision duration on
             * every flight update. This path calls motion directly and does
             * not pass through the shared 3FA560 duration adapter. Leave the
             * native active flag and hit serial untouched. */
            put32(object+5128,0x42c80000u);
            source_mouth_motion(object);
#ifndef MHGU_GUEST_NRO
            if(log_line && mouth_flight_published<12) {
                float delta[3];for(unsigned i=0;i<3;i++)delta[i]=f32(object+64+4*i)-before[i];
                queue_mouth_flight(object,f32(object+28),(const float*)(GB+object+4112),delta,remaining);
            }
#endif
        }
        step_cost[4]=water_cost_now()-segment;water_cost_add(&mouth_cost[4],step_cost[4]);
        if(u8(object+4)==1) {
            segment=water_cost_now();
            if(!blast)source_model200_step(object);
            step_cost[2]=water_cost_now()-segment;water_cost_add(&mouth_cost[2],step_cost[2]);
            segment=water_cost_now();
            mouth_contact.object=0;
            native_virtual(object,360,0,0,0,&r);
            if(mouth_contact.object==object) {
                source_mouth_end(object,mouth_contact.has_position?mouth_contact.position:NULL,
                    mouth_contact.kind,false);
                mouth_contact.object=0;
            }
            step_cost[3]=water_cost_now()-segment;water_cost_add(&mouth_cost[3],step_cost[3]);
        }
    }
finished:
    step_cost[0]=water_cost_now()-cost_begin;water_cost_add(&mouth_cost[0],step_cost[0]);
    static unsigned slow_reports;
    if(log_line && water_cost_ms(step_cost[0])>4 && slow_reports++<12)
        log_line("[WaterSpitCost] slow_shell object=%08x blast=%u phase=%u->%u dt=%.3f remaining=%.2f total_ms=%.4f owner_ms=%.4f motion_snapshot_ms=%.4f model_fx_ms=%.4f collision_end_ms=%.4f expiry_ms=%.4f timing=wall\n",
            object,blast,input_phase,u8(object+4),input_dt,input_remaining,
            water_cost_ms(step_cost[0]),water_cost_ms(step_cost[1]),water_cost_ms(step_cost[4]),
            water_cost_ms(step_cost[2]),water_cost_ms(step_cost[3]),water_cost_ms(step_cost[5]));
    if(log_line && mouth_cost_reports<24 &&
       (mouth_cost[0].count%30==0 || u8(object+4)!=1)) {
        ++mouth_cost_reports;
        log_line("[WaterSpitCost] shell object=%08x blast=%u updates=%u source_dt=%.3f total_mean_ms=%.4f total_max_ms=%.4f owner_max_ms=%.4f model_fx_max_ms=%.4f collision_max_ms=%.4f motion_snapshot_max_ms=%.4f expiry_max_ms=%.4f timing=wall\n",
            object,blast,mouth_cost[0].count,f32(object+28),
            water_cost_ms(mouth_cost[0].total)/mouth_cost[0].count,water_cost_ms(mouth_cost[0].maximum),
            water_cost_ms(mouth_cost[1].maximum),water_cost_ms(mouth_cost[2].maximum),water_cost_ms(mouth_cost[3].maximum),
            water_cost_ms(mouth_cost[4].maximum),water_cost_ms(mouth_cost[5].maximum));
        memset(mouth_cost,0,sizeof mouth_cost);
    }
    active_cpu=old;c->r[0]=0;
}
