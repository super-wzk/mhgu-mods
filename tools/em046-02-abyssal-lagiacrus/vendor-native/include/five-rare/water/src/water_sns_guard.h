/* JP96 type1 guard variants; GU guard bookkeeping executes once. */
static bool dispatch_water_sns_guard(Cpu *c) {
    uint32_t a=s.actor;
    if(!WATER_GS_ENABLED || s.fault || u16(a+0x2506)!=32 ||
       s.area==0 || s.area>3 || (!s.swimming && !s.reaction_pending))return false;
    unsigned slot=u16(a+0x250a);
    uint32_t equipment=read32(a+0x13c4);
    if((slot!=3 && slot!=4 && slot!=5) || !equipment || (read32(equipment+0x4d4)&255)!=1)return false;
    put32(a+0x2500,u32(a+0x2500)&~1u);
    if(s.dispatched){c->r[0]=0;return true;}
    s.dispatched=true;
    if(!(f32(a+0x1c)>0)){c->r[0]=0;return true;}
    if(!sns.native_guard_reaction || u8(a+5)==0 || sns.guard_slot!=slot) {
        /* Only phase0 can be borrowed. Joining phase1 would duplicate cost
         * or play from the wrong source time. Unknown entries stay native. */
        if(u8(a+5)!=0)return false;
        water_sns_cancel();cancel_water_evade();
        s.native_item=false;s.mapped_motion=0;
        if(!release_running() || !water_sns_bind()){s.fault=true;return false;}
        sns.mode=SNS_GUARD;sns.request=slot==3?9:slot==4?10:11;sns.table=0;sns.native_guard_reaction=true;
        sns.guard_slot=slot;sns.guard_native_motion=slot==3?5211:slot==4?5213:5212;
        sns.logical=0;s.swimming=true;s.reaction_pending=false;
        stop_water_velocity();
        c->r[0]=a;c->r[1]=0;original(c,MAIN+(slot==3?0x2c5308:slot==4?0x2c5488:0x2c5858));
        sns.guard_owned=(u32(a+0x2510)&0x10)!=0;
        s.running_owned=true; /* native2A25A8 sets bit1; clear on handoff */
        if(forced(a) || u8(a+0x1054)!=s.area || u16(a+0x2506)!=32 ||
           u16(a+0x250a)!=slot || u8(a+5)!=1) {
            water_sns_cancel();s.swimming=false;s.reaction_pending=false;
            if(!release_running())s.fault=true;
            event("guard entry did not retain expected native action");return true;
        }
        /* GU281998 conditionally omits playback via27C664. Source28CCBA8
         * always plays its water pose; cost must not be re-run to obtain it. */
        if(!sns.logical && !water_sns_play(slot==3?1261:slot==4?1263:1262,0,0))s.fault=true;
        sns.drawn=(u8(a+0x2749)&1)!=0;
        *(uint8_t*)(GB+a+0x2505)=2;
        stop_water_velocity();
        if(log_line && event_count++<160)
            log_line("[WaterGuard] native=32:%u source=5:%u motion=%u accounting=once phase=%u\n",
                slot,slot==3?9:slot==4?10:11,sns.logical,u8(a+5));
        c->r[0]=0;return true;
    }
    float frame=f32(a+0x500);
    if(!water_sns_move(f32(a+0x1c),frame,false))s.fault=true;
    if(!s.fault && complete()) {
        /* Type1 variant0 returns5:7; variants1/2 return drawn idle. */
        float pitch=s.pitch;int16_t target=s.target_pitch;
        if(!release_running() || !water_sns_guard_clear())s.fault=true;
        sns.native_guard_reaction=false;
        if(!s.fault && !enter_water_state(false))s.fault=true;
        s.pitch=pitch;s.target_pitch=target;
        put32(a+0xfe8,(uint16_t)(int16_t)pitch);
        if(slot!=3) {
            /* JP96 type1 variants1/2: mode3,slot4 drawn return. */
            if(!s.fault && !water_sns_idle())s.fault=true;
        } else {
            if(!s.fault && !water_sns_guard(7))s.fault=true;
        }
        sns.guard_owned=(u32(a+0x2510)&0x10)!=0;
        if(!s.fault){event("water guard completed; source guard hold returned");}
    }
    c->r[0]=0;return true;
}

