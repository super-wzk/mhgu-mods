/* XR 1002e1ae4 -> 1002e2720 -> 1002e1cbc(0).
 * Included after the production native-call/PEL/shell helpers. */
/* Hunter pull/dust/crystal-follow moved to isolated CommonLarge vtable slots 11 & 10. */

typedef struct { uint32_t handle; float left,x,y,z; bool active; } NefWarning;
typedef struct { uint32_t player,handle; } NefSuctionDust;
typedef struct {
    uint32_t owner,owner_fx,channel,raised_fx,screen_fx;
    uint32_t rng[4];
    float interval,attract_left,attract_x,attract_y,attract_z;
    float sound_cd,sound_x,sound_y,sound_z;
    uint8_t batch,attract_mode;
    bool batch_pending,sound_pending;
    uint16_t source_serial;
    NefWarning warning[128];
    NefSuctionDust dust[4]; /* Native sPlayer's four hunter entries. */
} NefMove05;
static NefMove05 g_move05;

/* XR 100e40c34 initializes the manager time base to 30, like GU; its
 * 100e42574 -> 100e56ac4 producer already normalizes elapsed seconds.
 * Actor+2d00 and the independent type4 clock use half that unit delta. */
/* Native cUnit::cUnit (0x887958) initializes +4=0 and +12=0x000f4ff9; GU checks
 * ((mBeFlag & 7) - 1) <= 1 at 0x4a1bbc and 0xdf4734 for live units. Only
 * uShellEmBase00 writes +4=1/0xfe (0x3f9928/0x3fabc4); uEnemy/uPlayer leave +4=0. */
static inline bool move05_unit_live(uint32_t u) {
    return u >= 0x10000u && ((read32(u + 12u) & 7u) - 1u) <= 1u;
}
static float move05_clock(uint32_t actor) { return get_unit_dt(actor)*0.5f; }

/* Native 40978 passes channel+4 as an index to 3267D0; 329308 stores
 * manager.table[index], NOT the channel wrapper, in core+52. Use the same
 * relocated manager GOT as the native factory, including unload rejection. */
static uint32_t move05_pel_resource(void) {
    uint32_t channel=g_move05.channel;
    if(channel<0x10000u) return 0;
    uint32_t slot=read32(MAIN+0x18394b0u),manager=slot?read32(slot):0;
    if(!manager) return 0;
    uint32_t id=read32(channel+4u),count=read32(manager+92u),table=read32(manager+96u);
    if(id>=count || !table) return 0;
    return read32(table+4u*id);
}
static bool move05_handle_live(uint32_t h,uint32_t pid) {
    uint32_t pel=move05_pel_resource();
    return h>=0x10000u && read32(h)==MAIN+0x1731578u && read8(h+48u)!=2u &&
        pel && read32(h+52u)==pel && read32(h+64u)==2u && read32(h+436u)==pid;
}
static void move05_stop(Cpu *c,uint32_t *handle,uint32_t pid) {
    /* GU 0x32a400(h, 0) calls vtable[+0x9c] -> child[+0x128] (uEffect::finish),
     * matching MHXR 0x1002e1d70 vtable[+0xd8] so em120_005 (64/96/128f fade-out),
     * warnings, and dust finish smoothly instead of arg1=1 immediate cUnit::kill. */
    if(move05_handle_live(*handle,pid)) guest_call4(c,RVA_EFX_STOP,*handle,0u,0u,0u);
    *handle=0;
}
static void move05_release(Cpu *c,uint32_t actor) {
    if(g_move05.owner!=actor) return;
    move05_stop(c,&g_move05.owner_fx,2304u);
    g_move05.attract_mode=0;
    g_nef.move05_raise_step=0;
    for(unsigned i=0;i<4;i++) move05_stop(c,&g_move05.dust[i].handle,2309u);
    /* Warnings belong to the live owner, not this action serial. */
}
static void move05_forget(Cpu *c) {
    move05_stop(c,&g_move05.owner_fx,2304u);
    move05_stop(c,&g_move05.raised_fx,2307u);
    move05_stop(c,&g_move05.screen_fx,2308u);
    for(unsigned i=0;i<4;i++) move05_stop(c,&g_move05.dust[i].handle,2309u);
    for(unsigned i=0;i<128;i++) if(g_move05.warning[i].active)
        move05_stop(c,&g_move05.warning[i].handle,2305u);
    memset(&g_move05,0,sizeof(g_move05));
    g_nef.move05_raised=false;
    g_nef.move05_raise_step=0;
}
/* XR 1002da258 -> 1007ef9a8(actor,0). GU 600BCE6C also clears
 * the native rage timer/gauge and refreshes dependent flags. */
