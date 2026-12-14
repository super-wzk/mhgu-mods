/* Shared JP28CCBA8 type3/type9 recovery, native accounting exactly once. */
static bool dispatch_water_lance_guard(Cpu *c) {
    uint32_t a=s.actor;
    if(!WATER_GS_ENABLED || s.fault || u16(a+0x2506)!=32 ||
       s.area==0 || s.area>3 || (!s.swimming && !s.reaction_pending))return false;
    unsigned slot=u16(a+0x250a);
    uint32_t equipment=read32(a+0x13c4);
    if((slot!=3 && slot!=4 && slot!=5) || !equipment || (read32(equipment+0x4d4)&255)!=3)return false;
    put32(a+0x2500,u32(a+0x2500)&~1u);
    if(s.dispatched){c->r[0]=0;return true;}
    s.dispatched=true;
    if(!(f32(a+0x1c)>0)){c->r[0]=0;return true;}
    if(!lance.native_guard_reaction || u8(a+5)==0 || lance.guard_slot!=slot) {
        /* Only phase0 can be borrowed. Joining phase1 would duplicate cost
         * or play from the wrong source time. Unknown entries stay native. */
        if(u8(a+5)!=0)return false;
        bool counter=lance.mode==LANCE_ACTION && lance.request==62 && slot!=5;
        unsigned magnitude=lance.stick.magnitude;
        water_lance_cancel();cancel_water_evade();
        s.native_item=false;s.mapped_motion=0;
        if(!release_running() || !water_lance_bind()){s.fault=true;return false;}
        lance.mode=LANCE_GUARD_IMPACT;lance.native_guard_reaction=true;
        lance.guard_slot=slot;lance.guard_native_motion=slot==3?5211:slot==4?5213:5212;
        lance.guard_replays=0;
        lance.logical=0;s.swimming=true;s.reaction_pending=false;
        stop_water_velocity();
        c->r[0]=a;c->r[1]=0;original(c,MAIN+(slot==3?0x2c5308:slot==4?0x2c5488:0x2c5858));
        lance.guard_owned=(u32(a+0x2510)&0x10)!=0;
        s.running_owned=true; /* native2A25A8 sets bit1; clear on handoff */
        if(forced(a) || u8(a+0x1054)!=s.area || u16(a+0x2506)!=32 ||
           u16(a+0x250a)!=slot || u8(a+5)!=1) {
            water_lance_cancel();s.swimming=false;s.reaction_pending=false;
            if(!release_running())s.fault=true;
            event("guard entry did not retain expected native action");return true;
        }
        /* GU281998 conditionally omits playback via27C664. Source28CCBA8
         * always plays its water pose; cost must not be re-run to obtain it. */
        if(!lance.logical && !water_lance_play(slot==3?1261:1262,0,0))s.fault=true;
        lance.drawn=(u8(a+0x2749)&1)!=0;
        if(counter) {
            /* JP2897238/28973E8: small64/70, medium71/65; large
             * recovery has no counter. Original native entry already paid. */
            lance.native_guard_reaction=false; /* private counter owns the next update */
            if(!release_running() || !water_lance_guard_clear() || !enter_water_state(false) ||
               !water_lance_request(slot==3?(magnitude>=25000?70:64):(magnitude>=25000?65:71)))s.fault=true;
            c->r[0]=0;return true;
        }
        *(uint8_t*)(GB+a+0x2505)=2;
        stop_water_velocity();
        if(log_line && event_count++<160)
            log_line("[WaterGuard] native=32:%u source=5:%u motion=%u accounting=once phase=%u\n",
                slot,slot==3?9:slot==4?10:11,lance.logical,u8(a+5));
        c->r[0]=0;return true;
    }
    float frame=f32(a+0x500);
    float previous=lance.previous;
    if(!water_lance_move(f32(a+0x1c),frame))s.fault=true;
    /* JP28CCFCC..28CD06C uses mode0 crossings, not level tests.
     * Each replay changes the frame read by the following gate. */
    if(!s.fault && slot==4) {
        if(!(lance.guard_replays&1) && previous<34 && frame>=34) {
            lance.guard_replays|=1;
            if(!water_lance_play(1262,8,50))s.fault=true;
            previous=lance.previous;frame=f32(a+0x500);
        }
        if(!(lance.guard_replays&2) && previous<60 && frame>=60) {
            lance.guard_replays|=2;
            if(!water_lance_play(1262,8,84))s.fault=true;
        }
    }
    if(!s.fault && complete()) {
        /* Source completion queues5:7, whose entry plays1055 blend2 and
         * immediately enters hold phase. Never replay the1054 startup. */
        float pitch=s.pitch;int16_t target=s.target_pitch;
        if(!release_running() || !water_lance_guard_clear())s.fault=true;
        lance.native_guard_reaction=false;
        if(!s.fault && !enter_water_state(false))s.fault=true;
        s.pitch=pitch;s.target_pitch=target;
        put32(a+0xfe8,(uint16_t)(int16_t)pitch);
        if(!s.fault && !water_lance_guard(true))s.fault=true;
        lance.guard_owned=(u32(a+0x2510)&0x10)!=0;
        if(!s.fault){event("water guard completed; source guard hold returned");}
    }
    if(!s.fault) {
        float tick=f32(a+0x1c);
        water_lance_turn(tick);
        if(!water_lance_integrate(tick))s.fault=true;
    }
    c->r[0]=0;return true;
}
