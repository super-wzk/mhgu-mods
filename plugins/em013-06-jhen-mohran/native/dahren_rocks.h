/* MH4U 82D1D8 / 83161C (uShell012) and 835CF8 / C73808 (uShell020).
 * State belongs to the single live sandship actor. No foreign work offsets. */
#pragma once
extern void dh_rock_preload(void);
extern void dh_siege_dust(uint32_t actor,uint32_t early);
extern uint32_t dh_flight_draw_state(void);
extern uint32_t dh_rock_pose(uint32_t key,uint32_t route,const float pos[3],const uint16_t angles[3]);
extern void dh_rock_stop(uint32_t key);
extern void dh_rock_clear(void);
extern uint32_t dh_rock_attack(uint32_t actor,const uint8_t row[56],uint8_t group,uint16_t serial);
extern int dh_rock_contact(uint32_t actor,uint32_t handle);

enum { DH_FREE, DH_PREP, DH_FLY, DH_LAND, DH_RETIRE };
typedef struct {
    uint32_t key,hit;
    uint16_t serial,angle[3];
    uint8_t phase,facility;
    bool pillar,blocked;
    uint8_t jitter;
    int hp;
    float next_jitter;
    uint32_t receiver;
    float pos[3],goal[3],v[3],age,duration;
} DhRock;
static struct {
    DhRock slots[JHEN_SHELL_POOL_MAX];
    DhRock *current;
    uint32_t actor,next;
    uint16_t volley;
    struct {
        uint32_t hit[2],fx[2];
        float left[2],end[3];
        uint16_t launch_yaw;
        uint16_t angle[3];
    } siege;
    struct { uint32_t hit; float left,point[3]; } shock;
    unsigned sample,draw;
    uint8_t marks[3];
} dh_field;

/* Same GU shell lifetime and storage as SDK world/sweep.rs. This is a
 * separate receiving shell: never dereference an MWS1 token or FX unit.
 * 4A1794 constructs GU's embedded receiver, 169B08 selects class 2.
 * 16ABAC calls slot +24 (169AD0) and expands the terminated 44-byte list.
 * 16B15C/16CF28 filter by area, mask and serial and sum signed damage. */
static _Alignas(16) uint8_t dh_targets[JHEN_SHELL_POOL_MAX][0x15d0];
typedef struct {uint16_t tag[8]; float shape[7];} DhHurtRow;
_Static_assert(sizeof(DhHurtRow)==44,"GU hurt shape");
static const DhHurtRow dh_hurt[2][2]={
    {{{255,0,1},{240,0,300,0,0,-300,0}},{{65535},{0}}},
    {{{255,0,1,0,0,0x2000},{200,0,0,0,0,-260,0}},{{65535},{0}}}
};
static void dh_receiver_close(DhRock *r) {
    if (!r->receiver) return;
    uint32_t q=r->receiver;
    write8(q+5,0);
    /* A quest/area release can run after enqueue, before the pass. Keep
     * the embedded node intact until the manager drops the current list. */
    Cpu call={0};
    guest_invoke4(&call,0x43b488,q-5400,0,0,0,NULL);
    r->receiver=0;
}
static void dh_receive(Cpu *cpu,DhRock *r) {
    uint32_t manager=read32(MAIN+0x1857830);
    if (!manager) return;
    uint32_t shell=(uint32_t)dh_targets[r-dh_field.slots],q=shell+5400;
    /* This is an intrusive list. Re-adding an address in the same pass
     * creates a cycle, including on an immediate area re-entry. */
    for (uint32_t x=read32(manager+8228);x;x=read32(x+44)) if (x==q) return;
    if (!r->receiver) {
        memset((void *)shell,0,sizeof dh_targets[0]);
        guest_invoke4(cpu,0x43b3f8,shell,0,0,0,NULL);
        write8(shell+4180,g_jhen.area);
        uint32_t args[]={q,(uint32_t)dh_hurt[0],2,shell,0};
        guest_call(cpu,0x169b08,args,5,NULL,0,NULL);
        r->receiver=q;
    }
    write_bytes(shell+64,r->pos,12);
    for (unsigned i=0;i<3;i++) write32(shell+4072+4*i,r->angle[i]);
    if (r->phase!=DH_PREP) {
        write32(q+60,(uint32_t)dh_hurt[1]);
        write8(q+54,read8(q+54)|1u);
    }
    guest_invoke4(cpu,0x169c24,q,0,0,0,NULL);
}
static bool dh_ship_busy(void) {
    DahrenDeckView v;
    /* 1D2A10/1CF074: the registered 15..28 sequence owns 40h through
     * its automatic return. 19/20 retain source state 8 even at rest. */
    return dh_view(&v) && v.id>=15 && v.id<=28 &&
        (dahren_deck_running(&v,v.id) || (dh_ship.holding && dh_tilt(&v)));
}
/* 4U C741B8 -> 6C6E0C(2) -> 1CF538. A 1D2A10 request already
 * enters state 3/4 on acceptance. Our 19/20 hold is state 8 in 4U
 * even though the GU scheduler has returned to idle. */