static void move05_suppress_rage(Cpu *c,uint32_t actor) {
    if(g_move05.owner==actor && g_nef.move05_raised)
        guest_call4(c,0x0bce6cu,actor,0u,0u,0u);
}

/* Original 1010907f4/1010908ac xorshift state, including seed diffusion. */
static uint32_t move05_random(void) {
    uint32_t t=g_move05.rng[0]^(g_move05.rng[0]<<15),w=g_move05.rng[3];
    g_move05.rng[0]=g_move05.rng[1];g_move05.rng[1]=g_move05.rng[2];
    g_move05.rng[2]=w;return g_move05.rng[3]=(t^(t>>4))^w^(w>>21);
}
static void move05_seed(uint32_t seed) {
    uint32_t x=seed^0x00ac9365u,y=0x159a55e5u,z=0x1f123bb5u,w=0x05491333u;
    for(unsigned i=0;i<100;i++) {
        uint32_t a=y,b=z,d=w;
        x^=0x65ac9365u>>(x&3u);
        x=x^(x>>3)^(x>>4)^(x<<3)^(x<<4);
        uint32_t t=x^(x<<15);t^=t>>4;t^=d^(d>>21);
        y=b;z=d;w=t;
        g_move05.rng[0]=a;g_move05.rng[1]=b;g_move05.rng[2]=d;g_move05.rng[3]=t;
    }
}

/* GU 60183AD0 returns height in s0; fifth through seventh args are stacked.
 * Use the same relocated scene-manager GOT as native 60FBA184. */
/* 601815A4 writes a 48-byte contact. These are its low 12 material
 * bits; +3 is the upper attribute nibble, not another 4 low bits. */
static unsigned nef_surface_flags(uint32_t addr) {
    return read8(addr)|((unsigned)read8(addr+1u)<<8)|((unsigned)read8(addr+2u)<<11);
}
static bool nef_floor_contact(Cpu *c,uint32_t actor,float x,float y,float z,float *height,unsigned *land) {
    GuestFn fn=lookup(MAIN+0x183ad0u);
    uint32_t singleton=read32(MAIN+0x1839320u),manager=read32(singleton);
    if(!fn || !manager || g_in_guest_call || c->r[13]<0x12000u) return false;
    Cpu saved=*c;uint32_t sp=(saved.r[13]-128u)&~15u;uint8_t old[128];
    memcpy(old,(void *)(GB+sp),128);memset((void *)(GB+sp),0,128);
    writef32(sp+32,x);writef32(sp+36,y);writef32(sp+40,z);
    write32(sp,sp+64);write32(sp+4,land?sp+80u:0u);write32(sp+8,0);
    c->r[0]=manager;c->r[1]=sp+32;c->r[2]=0;c->r[3]=read8(actor+0x1054u);
    c->r[13]=sp;c->pc=MAIN+0x183ad0u;g_in_guest_call=true;fn(c);g_in_guest_call=false;
    float h;memcpy(&h,c->simd,4);bool ok=read8(sp+64)!=0;
    if(ok && land)*land=nef_surface_flags(sp+80u);
    *c=saved;memcpy((void *)(GB+sp),old,128);
    if(!ok || !isfinite(h))return false;
    if(!height)return true;
    if(fabsf(y-h)>=500.0f)return false;
    *height=h;return true;
}
static bool move05_ground(Cpu *c,uint32_t actor,float x,float y,float z,float *height) {
    return nef_floor_contact(c,actor,x,y,z,height,NULL);
}
/* Private move05 PEL IDs have one posting path each. Retire every earlier
 * reference before claiming a pool-reused address, including hunter dust;
 * an expired warning still owns its delayed shell, only its FX handle clears. */
