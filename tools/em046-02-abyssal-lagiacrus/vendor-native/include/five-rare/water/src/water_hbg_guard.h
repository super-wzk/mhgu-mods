/* JP285D988 admits the type4 automatic shield only with the ordinary main
 * table102A801C (water). Siege uses102A71BC and does not admit it. GU retains
 * equipment-part286538, stamina, guard angle, skills, chip and accounting. */
static void water_hbg_auto_guard_hook(Cpu *c) {
    uint32_t a=c->r[0];
    if(owned(a) && private_action(a) && water_hbg_type(a) &&
       s.swimming && !s.fault && water_lbg_active()) {
        c->r[0]=lbg.mode==LBG_IDLE || lbg.mode==LBG_SWIM;return;
    }
    original(c,MAIN+0x118af10);
}
static bool dispatch_water_hbg_guard(Cpu *c) {
    uint32_t a=s.actor;
    if(!WATER_GS_ENABLED || s.fault || u16(a+0x2506)!=32 ||
       s.area==0 || s.area>3 || (!s.swimming && !s.reaction_pending) ||
       !water_hbg_type(a))return false;
    unsigned slot=u16(a+0x250a);
    if(slot!=3 && slot!=4 && slot!=5)return false;
    put32(a+0x2500,u32(a+0x2500)&~1u);
    if(s.dispatched){c->r[0]=0;return true;}
    s.dispatched=true;
    if(!(f32(a+0x1c)>0)){c->r[0]=0;return true;}
    if(!lbg.native_guard_reaction || u8(a+5)==0 || lbg.guard_slot!=slot) {
        if(u8(a+5)!=0)return false;
        water_lbg_cancel();cancel_water_evade();s.native_item=false;s.mapped_motion=0;
        if(!release_running() || !water_lbg_bind()){s.fault=true;return false;}
        lbg.mode=LBG_ACTION;lbg.native_guard_reaction=true;lbg.guard_slot=slot;
        lbg.guard_native_motion=slot==3?5211:slot==4?5213:5212;
        lbg.logical=0;s.swimming=true;s.reaction_pending=false;
        stop_water_velocity();c->r[0]=a;c->r[1]=0;
        original(c,MAIN+(slot==3?0x2c5308:slot==4?0x2c5488:0x2c5858));
        s.running_owned=true;
        if(forced(a) || u8(a+0x1054)!=s.area || u16(a+0x2506)!=32 ||
           u16(a+0x250a)!=slot || u8(a+5)!=1) {
            water_lbg_cancel();s.swimming=false;s.reaction_pending=false;
            if(!release_running())s.fault=true;
            return true;
        }
        if(!lbg.logical && !water_lbg_play(slot==3?1261:1262,0,0,1))s.fault=true;
        *(uint8_t*)(GB+a+0x2505)=2;stop_water_velocity();c->r[0]=0;return true;
    }
    float frame=f32(a+0x500),previous=lbg.previous;
    if(!water_lbg_move(f32(a+0x1c),frame))s.fault=true;
    /* JP28CD0A8..F4: medium type4 replays1262 once at84, start104. */
    if(!s.fault && slot==4 && !lbg.guard_replayed && previous<84 && frame>=84) {
        lbg.guard_replayed=true;
        if(!water_lbg_play(1262,4,104,1))s.fault=true;
    }
    if(!s.fault && complete()) {
        /*102B6970[type4][variant] requests source drawn idle, never hold. */
        float pitch=s.pitch;int16_t target=s.target_pitch;uint32_t r=0;
        if(!release_running() || !invoke(0x28321c,a,0,0x10,0,&r))s.fault=true;
        lbg.native_guard_reaction=false;
        if(!s.fault && !enter_water_state(false))s.fault=true;
        s.pitch=pitch;s.target_pitch=target;put32(a+0xfe8,(uint16_t)(int16_t)pitch);
        if(!s.fault && (!water_lbg_bind() || !water_lbg_idle(2)))s.fault=true;
    }
    if(!s.fault) {
        water_lbg_turn(f32(a+0x1c));
        if(!water_lbg_integrate(f32(a+0x1c)))s.fault=true;
    }
    c->r[0]=0;return true;
}