static bool dh_clear_landed_pillar(void) {
    DahrenDeckView v;
    if (!dh_view(&v)) return false;
    unsigned state=v.state;
    if (dh_ship.holding && dh_tilt(&v)) state=8;
    else if (state!=3 && state!=4 && !dahren_deck_running(&v,v.id)) return false;
    return dahren_rock_clear_grounded(state);
}
static bool dh_blocked(unsigned area,unsigned id) {
    if (!g_jhen.is_dahren || !dh_owned() || g_jhen.area!=area ||
        g_jhen.phase2_transfer_requested || g_jhen.phase2_loading ||
        read8(jhen_instance+4180)!=area || id<1 || id>6) return false;
    unsigned bits=area==1 && dh_ship_busy()?0x40u:0;
    if (dh_field.actor==jhen_instance) {
        for (unsigned i=0;i<JHEN_SHELL_POOL_MAX;++i) {
            DhRock *r=&dh_field.slots[i];
            if (r->blocked) bits|=dahren_rock_lock(r->facility);
        }
    }
    return !(dahren_rock_project(0,bits,false)&(1u<<id));
}
static void dh_break_pillar(Cpu *cpu,DhRock *r) {
    if (r->receiver) write8(r->receiver+5,0);
    if (r->hit) {jhen_mws_cancel(dh_field.actor,r->hit);r->hit=0;}
    uint16_t rot[3]={0,r->angle[1],0};
    dh_rock_pose(++dh_field.next,5,r->pos,rot); /* EF6E80[10] */
    play_jhen_world_sound(cpu,dh_field.actor,208,r->pos);
    if (!(dh_field.sample&16)) {
        dh_field.sample|=16;
        jhen_status(74,3,r->key,r->phase,r->facility,r->blocked);
    }
    r->phase=DH_RETIRE; /* slot 24 releases occupancy next update */
}
/* GU 43D24C/4444D8: current then previous, not a vertical query
 * from the end of the tick. 1838FC writes four words at the hit point;
 * 1815A4 writes the attribute byte at 5 and normal at 32. */