static uint32_t move05_claim_handle(uint32_t h) {
    if(!h) return 0;
    if(g_move05.owner_fx==h) g_move05.owner_fx=0;
    if(g_move05.raised_fx==h) g_move05.raised_fx=0;
    if(g_move05.screen_fx==h) g_move05.screen_fx=0;
    for(unsigned i=0;i<4;i++)
        if(g_move05.dust[i].handle==h) g_move05.dust[i].handle=0;
    for(unsigned i=0;i<128;i++)
        if(g_move05.warning[i].handle==h) g_move05.warning[i].handle=0;
    return h;
}
static uint32_t move05_post_world(Cpu *c,uint32_t actor,uint32_t pid,float x,float y,float z) {
    uint32_t req=actor+0xb640u;
    init_world_effect_req(c,actor,req,x,y,z);
    uint32_t h=guest_call4(c,RVA_POST_PEL_EFFECT,actor,2u,pid,req);
    return move05_claim_handle(h);
}
/* Reuse D044/MG005's delayed-request + native child TRS synchronization.
 * Setting only a child misses the first postMove allocation; setting only
 * the parent misses existing children and their cached frozen transforms. */
static void move05_dust_pose(Cpu *c,uint32_t h,uint32_t pl,float yaw) {
    float pos[3]={readf32(pl+0x40u),readf32(pl+0x44u),readf32(pl+0x48u)};
    float deg[3]={0,yaw*57.29577951308232f,0};
    for(unsigned k=0;k<3;k++) {
        writef32(h+0x70u+4*k,pos[k]);writef32(h+0x130u+4*k,pos[k]);
        writef32(h+0xa0u+4*k,deg[k]);
    }
    write32(h+0x84u,read32(h+0x84u)|0x40000002u);
    for(unsigned j=0;j<2;j++) {
        uint32_t draw=read32(h+0x150u+4*j);
        if(!draw) continue;
        for(unsigned k=0;k<3;k++) {
            writef32(draw+0x240u+4*k,pos[k]);
            if(read8(draw+0x370u)) {
                writef32(draw+0x330u+4*k,pos[k]);
                writef32(draw+0x340u+4*k,deg[k]*0.017453292519943295f);
            }
        }
    }
    if(g_in_guest_call || c->r[13]<0x12000u) return;
    Cpu saved=*c;uint32_t sp=(saved.r[13]-96u)&~15u;uint8_t old[96];
    memcpy(old,(void *)(GB+sp),96);memset((void *)(GB+sp),0,96);c->r[13]=sp;
    for(unsigned k=0;k<3;k++) {writef32(sp+32+4*k,pos[k]);writef32(sp+48+4*k,deg[k]);}
    guest_call4(c,0x32a4c4u,h,sp+48u,0,0);
    guest_call4(c,0x32a45cu,h,sp+32u,0,0);
    *c=saved;memcpy((void *)(GB+sp),old,96);
}
static void move05_dust_update(Cpu *c,uint32_t pl,bool active,float dx,float dz,float step) {
    uint32_t got=read32(MAIN+RVA_SPLAYER_GOT),manager=got?read32(got):0;
    if(!manager) return;
    for(unsigned i=0;i<4;i++) if(read32(manager+0x1cu+4*i)==pl) {
        NefSuctionDust *d=&g_move05.dust[i];
        if(d->player!=pl) {move05_stop(c,&d->handle,2309u);d->player=pl;}
        if(!active || step<=1.0f) {move05_stop(c,&d->handle,2309u);return;}
        if(!move05_handle_live(d->handle,2309u)) {
            /* XR +8 is GU +12: both native actor gates consume 0x4807,
             * and native EFX carries the same 0x3ff0000 layer bits. */
            uint32_t flags=read32(pl+12u);
            if((flags&0x4807u)!=0x4802u || !(flags&0x3ff0000u)) return;
            d->handle=move05_post_world(c,g_move05.owner,2309u,
                readf32(pl+0x40u),readf32(pl+0x44u),readf32(pl+0x48u));
        }
        if(move05_handle_live(d->handle,2309u))
            move05_dust_pose(c,d->handle,pl,atan2f(dx,dz));
        return;
    }
}
/* A removed hunter no longer runs lateMove. Release its effect from the
 * owner's update as well, using the actual roster rather than a timeout. */
