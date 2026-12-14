/* JP96 28CCBA8 GS variants0/1/2; GU guard32:3/4/5 entry bookkeeping reused.
 * Source extra scripted recoil is zero for GS. Animation root stays active.
 * Source variant2/1262 is available in the bank, but not guessed onto a GU
 * request. Damage/abnormal/cart are native owners until separately adapted. */
static bool dispatch_water_guard(Cpu *c) {
    uint32_t a=s.actor;
    if(!WATER_GS_ENABLED || s.fault || u16(a+0x2506)!=32 ||
       s.area==0 || s.area>3 || (!s.swimming && !s.reaction_pending))return false;
    unsigned slot=u16(a+0x250a);
    uint32_t equipment=read32(a+0x13c4);
    if((slot!=3 && slot!=4 && slot!=5) || !equipment || (read32(equipment+0x4d4)&255)!=0)return false;
    put32(a+0x2500,u32(a+0x2500)&~1u);
    if(s.dispatched){c->r[0]=0;return true;}
    s.dispatched=true;
    if(!(f32(a+0x1c)>0)){c->r[0]=0;return true;}
    if(!gs.native_guard_reaction || u8(a+5)==0 || gs.guard_slot!=slot) {
        /* Only phase0 can be borrowed. Joining phase1 would duplicate cost
         * or play from the wrong source time. Unknown entries stay native. */
        if(u8(a+5)!=0)return false;
        water_gs_cancel();cancel_water_evade();
        s.native_item=false;s.mapped_motion=0;
        if(!release_running() || !water_gs_bind()){s.fault=true;return false;}
        gs.mode=GS_GUARD_IMPACT;gs.native_guard_reaction=true;
        gs.guard_slot=slot;gs.guard_native_motion=slot==3?5211:slot==4?5213:5212;
        gs.logical=0;s.swimming=true;s.reaction_pending=false;
        stop_water_velocity();
        c->r[0]=a;c->r[1]=0;original(c,MAIN+(slot==3?0x2c5308:slot==4?0x2c5488:0x2c5858));
        gs.guard_owned=(u32(a+0x2510)&0x10)!=0;
        s.running_owned=true; /* native2A25A8 sets bit1; clear on handoff */
        if(forced(a) || u8(a+0x1054)!=s.area || u16(a+0x2506)!=32 ||
           u16(a+0x250a)!=slot || u8(a+5)!=1) {
            water_gs_cancel();s.swimming=false;s.reaction_pending=false;
            if(!release_running())s.fault=true;
            event("guard entry did not retain expected native action");return true;
        }
        /* GU281998 conditionally omits playback via27C664. Source28CCBA8
         * always plays its water pose; cost must not be re-run to obtain it. */
        if(!gs.logical && !water_gs_play(slot==3?1261:slot==4?1263:1262,0,0))s.fault=true;
        gs.drawn=(u8(a+0x2749)&1)!=0;gs.guard_impacts++;
        *(uint8_t*)(GB+a+0x2505)=2;
        stop_water_velocity();
        if(log_line && event_count++<160)
            log_line("[WaterGuard] native=32:%u source=5:%u motion=%u accounting=once phase=%u\n",
                slot,slot==3?9:slot==4?10:11,gs.logical,u8(a+5));
        c->r[0]=0;return true;
    }
    float frame=f32(a+0x500);
    if(!water_gs_move(f32(a+0x1c),frame,false))s.fault=true;
    if(!s.fault && complete()) {
        /* Source completion queues5:7, whose entry plays1055 blend2 and
         * immediately enters hold phase. Never replay the1054 startup. */
        float pitch=s.pitch;int16_t target=s.target_pitch;
        if(!release_running() || !water_gs_guard_clear())s.fault=true;
        gs.native_guard_reaction=false;
        if(!s.fault && !enter_water_state(false))s.fault=true;
        s.pitch=pitch;s.target_pitch=target;
        put32(a+0xfe8,(uint16_t)(int16_t)pitch);
        uint32_t r=0;
        if(slot==5) {
            /* JP96 variant2 ->28B3418(mode3,slot2), normal drawn idle.
             * It does not queue the variant0/1 guard-hold followup. */
            if(!s.fault && !water_gs_idle())s.fault=true;
        } else {
            gs.mode=GS_GUARD;gs.request=7;gs.guard_elapsed=0;
            if(!s.fault && (!invoke(0x283238,a,0,0x10,0,&r) || !water_gs_play(1055,2,0)))s.fault=true;
        }
        gs.guard_owned=(u32(a+0x2510)&0x10)!=0;
        if(!s.fault){gs.guard_recoveries++;event("water guard completed; source guard hold returned");}
    }
    c->r[0]=0;return true;
}