typedef struct { uint8_t attr[32]; float normal[4]; } DhSurface;
static bool dh_segment(Cpu *cpu,const float end[3],const float prev[3],
                       unsigned mask,float point[4],DhSurface *face) {
    uint32_t manager=read32(MAIN+0x21270e0),kind=0;
    uint32_t args[]={manager,(uint32_t)end,(uint32_t)prev,g_jhen.area,
                     (uint32_t)point,(uint32_t)face,mask,64};
    return manager && guest_call(cpu,0x1838fc,args,8,NULL,0,&kind) && kind;
}
static void dh_rock_burst(DhRock *r,unsigned route,const uint16_t angles[3],unsigned mode) {
    uint32_t unit=dh_rock_pose(++dh_field.next,route,r->pos,angles);
    unsigned bit=32u<<mode;
    if (!(dh_field.sample&bit)) {
        dh_field.sample|=bit;
        jhen_status(75,r->pillar?20:12,r->key,mode,route,unit);
    }
}
static void dh_landing(Cpu *cpu,DhRock *r,const float prev[3]) {
    /* C73FC4 passes +280 as hit output, then reloads it into +100.
     * Preserve the facility identity, but settle on the actual struck face. */
    float probe[3],point[4];
    DhSurface face={0};
    for (unsigned i=0;i<3;i++) probe[i]=r->goal[i]-100.f;
    bool hit=dh_segment(cpu,probe,prev,16,point,&face);
    if (hit) memcpy(r->pos,point,12);
    unsigned route=g_jhen.area==2 && hit && face.attr[5]!=1 ? 6 : 4;
    dh_rock_burst(r,route,r->angle,3);
    if (dh_shake_owner() && dahren_4u_shake_start(&g_jhen.dah.shake,6))
        memcpy(g_jhen.dah.shake_origin,r->pos,12);
    play_jhen_world_sound(cpu,dh_field.actor,207,r->pos);
}
static void dh_drop(DhRock *r) {
    if (r==dh_field.current) dh_field.current=NULL;
    if (r->hit) jhen_mws_cancel(dh_field.actor,r->hit);
    dh_receiver_close(r);
    dh_rock_stop(r->key);
    if (r->pillar) dh_rock_stop(r->key|0x40000000u);
    if (!r->pillar) dh_rock_stop(r->key|0x80000000u);
    *r=(DhRock){0};
}
static void dh_rocks_close(void) {
    if (!dh_field.actor) return;
    for (unsigned i=0;i<JHEN_SHELL_POOL_MAX;++i)
        if (dh_field.slots[i].phase) dh_drop(&dh_field.slots[i]);
    for (unsigned i=0;i<2;i++)
        if (dh_field.siege.hit[i]) jhen_mws_cancel(dh_field.actor,dh_field.siege.hit[i]);
    if (dh_field.shock.hit) jhen_mws_cancel(dh_field.actor,dh_field.shock.hit);
    dh_rock_clear();
    memset(&dh_field,0,sizeof dh_field);
}
static unsigned dh_query_rock(bool broken) {
    const DhRock *r=dh_field.current;
    return dahren_rock_q9(broken,r!=NULL,r && r->phase!=DH_PREP);
}
static uint16_t dh_serial(void) {
    uint16_t id=++g_jhen_shells.next_serial;
    if (!id || id==65535u) id=g_jhen_shells.next_serial=1;
    return id;
}
static DhRock *dh_slot(bool pillar) {
    for (unsigned i=0;i<JHEN_SHELL_POOL_MAX;++i) {
        DhRock *r=&dh_field.slots[i];
        if (r->phase) continue;
        *r=(DhRock){.key=++dh_field.next,.phase=pillar?DH_PREP:DH_FLY,
                    .pillar=pillar,.facility=255};
        return r;
    }
    return NULL;
}
static bool dh_origin(unsigned bone,float y,float z,float out[3]) {
    float m[16];
    if (!jhen_back_matrix(bone,m)) return false;
    for (int i=0;i<3;++i) out[i]=m[12+i]+m[4+i]*y+m[8+i]*z;
    return true;
}
static void dh_show(DhRock *r) {
    /* C0A360 -> C092C8 -> EF8C4C[55] = EF6EE8 (model).
     * Do not additionally loop EF6E80[0] (motion dust) on that model. */
    uint32_t unit=r->pillar ?
        dh_rock_pose(r->key|0x40000000u,r->phase==DH_PREP?7:8,r->pos,r->angle) :
        dh_rock_pose(r->key,0,r->pos,r->angle);
    if (!r->pillar) dh_rock_pose(r->key|0x80000000u,3,r->pos,r->angle);
    if (r->phase==DH_PREP && !(dh_field.sample&512)) {
        dh_field.sample|=512;
        jhen_status(71,21,r->key,unit,g_jhen.current_clip,0);
    }
    unsigned bit=1u<<(r->pillar?1:0);
    if (!(dh_field.sample&bit) && unit && r->hit) {
        dh_field.sample|=bit;
        jhen_status(71,r->pillar?20:12,r->serial,unit,r->hit,r->key);
    }
}
static void dh_attach(Cpu *cpu,DhRock *r,float dt) {
    r->age+=dt;
    float t=r->age>=r->duration ? 1.f : r->age/r->duration;
    float x=0,y=-183.f+959.f*t,z=141.f-349.f*t,m[16];
    if (!jhen_back_matrix(101,m)) { dh_drop(r);return; }
    if (r->age<r->duration && r->age>r->next_jitter) {
        uint32_t word;
        guest_invoke4(cpu,RVA_RNG_NEXT,MAIN+0x191EBB8u,0,0,0,&word);
        unsigned k=r->jitter++&3u;
        x=(word&15u)*((k&1)?-1.f:1.f);
        y+=((word>>2)&15u)*3.2f;
        z+=((word>>4)&15u)*((k==1 || k==2)?-1.f:1.f);
        r->next_jitter=r->age+1.f+((word>>6)&15u);
    }
    for (int i=0;i<3;++i) r->pos[i]=m[12+i]+m[i]*x+m[4+i]*y+m[8+i]*z;
    r->angle[1]=jhen_yaw_toward_xz(0,0,m[8],m[10],g_jhen.yaw_u16);
    r->angle[0]=(uint16_t)(int)(atan2f(-m[9],hypotf(m[8],m[10]))*10430.37835f);
    r->angle[2]=(uint16_t)(int)(atan2f(m[1],m[5])*10430.37835f);
    dh_show(r);
}
static void dh_prime(Cpu *cpu,float duration,float dt) {
    if (g_jhen.part_breaks[2] || (dh_field.current && dh_field.current->phase==DH_PREP)) return;
    DhRock *r=dh_slot(true);
    if (!r) return;
    dh_field.current=r;
    r->duration=duration;r->hp=500;
    dh_attach(cpu,r,dt);
    if (r->phase==DH_PREP) {
        play_jhen_world_sound(cpu,dh_field.actor,220,r->pos);
        dh_receive(cpu,r);
    }
}
static void dh_launch(DhRock *r,const float goal[3],uint16_t serial,bool tracking) {
    float dx=goal[0]-r->pos[0],dz=goal[2]-r->pos[2];
    float d=hypotf(dx,dz);
    if (!(d>0.f)) { dh_drop(r);return; }
    float speed=r->pillar?40.f:75.f,minimum=r->pillar?40.f:80.f;
    if (d/speed<minimum) speed=d/minimum;
    float time=d/speed;
    r->v[0]=dx*(speed/d);r->v[2]=dz*(speed/d);
    r->v[1]=(goal[1]-r->pos[1]+time*time)/time;
    memcpy(r->goal,goal,sizeof r->goal);
    if (r->pillar) {
        r->hp=tracking?100:200;
        r->angle[2]=0;
        dh_rock_stop(r->key|0x40000000u);
        if (r->receiver) {
            write32(r->receiver+60,(uint32_t)dh_hurt[1]);
            write8(r->receiver+54,read8(r->receiver+54)|1u);
        }
    }
    r->phase=DH_FLY;r->age=0;r->serial=serial;
    dh_show(r);
}
/* 82C494 -> 8346C8. Positive distances are relative to the live
 * heading. Only the negative sentinel scatters around the fort. */