static void move05_dust_prune(Cpu *c,uint32_t actor) {
    uint32_t got=read32(MAIN+RVA_SPLAYER_GOT),manager=got?read32(got):0;
    for(unsigned i=0;i<4;i++) {
        NefSuctionDust *d=&g_move05.dust[i];
        if(!d->player) continue;
        uint32_t pl=manager?read32(manager+0x1cu+4*i):0;
        if(pl!=d->player || !move05_unit_live(pl) ||
           read8(pl+0x1054u)!=read8(actor+0x1054u)) {
            move05_stop(c,&d->handle,2309u);d->player=0;
        }
    }
}
static void move05_candidate(Cpu *c,uint32_t actor,float x,float y,float z,float radius,float low) {
    float angle=(float)move05_random()*2.3283064365386963e-10f*6.283185307179586f;
    float r=low+(1.0f-low)*sqrtf((float)move05_random()*2.3283064365386963e-10f);
    x+=radius*r*sinf(angle);z+=radius*r*cosf(angle);y+=10.0f;
    float ground;
    if(!move05_ground(c,actor,x,y,z,&ground)) return;
    for(unsigned i=0;i<128;i++) if(!g_move05.warning[i].active) {
        NefWarning *w=&g_move05.warning[i];w->active=true;
        w->x=x;w->y=ground;w->z=z;w->left=60.0f;
        w->handle=move05_post_world(c,actor,2305u,x,ground,z);return;
    }
    if(host_log) host_log("[NefMove05] warning capacity exhausted; no live object overwritten\n");
}
static void move05_batch(Cpu *c,uint32_t actor) {
    uint32_t rec=read32(actor+0x1428u);
    float x=readf32(rec+0x40u),y=readf32(rec+0x44u),z=readf32(rec+0x48u);
    for(unsigned i=0;i<5;i++) move05_candidate(c,actor,x,y,z,8000.0f,0.1f);
    /* Native selected-target position, supplied by the uEnemy targeting pass;
     * never substitute the first player found in the same area. */
    guest_call4(c,0x0c46c8u,actor,0u,0u,0u);
    x=readf32(rec+0x1d0u);y=readf32(rec+0x1d4u);z=readf32(rec+0x1d8u);
    move05_candidate(c,actor,x,y,z,1000.0f,0.0f);
    for(unsigned i=0;i<2;i++) move05_candidate(c,actor,x,y,z,3000.0f,0.2f);
}
/* XR 1002D9B94 coalesces request75 and keeps the closest position to the
 * active camera. 1002D9768 consumes it once, then applies cooldown12 in
 * the unit clock. This is separate from the two animation MSS sequences. */