/* JP96 type9 uses1261/1262. Native32:3/4/5 keep their single cost entry;
 * water_gl_move applies the separate source recoil for variants1/2. */
static bool dispatch_water_gl_guard(Cpu *c) {
    uint32_t a=s.actor;
    if(!WATER_GS_ENABLED || s.fault || u16(a+0x2506)!=32 ||
       s.area==0 || s.area>3 || (!s.swimming && !s.reaction_pending))return false;
    unsigned slot=u16(a+0x250a);
    uint32_t equipment=read32(a+0x13c4);
    if((slot!=3 && slot!=4 && slot!=5) || !equipment || (read32(equipment+0x4d4)&255)!=9)return false;
    put32(a+0x2500,u32(a+0x2500)&~1u);
    if(s.dispatched){c->r[0]=0;return true;}
    s.dispatched=true;
    if(!(f32(a+0x1c)>0)){c->r[0]=0;return true;}
    if(!gl.native_guard_reaction || u8(a+5)==0 || gl.guard_slot!=slot) {
        /* Only phase0 can be borrowed. Joining phase1 would duplicate cost
         * or play from the wrong source time. Unknown entries stay native. */
        if(u8(a+5)!=0)return false;
        water_gl_cancel();cancel_water_evade();
        s.native_item=false;s.mapped_motion=0;
        if(!release_running() || !water_gl_bind()){s.fault=true;return false;}
        gl.mode=GL_GUARD_IMPACT;gl.native_guard_reaction=true;
        gl.guard_slot=slot;gl.guard_native_motion=slot==3?5211:slot==4?5213:5212;
        gl.guard_replays=0;
        gl.logical=0;s.swimming=true;s.reaction_pending=false;
        stop_water_velocity();
        c->r[0]=a;c->r[1]=0;original(c,MAIN+(slot==3?0x2c5308:slot==4?0x2c5488:0x2c5858));
        gl.guard_owned=(u32(a+0x2510)&0x10)!=0;
        s.running_owned=true; /* native2A25A8 sets bit1; clear on handoff */
        if(forced(a) || u8(a+0x1054)!=s.area || u16(a+0x2506)!=32 ||
           u16(a+0x250a)!=slot || u8(a+5)!=1) {
            water_gl_cancel();s.swimming=false;s.reaction_pending=false;
            if(!release_running())s.fault=true;
            event("guard entry did not retain expected native action");return true;
        }
        /* GU281998 conditionally omits playback via27C664. Source28CCBA8
         * always plays its water pose; cost must not be re-run to obtain it. */
        if(!gl.logical && !water_gl_play(slot==3?1261:1262,0,0))s.fault=true;
        gl.drawn=(u8(a+0x2749)&1)!=0;
        *(uint8_t*)(GB+a+0x2505)=2;
        stop_water_velocity();
        if(log_line && event_count++<160)
            log_line("[WaterGuard] native=32:%u source=5:%u motion=%u accounting=once phase=%u\n",
                slot,slot==3?9:slot==4?10:11,gl.logical,u8(a+5));
        c->r[0]=0;return true;
    }
    float frame=f32(a+0x500);
    float previous=gl.previous;
    if(!water_gl_move(f32(a+0x1c),frame,false))s.fault=true;
    /* JP28CCFCC..28CD06C uses mode0 crossings, not level tests.
     * Each replay changes the frame read by the following gate. */
    if(!s.fault && slot==4) {
        if(!(gl.guard_replays&1) && previous<34 && frame>=34) {
            gl.guard_replays|=1;
            if(!water_gl_play(1262,8,50))s.fault=true;
            previous=gl.previous;frame=f32(a+0x500);
        }
        if(!(gl.guard_replays&2) && previous<60 && frame>=60) {
            gl.guard_replays|=2;
            if(!water_gl_play(1262,8,84))s.fault=true;
        }
    }
    if(!s.fault && complete()) {
        /* Source completion queues5:7, whose entry plays1055 blend2 and
         * immediately enters hold phase. Never replay the1054 startup. */
        float pitch=s.pitch;int16_t target=s.target_pitch;
        if(!release_running() || !water_gl_guard_clear())s.fault=true;
        gl.native_guard_reaction=false;
        if(!s.fault && !enter_water_state(false))s.fault=true;
        s.pitch=pitch;s.target_pitch=target;
        put32(a+0xfe8,(uint16_t)(int16_t)pitch);
        if(!s.fault && !(slot==5?water_gl_idle():water_gl_guard(true)))s.fault=true;
        gl.guard_owned=(u32(a+0x2510)&0x10)!=0;
        if(!s.fault){event("water guard completed; source guard hold returned");}
    }
    if(!s.fault) {
        float tick=f32(a+0x1c);
        water_gl_turn(tick);
        if(!water_gl_integrate(tick))s.fault=true;
    }
    c->r[0]=0;return true;
}