static void dh_final_volley(const JhenState *s,unsigned i) {
    float start[3],target[3]={9642.f,0,0};
    if (!dh_origin(140,570.f,500.f,start)) return;
    if (i<4) {
        jhen_rotate_root_delta_yaw((float[3]){0,0,4000.f+2000.f*i},s->yaw_u16,target);
        for (int k=0;k<3;k++) target[k]+=s->pos[k];
    } else jhen_scatter_rock_target(target,1000.f,s->dah.rock_seed);
    DhRock *r=dh_slot(false);
    if (!r) return;
    memcpy(r->pos,start,12);
    dh_launch(r,target,dh_serial(),false);
}
/* 82D908/DC74 -> 661D18 type 5 variant 9. C59698/C598D0
 * keep one fixed world center, scale 1 and a 100-tick lifetime. */
static void dh_shock_tick(float dt,bool start,bool heavy) {
    static const uint8_t row[56]={[2]=10,[6]=0x13,[8]=16,[12]=1,[25]=5,[28]=1,[42]=128,[43]=63};
    uint32_t actor=dh_field.actor,*hit=&dh_field.shock.hit;
    if (start) {
        if (*hit) jhen_mws_cancel(actor,*hit);
        *hit=0;
        dh_field.shock.left=0;
        if (!dh_origin(4,heavy?-840.f:-800.f,heavy?-480.f:400.f,dh_field.shock.point)) return;
        dh_field.shock.left=100.f;
    } else if (dh_field.shock.left<=0.f) {
        if (*hit) jhen_mws_cancel(actor,*hit);
        *hit=0;
        return;
    }
    dh_field.shock.left-=dt;
    JhenMwsCapsule cap={.radius=600.f,.duration=1.f,.power=0};
    memcpy(cap.previous,dh_field.shock.point,12);
    memcpy(cap.current,cap.previous,12);
    if (!*hit) *hit=dh_rock_attack(actor,row,5,UINT16_MAX);
    if (*hit) jhen_mws_sweep_one(actor,*hit,&cap);
}
static void dh_small(const JhenState *s,unsigned index) {
    bool burst=s->action_id==24;
    float target[3]={0,0,0},start[3];
    if (!dh_origin(burst?140:100,burst?570.f:0.f,burst?500.f:0.f,start)) return;
    uint16_t seed=s->dah.rock_seed;
    if (burst || (!index && s->action_id==8)) memcpy(target,s->hunter_pos_hint,12);
    else target[2]=index==1?2000.f:index==2?-3000.f:0.f;
    if (burst) for (unsigned i=0;i<index;++i) {
        /* 2B02C0. The 64-bit product is narrowed after the high shift. */
        uint32_t x=176u*(seed?seed:1u);
        seed=(uint16_t)(x+173u*(((uint64_t)538291879u*(x+1u))>>45));
    }
    if (burst ? index!=0 : (index!=0 || s->action_id==11))
        jhen_scatter_rock_target(target,1000.f,seed);
    DhRock *r=dh_slot(false);
    if (!r) return;
    memcpy(r->pos,start,12);
    if (burst && (!index || !dh_field.volley)) dh_field.volley=dh_serial();
    dh_launch(r,target,burst?dh_field.volley:dh_serial(),false);
}
static void dh_large(const JhenState *s) {
    DhRock *r=dh_field.current;
    if (!r || r->phase!=DH_PREP || s->part_breaks[2]) return;
    const DahrenRockPoint *p=dahren_rock_fixed(s->action_id,3,s->dah.rock_seed,s->pos[0],false);
    if (p) {
        r->facility=p->facility;
        dh_launch(r,(float[3]){p->x,p->y,p->z},dh_serial(),false);
    } else if (s->action_id==31) dh_launch(r,s->hunter_pos_hint,dh_serial(),true);
}
/* 82E4D0/508 -> C6F900, C6B338/494. Type 5 is a segment from
 * source joint 101 to a point 15000 along the launch yaw (s0 at
 * 6620C4), type 6 is a sphere on the same joint. Different HTS groups,
 * default serials and lifetimes. Neither is a second ship damage event. */