static void move05_sound_candidate(float x,float y,float z) {
    if(g_move05.sound_cd>0.0f) return;
    if(g_move05.sound_pending) {
        /* Reuse MG005's native current-camera producer, never player XYZ. */
        uint32_t manager=read32(MAIN+0x2126504u),camera=manager?read32(manager+0x54u):0;
        if(!camera) return;
        float dx=readf32(camera+0x40u)-x,dy=readf32(camera+0x44u)-y,dz=readf32(camera+0x48u)-z;
        float ox=readf32(camera+0x40u)-g_move05.sound_x;
        float oy=readf32(camera+0x44u)-g_move05.sound_y,oz=readf32(camera+0x48u)-g_move05.sound_z;
        if(ox*ox+oy*oy+oz*oz<=dx*dx+dy*dy+dz*dz) return;
    }
    g_move05.sound_pending=true;g_move05.sound_x=x;g_move05.sound_y=y;g_move05.sound_z=z;
}
static void move05_sound_tick(Cpu *c,uint32_t actor) {
    if(g_move05.sound_cd>0.0f) g_move05.sound_cd-=get_unit_dt(actor);
    if(!g_move05.sound_pending) return;
    uint32_t manager=read32(MAIN+0x1896f5cu),resource=read32(actor+4380u+368u);
    GuestFn fn=lookup(MAIN+0x4ee980u);
    if(manager && resource && fn && !g_in_guest_call && c->r[13]>=0x12000u) {
        /* Existing water-world SE adapter, seven integer ABI arguments.
         * The actor's real bind/resource producer owns this SRQR. */
        Cpu saved=*c;uint32_t sp=(saved.r[13]-96u)&~15u;uint8_t old[96];
        memcpy(old,(void *)(GB+sp),96);memset((void *)(GB+sp),0,96);
        write32(sp,actor);write32(sp+4,sp+32u);write32(sp+8,actor);
        writef32(sp+32,g_move05.sound_x);writef32(sp+36,g_move05.sound_y);writef32(sp+40,g_move05.sound_z);
        c->r[0]=manager;c->r[1]=11u;c->r[2]=resource;c->r[3]=10075u;
        c->r[13]=sp;c->pc=MAIN+0x4ee980u;g_in_guest_call=true;fn(c);g_in_guest_call=false;
        *c=saved;memcpy((void *)(GB+sp),old,96);
    }
    g_move05.sound_pending=false;g_move05.sound_cd=12.0f;
}
static void tick_move05_objects(Cpu *c,uint32_t actor,float dt) {
    (void)dt;
    if(g_move05.owner && (actor!=g_move05.owner || !is_active_nef_quest() ||
        read32(actor+0xb624u)!=g_move05.channel || !move05_unit_live(actor))) {
        move05_forget(c);return;
    }
    if(g_move05.owner!=actor) return;
    move05_dust_prune(c,actor);
    move05_sound_tick(c,actor);
    /* XR 1002e3dcc: these effects belong to the persistent raise, not to
     * the action. 092 follows the root; 093 uses the authored absolute
     * (0,0,700) transform (100398280 -> 100eea6e0 has no transform owner). */
    move05_suppress_rage(c,actor);
    if(g_nef.move05_raised && !g_nef.move05_raise_step &&
       (int32_t)read32(read32(actor+0x1428u)+0x370u)>0) {
        if(!move05_handle_live(g_move05.raised_fx,2307u)) {
            uint32_t req=actor+0xb640u;
            guest_call4(c,RVA_CEFFECTREQ_INIT,req,0,0,0);
            write8(req+0x0cu,read8(actor+0x1054u));
            g_move05.raised_fx=move05_claim_handle(guest_call4(c,RVA_POST_PEL_EFFECT,actor,2u,2307u,req));
        }
        if(!move05_handle_live(g_move05.screen_fx,2308u))
            g_move05.screen_fx=move05_post_world(c,actor,2308u,0.0f,0.0f,700.0f);
    }
    for(unsigned i=0;i<128;i++) if(g_move05.warning[i].active) {
        NefWarning *w=&g_move05.warning[i];w->left-=move05_clock(actor);
        if(w->left<0.0f) {
            move05_stop(c,&w->handle,2305u);
            /* HTD duration10 is the attack window, not the object lifetime.
             * XR shell129 retires with its effect or at own clock100. */
            spawn_nef_shell00(c,actor,6u,w->x,w->y,w->z,0,0,0,1.0f,200.0f);
            move05_sound_candidate(w->x,w->y,w->z);
            w->active=false;
        }
    }
}
static bool move05_frame_test(Cpu *c,uint32_t actor,float frame,uint32_t rva) {
    uint32_t result=0;
    GuestFn fn=lookup(MAIN+rva);
    if(fn && !g_in_guest_call) {
        Cpu saved=*c;
        if(saved.r[13]<0x11000u) return false;
        uint32_t sp=(saved.r[13]-32u)&~15u;uint8_t old[32];
        if(!readable_span(sp-0x1000u,0x1020u)) return false;
        memcpy(old,(void *)(GB+sp),32);memset((void *)(GB+sp),0,32);
        c->r[13]=sp;c->r[0]=actor;memcpy(c->simd,&frame,4);
        c->pc=MAIN+rva;g_in_guest_call=true;fn(c);g_in_guest_call=false;
        result=c->r[0];*c=saved;memcpy((void *)(GB+sp),old,32);
    }
    return result==1u;
}
static bool move05_cross(Cpu *c,uint32_t actor,float frame) {
    return move05_frame_test(c,actor,frame,0x0b0a30u);
}
static void start_move05(Cpu *c,uint32_t actor,uint32_t rec,uint16_t serial,uint8_t cat,uint8_t act) {
    uint32_t epoch=g_nef.motion_epoch;
    guest_call_motion(c,RVA_SET_MOTION,actor,NEF_MOT_LUNGE_START,4.0f,0.0f);
    if(epoch==g_nef.motion_epoch || read16(actor+0x4b4u)!=NEF_MOT_LUNGE_START) return;
    move05_release(c,actor);
    if(g_move05.owner!=actor) move05_forget(c);
    g_move05.owner=actor;g_move05.channel=read32(actor+0xb624u);
    /* Source Cat7:46/67 never chooses a different handler when +37B8 is set.
     * #10 is this same route with an already completed raise. Commit the
     * standalone test precondition only after native motion200 acceptance;
     * do not manufacture a new 201/crystal-spear attack. */
    if(g_nef.phase==NEF_PHASE_AWAKENED) {
        g_nef.move05_raised=true;g_nef.move05_raise_step=0u;
        sync_nef_vis_mask(actor);
    }
    memset(&g_act,0,sizeof(g_act));g_act.active=true;g_act.source_move05=true;
    g_act.source_arc_channel=g_move05.channel;
    g_act.actor=actor;g_act.serial=serial;g_act.cat=cat;g_act.act=act;
    g_act.kind=NEF_CUST_CRYSTAL_LUNGE;g_act.owned_motion=NEF_MOT_LUNGE_START;
    write8(rec+0x1a1u,1u);
    guest_call4(c,RVA_SET_TARGET_MODE,actor,0u,0u,0u);
    guest_call4(c,RVA_STOP_MOVE,actor,0u,0u,0u);
    disarm_nef_hitboxes(c,actor);set_nef_motion_speed(c,actor,1.0f);
}
static void tick_move05(Cpu *c,uint32_t actor) {
    if(g_act.stage==0u) {
        if(move05_cross(c,actor,100.0f)) {
            uint32_t req=actor+0xb640u;
            guest_call4(c,RVA_CEFFECTREQ_INIT,req,0,0,0);
            write8(req+0x0cu,read8(actor+0x1054u));
            g_move05.owner_fx=move05_claim_handle(guest_call4(c,RVA_POST_PEL_EFFECT,actor,2u,2304u,req));
        }
        if(move05_cross(c,actor,136.0f)) {
            /* Local standalone runtime is the authority for this route. */
            g_act.stage=1u;g_move05.batch=0;g_move05.interval=16.0f;
            g_move05.source_serial=(uint16_t)(g_act.serial+1u);
            move05_seed(g_move05.source_serial);
            g_move05.batch_pending=false;
            g_move05.attract_mode=1u;g_move05.attract_left=180.0f;
            if(!get_nef_joint_world_pos(actor,144u,&g_move05.attract_x,&g_move05.attract_y,&g_move05.attract_z)) {
                move05_release(c,actor);end_nef_custom_action(c,actor);return;
            }
            move05_batch(c,actor);
            g_move05.interval-=move05_clock(actor);
        }
    } else if(g_act.stage==1u) {
        if(g_move05.batch_pending) {
            if(g_move05.batch==2u) {
                g_move05.batch=0;
                /* XR 1002e2720 reselects (1,0,0) before reentering 7:67 (0x43).
                 * GU's corresponding real producer is 600C6E14, with the
                 * fifth, primary-target-slot argument zero on our ABI stack. */
                guest_call4(c,0x0c6e14u,actor,1u,0u,0u);
                move05_seed(++g_move05.source_serial);
            }
            g_move05.interval=16.0f;move05_batch(c,actor);
            g_move05.batch_pending=false;
        }
        g_move05.interval-=move05_clock(actor);
        if(g_move05.interval<=0.0f) {
            g_move05.batch++;
            g_move05.batch_pending=true;
        }
        if(g_move05.attract_left<=0.0f) {
            uint32_t epoch=g_nef.motion_epoch;
            guest_call_motion(c,RVA_SET_MOTION,actor,NEF_MOT_NOVA_COMBO,4.0f,0.0f);
            if(epoch!=g_nef.motion_epoch && read16(actor+0x4b4u)==NEF_MOT_NOVA_COMBO) {
                g_act.stage=2u;g_act.owned_motion=NEF_MOT_NOVA_COMBO;
                g_nef.move05_raised=true;g_nef.move05_raise_step=1u;
                /* attack46 -> attack67 -> attack49. +3739 persists across
                 * a later loss of +36f8. Never commit on a refused motion. */
                g_nef.phase=NEF_PHASE_AWAKENED;
                g_nef.tail_crystal_attached=true;
                g_nef.hunt_raised_once=true;
                g_nef.crystal.remaining=g_nef.init_hp/20;g_nef.crystal.pending=false;
                g_nef.pending_phase2_trans=false;
                sync_nef_vis_mask(actor);
                move05_stop(c,&g_move05.owner_fx,2304u);
                g_move05.attract_mode=2u;g_move05.attract_left=90.0f;
                set_nef_motion_speed(c,actor,1.0f);
                arm_nef_hitbox(c,actor,54u,53u,0u,true);
            }
        }
    } else if(readf32(actor+0x500u)>=15.0f &&
        guest_call4(c,RVA_IS_MOTION_END,actor,0,0,0)==1u) {
        move05_release(c,actor);end_nef_custom_action(c,actor);return;
    }
    if(g_act.stage==2u && move05_cross(c,actor,180.0f)) {
        g_nef.move05_raise_step=0;
        sync_nef_vis_mask(actor);
    }
    if(g_move05.attract_mode) {
        g_move05.attract_left-=move05_clock(actor);
        if(g_move05.attract_mode==2u && g_move05.attract_left<=0.0f) g_move05.attract_mode=0;
    }
}