static void dh_siege_tick(Cpu *cpu,float dt,bool start) {
    static const uint8_t hds[2][56]={
        {[2]=99,[4]=120,[6]=3,[9]=1,[11]=50,[12]=1,[25]=3,[26]=2,[29]=25,[42]=128,[43]=63},
        {[2]=99,[4]=120,[6]=3,[9]=1,[11]=50,[12]=1,[25]=4,[26]=2,[29]=25,[42]=128,[43]=63}
    };
    uint32_t actor=dh_field.actor;
    if (start) {
        dh_field.siege.left[0]=225.f;
        dh_field.siege.left[1]=100.f;
        dh_field.siege.launch_yaw=g_jhen.yaw_u16;
    }
    for (unsigned i=0;i<2;i++) {
        uint32_t *hit=&dh_field.siege.hit[i];
        float *left=&dh_field.siege.left[i];
        if (*left<=0.f) {
            /* Release after GU consumes the final submitted sweep. */
            if (*hit) {jhen_mws_cancel(actor,*hit);*hit=0;}
            if (!i && dh_field.siege.fx[0]) {
                for (int k=0;k<2;k++) {
                    dh_rock_stop(dh_field.siege.fx[k]);
                    dh_field.siege.fx[k]=0;
                }
                dh_rock_pose(++dh_field.next,12,dh_field.siege.end,dh_field.siege.angle);
            }
            continue;
        }
        *left-=dt;
        JhenMwsCapsule cap={.radius=i?1200.f:750.f,.duration=1.f,
            .power=jhen_shells_scaled_power(actor,3)};
        if (!dh_origin(101,i?0.f:-300.f,i?600.f:350.f,cap.previous)) continue;
        if (i) memcpy(cap.current,cap.previous,12);
        else {
            float delta[3],v[3],near[3],len=0,dot=0;
            jhen_rotate_root_delta_yaw((const float[3]){0,0,15000},dh_field.siege.launch_yaw,delta);
            for (int k=0;k<3;k++) {
                cap.current[k]=g_jhen.pos[k]+delta[k];
                v[k]=cap.previous[k]-cap.current[k];
                len+=v[k]*v[k];dot+=v[k]*(g_jhen.hunter_pos_hint[k]-cap.current[k]);
            }
            uint16_t *rot=dh_field.siege.angle;
            rot[0]=(uint16_t)(int)(atan2f(v[1],hypotf(v[0],v[2]))*10430.37835f);
            rot[1]=jhen_yaw_toward_xz(0,0,-v[0],-v[2],dh_field.siege.launch_yaw);
            memcpy(dh_field.siege.end,cap.current,12);
            if (start) {
                /* C6E9B4 -> 1DFDDC: single 213 at nearest point. */
                float u=dot<=0.f?0.f:dot>=len?1.f:dot/len;
                for (int k=0;k<3;k++) near[k]=cap.current[k]+u*v[k];
                play_jhen_world_sound(cpu,actor,213,near);
            }
            for (int k=0;k<2;k++) {
                if (start) dh_field.siege.fx[k]=++dh_field.next;
                if (dh_field.siege.fx[k])
                    dh_rock_pose(dh_field.siege.fx[k],start?(k?11u:2u):UINT32_MAX,cap.current,rot);
            }
        }
        if (!*hit) *hit=dh_rock_attack(actor,hds[i],3+i,UINT16_MAX);
        if (*hit) jhen_mws_sweep_one(actor,*hit,&cap);
    }
}
static void dh_rock_events(Cpu *cpu,const JhenState *s,float dt) {
    if (!dh_field.actor || dh_field.actor!=s->actor_va) return;
    unsigned cat=s->action_cat,id=s->action_id;
    float a=s->anim_frame,b=s->native_motion_frame;
    /* 1B4038 type 27 -> 831E00, mode 2: only 7/21 before 1500.
     * Stop the early attachment on an accepted interrupt as well. */
    if (cat==7 && id==21 && s->current_clip==0x237 && a>=200 && a<1500 &&
        (b>=1500 || g_jhen.motion_gen!=s->motion_gen || !g_jhen.emc_action_active))
        dh_rock_stop(UINT32_MAX-1u);
    if (!s->emc_action_active || s->dah.reaction || !s->native_motion_sample_ready ||
        s->native_motion_clip!=s->current_clip || b<=a) return;
    if ((cat==6 && id==36) || (cat==1 && id==6)) {
        if (a<270 && b>=270) dh_prime(cpu,120,dt);
    } else if (cat==7) {
        if (id==21 && s->current_clip==0x237) {
            if (a<200 && b>=200 && b<1500) dh_siege_dust(s->actor_va,1);
            if (a<1480 && b>=1480) dh_siege_dust(s->actor_va,0);
            if (a<1630 && b>=1630) dh_siege_tick(cpu,dt,true);
        } else if (id==3 && s->current_clip==0x239) {
            for (unsigned i=0;i<5;i++) {
                float at=308.f+3.f*i;
                if (a<at && b>=at) dh_final_volley(s,i);
            }
        } else if (id==9 || id==10 || id==13 || id==14) {
            bool heavy=id==9 || id==13;
            float at=heavy?680.f:326.f;
            if (a<at && b>=at) dh_shock_tick(dt,true,heavy);
        } else if (id==24 || id==8 || id==11) {
            for (unsigned i=0;i<(id==24?5u:3u);++i) {
                float at=140.f+4.f*i;
                if (a<at && b>=at) dh_small(s,i);
            }
        } else if ((id==25 || id==30) && a<324 && b>=324) dh_large(s);
        else if (id==26 || id==29 || id==31) {
            if (s->current_clip==0x235 && a<516 && b>=516) dh_large(s);
            if (s->current_clip==0x23b && a<206 && b>=206) dh_prime(cpu,82,dt);
        }
    }
}
static void dh_flight(Cpu *cpu,DhRock *r,float dt) {
    /* 1028958[2], 102C5E0[0] expanded as GU HDS, factor 1 at +40. */
    static const uint8_t hds[2][56]={
        {[2]=99,[4]=80,[6]=2,[8]=64,[11]=40,[12]=1,[25]=2,[26]=2,[29]=10,[42]=128,[43]=63},
        {[2]=99,[4]=80,[6]=2,[8]=64,[11]=40,[12]=1,[26]=2,[29]=10,[42]=128,[43]=63}
    };
    JhenMwsCapsule cap={.radius=r->pillar?300.f:130.f,.duration=1.f,
        .power=jhen_shells_scaled_power(dh_field.actor,0)};
    memcpy(cap.previous,r->pos,12);
    /* C61B80 default arm, subtype 2. MWS1 returns -1 without a
     * completed scan and 255 for a submitted sweep with no contact. */
    int result=!r->pillar && r->hit ? dh_rock_contact(dh_field.actor,r->hit) : -1;
    bool contact=result>=0 && result!=255;
    if (!r->pillar && r->age+dt>=300.f) {
        dh_drop(r); /* C61B80 label 17, no timeout burst for subtype 2. */
        return;
    }
    if (!contact) {
        r->age+=dt;
        for (int i=0;i<3;++i) r->pos[i]+=r->v[i]*dt;
        r->pos[1]-=dt*dt;
        r->v[1]-=2.f*dt;
    }
    bool landed=false;
    if (r->pillar) {
        landed=r->v[1]<0 && r->pos[1]<=r->goal[1];
        if (landed) memcpy(r->pos,r->goal,12);
        r->angle[1]=jhen_yaw_toward_xz(0,0,r->v[0],r->v[2],r->angle[1]);
        r->angle[0]=(uint16_t)(int)(atan2f(hypotf(r->v[0],r->v[2]),r->v[1])*10430.37835f);
    } else if (contact) landed=true;
    else {
        float point[4];
        DhSurface face={0};
        landed=dh_segment(cpu,r->pos,cap.previous,48,point,&face);
        if (landed) {
            memcpy(r->pos,point,12);
            /* C62588: horizontal approach and the surface normal. */
            const float *normal=face.normal;
            float d=hypotf(r->v[0],r->v[2]);
            float sx=d>0 ? r->v[0]/d : 0.f,cz=d>0 ? r->v[2]/d : 1.f;
            float along=normal[0]*sx+normal[2]*cz;
            float across=normal[0]*cz-normal[2]*sx;
            r->angle[1]=jhen_yaw_toward_xz(0,0,r->v[0],r->v[2],0);
            r->angle[0]=(uint16_t)(int)(atan2f(along,normal[1])*10430.37835f);
            r->angle[2]=(uint16_t)(int)(atan2f(-across,hypotf(along,normal[1]))*10430.37835f);
        }
    }
    if (r->pillar && landed) {
        r->phase=DH_LAND;
        dh_landing(cpu,r,cap.previous);
    }
    if (!contact) {
        if (!r->hit) r->hit=dh_rock_attack(dh_field.actor,hds[r->pillar],r->pillar?0:2,r->serial);
        memcpy(cap.current,r->pos,12);
        if (r->hit) jhen_mws_sweep_one(dh_field.actor,r->hit,&cap);
    }
    if (landed && !r->pillar) {
        dh_rock_stop(r->key);
        dh_rock_stop(r->key|0x80000000u);
        dh_rock_burst(r,1,r->angle,contact?2:1);
        r->phase=DH_RETIRE;
        return;
    }
    dh_show(r);
}
/* 82B85C -> 835594 -> 833448. Mode 7 belongs to the special
 * scenario only. Slot offsets are joint-local (s0/s1/s2). */