/* Reuse the black-crown project's verified lateMove entry and GU's own
 * collision correction. Shift already-calculated bones by the accepted delta,
 * exactly as 6029C6CC does for late additive movement. */
static void move05_player_shift(Cpu *c,uint32_t pl,float dx,float dz,float step) {
    float d=sqrtf(dx*dx+dz*dz),x=readf32(pl+0x40u),z=readf32(pl+0x48u);
    if(d<1.1920929e-7f || step*step>d*d || !lookup(MAIN+0x2e7aa0u))return;
    writef32(pl+0x40u,x+dx/d*step);writef32(pl+0x48u,z+dz/d*step);
    guest_call4(c,0x2e7aa0u,pl,0,0,0);
    float sx=readf32(pl+0x40u)-x,sz=readf32(pl+0x48u)-z;
    if(!read8(pl+0x3274u)) {
        writef32(pl+0xe0u,readf32(pl+0xe0u)+sx);writef32(pl+0xe8u,readf32(pl+0xe8u)+sz);
        uint32_t n=read32(pl+0x490u),buf=read32(pl+0x494u);
        if(n<=256u && readable_span(buf,n*160u))for(unsigned i=0;i<n;i++) {
            uint32_t p=buf+64u+i*160u;
            writef32(p,readf32(p)+sx);writef32(p+8,readf32(p+8)+sz);
        }
    }
}
typedef struct {
    uint32_t player;
    bool active;
    float dx, dz, step;
} NefPullFrame;
static NefPullFrame g_pull_frame[4];

static void nef_move05_post_move_hunters(Cpu *c, uint32_t actor) {
    uint32_t got = read32(MAIN + RVA_SPLAYER_GOT), sp = got ? read32(got) : 0u;
    if (sp < 0x10000u) return;
    bool pull_ready = (g_move05.owner == actor && g_act.active && g_act.source_move05 &&
                       g_move05.attract_mode && move05_unit_live(actor));
    uint8_t mon_area = read8(actor + 0x1054u);
    for (unsigned s = 0u; s < 4u; s++) {
        g_pull_frame[s].active = false;
        g_pull_frame[s].player = 0u;
        uint32_t pl = read32(sp + 0x1cu + 4u * s);
        if (pl < 0x10000u || !move05_unit_live(pl)) continue;
        if (pull_ready && read8(pl + 0x1054u) == mon_area) {
            float x = readf32(pl + 0x40u), z = readf32(pl + 0x48u);
            float dx = g_move05.attract_x - x, dz = g_move05.attract_z - z;
            float t = g_move05.attract_left;
            float factor = g_move05.attract_mode == 1u
                ? fminf(1.0f, sinf((180.0f - t) / 180.0f * 1.5707963267948966f + 4.71238898038469f) + 1.0f)
                : fmaxf(0.0f, t / 90.0f);
            float step = 24.0f * factor * get_unit_dt(pl);
            g_pull_frame[s].player = pl;
            g_pull_frame[s].active = true;
            g_pull_frame[s].dx = dx;
            g_pull_frame[s].dz = dz;
            g_pull_frame[s].step = step;
            move05_player_shift(c, pl, dx, dz, step);
        }
        basic_player_pull(c, pl);
    }
}

static void nef_move05_late_move_hunters(Cpu *c, uint32_t actor) {
    uint32_t got = read32(MAIN + RVA_SPLAYER_GOT), sp = got ? read32(got) : 0u;
    if (sp < 0x10000u) return;
    for (unsigned s = 0u; s < 4u; s++) {
        uint32_t pl = read32(sp + 0x1cu + 4u * s);
        if (pl < 0x10000u || !move05_unit_live(pl)) continue;
        if (g_nef.actor == actor && g_nef.crystal.holder == pl) {
            crystal_player_late(c, pl);
        }
        if (g_move05.owner == actor) {
            bool attracting = (g_pull_frame[s].active && g_pull_frame[s].player == pl);
            move05_dust_update(c, pl, attracting, g_pull_frame[s].dx, g_pull_frame[s].dz, g_pull_frame[s].step);
        }
        g_pull_frame[s].active = false;
    }
}