extern uint32_t dh_board_mark(uint32_t actor,uint32_t key,uint32_t bone,const float offset[3]);
static void dh_board_marks(const JhenState *s) {
    static const struct {unsigned bone; float offset[3];} mark[]={
        {0,{0,0,0}}, {141,{-800,-150,-350}}, {3,{1200,-250,200}}, {3,{-1200,-250,200}},
        {140,{540,440,40}}, {141,{460,430,110}}, {142,{390,400,200}},
        {140,{-540,440,40}}, {141,{-460,430,110}}, {142,{-390,400,200}},
        {4,{0,550,2500}}, {16,{0,250,0}}, {19,{-200,200,150}}
    };
    if (dh_field.actor!=s->actor_va) return;
    unsigned want[3]={0};
    unsigned id=s->action_id,progress=s->emc.progress[0];
    if (s->emc_action_active && s->result==JHEN_RESULT_ACTIVE && !s->dah.reaction) {
        if (s->action_cat==6) {
            if (id==29 && s->dah.phase==1) {
                unsigned first=s->current_clip==12?4:7;
                for (unsigned i=0;i<3;i++) want[i]=first+i;
            } else if (id==14 && (progress==48 || progress==94) && s->anim_frame<450.f)
                want[0]=10;
            else if (id==40 || id==41) {
                if (progress==63) want[0]=1;
                if ((progress==16 || progress==106) && s->part_breaks[5]) want[0]=2;
                if (progress==59 && s->part_breaks[4]) want[0]=3;
            }
        } else if (s->action_cat==10 && s->current_clip==0x33c) {
            if (s->part_breaks[5]) want[0]=11;
            if (s->part_breaks[4]) want[1]=12;
        }
    }
    for (unsigned i=0;i<3;i++) {
        unsigned m=want[i],key=UINT32_MAX-2u-i;
        if (dh_field.marks[i] && dh_field.marks[i]!=m) dh_rock_stop(key);
        dh_field.marks[i]=m;
        if (m) dh_board_mark(s->actor_va,key,mark[m].bone,mark[m].offset);
    }
}
static void dh_rocks_tick(Cpu *cpu,uint32_t actor,float dt) {
    if (!dh_owned() || g_jhen.phase2_loading || g_jhen.phase2_transfer_requested) {
        dh_rocks_close();return;
    }
    if (actor!=dh_field.actor) {
        dh_rocks_close();
        dh_field.actor=actor;
        dh_rock_preload();
    }
    if (dh_field.shock.hit || dh_field.shock.left>0) dh_shock_tick(dt,false,false);
    if (dh_field.siege.left[0]>0 || dh_field.siege.hit[0] || dh_field.siege.hit[1] || dh_field.siege.fx[0])
        dh_siege_tick(cpu,dt,false);
    if ((dh_field.sample&3u) && dh_field.draw!=63u) {
        unsigned state=dh_flight_draw_state();
        if (state!=dh_field.draw) {
            dh_field.draw=state;
            jhen_status(72,12,state&7u,g_jhen.current_clip,(state>>3)&7u,0);
        }
    }
    for (unsigned i=0;i<JHEN_SHELL_POOL_MAX;++i) {
        DhRock *r=&dh_field.slots[i];
        if (!r->phase) continue;
        if (r->phase==DH_RETIRE) {dh_drop(r);continue;}
        if (r->phase==DH_PREP) {
            if (g_jhen.part_breaks[2]) r->hp=0;
            else dh_attach(cpu,r,dt);
        } else if (r->phase==DH_FLY) dh_flight(cpu,r,dt);
        else {
            if (r->hit) {jhen_mws_cancel(actor,r->hit);r->hit=0;}
            r->blocked=r->facility!=255;
            if (r->blocked && !(dh_field.sample&4)) {
                dh_field.sample|=4;
                jhen_status(74,1,r->key,r->facility,dahren_rock_lock(r->facility),g_jhen.area);
            }
            if (dh_clear_landed_pillar()) r->hp=0;
        }
        if (!r->pillar) continue;
        uint32_t q=r->receiver;
        if (q && read8(q+6)!=255) {
            int damage=(int16_t)read16(q+52);
            write16(q+52,0);
            write8(q+6,255);
            r->hp-=damage;
            if (damage && !(dh_field.sample&8)) {
                dh_field.sample|=8;
                jhen_status(74,2,r->key,r->phase,damage,r->hp);
            }
        }
        if (r->hp<=0) dh_break_pillar(cpu,r);
        else dh_receive(cpu,r);
    }
}
