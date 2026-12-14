/* GS development adapter. Existing game-thread callback, native banks, input,
 * movement, equipment and attack constructor. No interpreter or frame logs.
 * Source ordinary/directional evades, their recovery and native recoil.
 * Source guard/special/side blow/strong charge reuse native combat machinery. */
#include "../build/weapon-phase3/chain-development/water_gs_basic_recipes.development.h"
#include "../build/weapon-phase3/motion-development-r24/water_weapon_roots.development.h"
#include "../build/weapon-phase3/motion-development-a031/water_gs_native_data.development.h"
#include "../build/gs-entry-development/water_gs_guard_kick.development.h"
#ifndef WATER_GS_ENABLED
#define WATER_GS_ENABLED 0
#endif
static void water_gs_clear_contact(void) {
    /* 168984 sets contact+5=1. Only this adapter's primary blade is owned. */
    unsigned offset=gs.contact_slot*0xb8;
    if(gs.contact_owned && u16(s.actor+0x3054+offset)==gs.contact_serial)
        *(uint8_t*)(GB+s.actor+0x3025+offset)=0;
    if(gs.contact_owned)water_net_event(WATER_NET_CLEAR,0,0);
    gs.contact_owned=false;
}
static bool water_gs_rate(bool hold) {
    uint32_t r=0,args[]={s.actor};
    if(hold && !gs.rate_owned){
        /* 53A454/+638 is channel1 blend weight, often legitimately zero.
         * 9546F0..F8 installs playback s2 at channel0 +50C. */
        gs.rate_before=f32(s.actor+0x50c);
        if(!isfinite(gs.rate_before) || gs.rate_before<=0)return false;
        gs.rate_owned=true;
    }
    if(!hold && !gs.rate_owned)return true;
    /* JP96 288DE50 writes 0.5 to record+608, not a stopped clock.
     * 53A0F8 is GU's channel0 playback setter. Entity/input/camera tick stays live. */
    float fp[]={hold?gs.rate_before*.5f:gs.rate_before};
    if(!call(MAIN+0x53a0f8,args,1,fp,1,&r))return false;
    gs.rate_owned=hold;return true;
}
static void water_gs_charge_fx_stop(bool immediate) {
    uint32_t unit=gs.charge_fx_unit,handle=gs.charge_fx_handle;
    if(handle)water_net_event(WATER_NET_GS_FX_STOP,immediate,0);
    gs.charge_fx_unit=0;gs.charge_fx_handle=0;
    if(!unit || !handle || read32(s.actor+0x2634)!=unit)return;
    uint32_t slots=read32(unit+0x15a8),r=0;
    /* Native reactions may have replaced slot0 already. Never stop their
     * effect, and never retain or manually free the native particle object. */
    /* Native stop mode0 sends event7 for the normal ending; mode1 ends
     * immediately on interruption/handoff. Both release the unit slot. */
    if(slots && read32(slots)==handle && invoke(0x282780,s.actor,0,immediate?1:0,0,&r))
        gs.charge_fx_stops++;
}
static void water_gs_charge_fx(unsigned level) {
    if(!water_gs_active() || !owned(s.actor) || forced(s.actor))return;
    if(level>3 || gs.charge_fx_disabled)return;
    if(gs.charge_fx_started && level<=gs.charge_fx_peak)return;
    uint32_t unit=read32(s.actor+0x2634),slots=unit?read32(unit+0x15a8):0;
    uint32_t existing=slots?read32(slots):0,r=0;
    if(!unit || !slots || (existing &&
       (unit!=gs.charge_fx_unit || existing!=gs.charge_fx_handle))) {
        gs.charge_fx_disabled=true;gs.charge_fx_failures++;return;
    }
    /* GU1167E60 -> 28272C(actor, slot0, level, actor+2550, restart1).
     * Native PEL code-post selectors0..3 select cm001_500 ids500..503;
     * the matching native PTS includes start/end sound requests. Emit the
     * existing proof, not a separate guessed sound or custom particle loop.
     * 3U288B364 emits on an increase; overcharge3->2 does not replay level2. */
    uint32_t args[]={s.actor,0,level,s.actor+0x2550,1};
    if(!call(MAIN+0x28272c,args,5,NULL,0,&r) || !r) {
        gs.charge_fx_disabled=true;gs.charge_fx_failures++;return;
    }
    gs.charge_fx_unit=unit;gs.charge_fx_handle=r;
    water_net_event(WATER_NET_GS_FX,(int)level,0);
    gs.charge_fx_started=true;gs.charge_fx_peak=level;gs.charge_fx_posts++;
    if(log_line && event_count++<160)
        log_line("[WaterWeapon] charge-feedback level=%u source_elapsed=%.1f native_proof=%08x (GU visual+PTS sound)\n",
            level,gs.charge.elapsed,r);
}
static void water_gs_charge_fx_policy_hook(Cpu *c) {
    if(water_net_charge_policy(c))return;
    /* 44C8F4 calls weapon virtual160 (453478). For selectors0..3 the
     * native GS predicate1168744 only recognizes old group16 action IDs;
     * private80E0 fails that list, so a successfully posted proof is killed
     * before it can render. Supply continuation only for our exact object,
     * selector, slot and handle while the water charge actually owns input. */
    if(s.actor_valid && (gs.mode==GS_CHARGE || gs.mode==GS_STRONG_CHARGE) && owned(s.actor) && !forced(s.actor) &&
       gs.charge_fx_handle && c->r[0]==gs.charge_fx_unit &&
       read32(s.actor+0x2634)==gs.charge_fx_unit && c->r[1]==gs.charge_fx_peak &&
       c->r[2]==0 && c->r[3]==gs.charge_fx_handle) {
        uint32_t slots=read32(gs.charge_fx_unit+0x15a8);
        if(slots && read32(slots)==gs.charge_fx_handle){gs.charge_fx_continues++;c->r[0]=0;return;}
    }
    original(c,MAIN+0x453478);
}
static bool water_gs_guard_clear(void) {
    if(!gs.guard_owned)return true;
    uint32_t r=0;gs.guard_owned=false;
    /* GU's paired flag helper; do not clear running, damage or other flags. */
    return invoke(0x28321c,s.actor,0,0x10,0,&r);
}
static void water_gs_cancel(void) {
    if(water_gs_active())gs.interrupts++;
    if(gs.mode==GS_EVADE || gs.mode==GS_EVADE_RECOVERY)water_evade_window_cancel();
    water_gs_clear_contact();
    water_gs_charge_fx_stop(true);
    if(!water_gs_guard_clear())s.fault=true;
    gs.native_guard_reaction=false;
    if(!water_gs_rate(false))s.fault=true;
    gs.mode=GS_OFF;gs.logical=0;gs.row_override=false;
    gs.chord=(WaterAttackChord){0};
    /* Native reactions may have drawn/sheathed meanwhile; the equipment
     * virtual's actual bit, not the old water action, is authoritative. */
    gs.drawn=(u8(s.actor+0x2749)&1)!=0;
}
static bool water_gs_equipment(bool draw) {
    uint32_t entry=read32(u32(s.actor)+0x46c),r=0,args[]={s.actor,draw};
    if(!entry || !call(entry,args,2,NULL,0,&r))return false;
    gs.drawn=draw;return true;
}
static bool water_gs_bind(void) {
    uint32_t r=0,a=s.actor;
    /* Usual redraw: one pointer check. Loading and validation are done before
     * input activation when possible, never 27 guest calls on every draw. */
    if(gs_resource && gs_validated_resource==gs_resource && gs.bank>=8 && gs.bank<16 &&
       u32(a+0xf04+gs.bank*4)==gs_resource)return true;
    LARGE_INTEGER begun,end,freq;QueryPerformanceCounter(&begun);
    bool loaded=false,validated=false;
    if(!gs_resource) {
        uint32_t manager=read32(MAIN+0x2126a64);
        uint32_t load=manager?read32(read32(manager)+0x30):0;
        uint32_t args[]={manager,MAIN+0x2125210,scratch+256,1};
        if(!load || !call(load,args,4,NULL,0,&gs_resource) || !gs_resource)return false;
        if(!(read32(gs_resource+0x50)&1)) {
            invoke(0x887660,gs_resource,0,0,0,&r);gs_resource=0;return false;
        }
        loaded=true;
    }
    if(gs_validated_resource!=gs_resource) {
        for(unsigned clip=0;clip<43;clip++)
            if(!invoke(0xb49e54,gs_resource,clip,0,0,&r) || !r)return false;
        gs_validated_resource=gs_resource;validated=true;
    }
    unsigned available=0;
    for(unsigned bank=16;bank-->8;) {
        uint32_t value=u32(a+0xf04+bank*4);
        if(value==gs_resource){gs.bank=bank;return true;}
        if(!value && !available)available=bank;
    }
    if(!available || !invoke(0x957400,a,gs_resource,available,0,&r) ||
       u32(a+0xf04+available*4)!=gs_resource)return false;
    gs.bank=available;
    QueryPerformanceCounter(&end);QueryPerformanceFrequency(&freq);
    if(log_line && event_count++<160)
        log_line("[WaterWeapon] bank-ready bank=%u load=%u validate=%u cost_ms=%.3f\n",
            gs.bank,loaded,validated,(end.QuadPart-begun.QuadPart)*1000.0/freq.QuadPart);
    return true;
}
static void water_gs_prewarm(void) {
    if(!WATER_GS_ENABLED || !s.actor_valid || !scratch)return;
    uint32_t equipment=read32(s.actor+0x13c4);
    if(!equipment || (read32(equipment+0x4d4)&255)!=0)return;
    /* Resource-only preparation in the existing quest callback. Not-ready
     * resources can retry at entry/draw; swimming must not fault on preload. */
    (void)water_gs_bind();
}
static unsigned water_gs_clip(unsigned logical) {
    switch(logical) {
        case 1050:return 0;case 1053:return 1;case 1151:return 2;case 1152:return 3;
        case 1160:return 4;case 1161:return 5;case 1163:return 6;case 1165:return 7;
        case 1173:return 8;case 1174:return 9;case 1051:return 10;case 1052:return 11;
        case 1057:return 12;case 121:return 13;case 1150:return 14;case 1155:return 15;
        case 1166:return 16;case 1062:return 17;case 1271:return 18;
        case 1060:return 19;case 1061:return 20;case 1064:return 21;
        case 1065:return 22;case 1066:return 23;case 1067:return 24;
        case 1068:return 25;case 1069:return 26;
        case 1054:return 27;case 1055:return 28;case 1056:return 29;
        case 1162:return 30;case 1164:return 31;case 1168:return 32;
        case 1169:return 33;case 1170:return 34;case 1171:return 35;
        case 1172:return 36;case 1261:return 37;case 1262:return 38;
        case 1263:return 39;case 1167:return 40;case 1154:return 41;case 1156:return 42;default:return ~0u;
    }
}
static bool water_gs_play(unsigned logical,float blend,float start) {
    unsigned clip=water_gs_clip(logical);uint32_t r=0;
    if(clip==~0u || !water_gs_rate(false))return false;
    uint32_t args[]={s.actor,0,gs.bank*1000+clip,0};float fp[]={blend,start,1};
    LARGE_INTEGER begun,end,freq;QueryPerformanceCounter(&begun);
    if(!call(MAIN+0x53a06c,args,4,fp,3,&r) || !r ||
       u16(s.actor+0x4b4)!=gs.bank*256+clip)return false;
    QueryPerformanceCounter(&end);QueryPerformanceFrequency(&freq);
    gs.logical=logical;gs.clip=clip;gs.previous=start;s.plays++;
    if(log_line && event_count++<160)
        log_line("[WaterWeapon] play request=%u motion=%u bank=%u clip=%u start=%.1f blend=%.1f area=%u drawn=%u\n",
            gs.request,logical,gs.bank,clip,start,blend,s.area,gs.drawn);
    if(log_line && clip>=10 && clip<=13 && event_count++<160)
        log_line("[WaterWeapon] equipment-transition motion=%u native_play_ms=%.3f\n",
            logical,(end.QuadPart-begun.QuadPart)*1000.0/freq.QuadPart);
    return true; /* Explicit request may replay same clip; stable idle may not. */
}
static bool water_gs_submit(int source_index) {
    unsigned source_row=(unsigned)(source_index<0?-source_index:source_index);
    const WaterGsAttack *row=NULL;
    for(unsigned i=0;i<sizeof water_gs_attacks/sizeof water_gs_attacks[0];i++)
        if(water_gs_attacks[i].source_row==source_row)row=&water_gs_attacks[i];
    if(source_row==25)row=&water_gs_guard_kick_attack;
    uint32_t native=0,r=0;
    if(!row || !u32(s.actor+0x319c) ||
       !invoke(0x2a8a88,s.actor,row->template,0,0,&native) || !span(native,56))return false;
    /* A scoped copy, not a write into the equipped/shared resource. */
    memcpy((void*)(GB+scratch+320),(void*)(GB+native),56);
    *(int16_t*)(GB+scratch+320)=(int16_t)row->delay;
    *(int16_t*)(GB+scratch+322)=(int16_t)row->duration;
    *(uint16_t*)(GB+scratch+324)=(uint16_t)row->power;
    gs.row_template=row->template;gs.row_override=true;
    /* 2889EE4: negative row forces flag10 (draw attack). GU2B7240
     * obtains that same flag through2A263C's2749 bit8. Scope it to
     * submission; keep both native damage setup and weapon callback. */
    unsigned draw_flag=u8(s.actor+0x2749)&8;
    if(source_index<0)*(uint8_t*)(GB+s.actor+0x2749)|=8;
    bool ok=invoke(0x2b7240,s.actor,row->contact,row->template,0,&r);
    if(source_index<0)*(uint8_t*)(GB+s.actor+0x2749)=
        (uint8_t)((u8(s.actor+0x2749)&~8u)|draw_flag);
    gs.row_override=false;
    if(ok){
        gs.contact_slot=row->contact;unsigned offset=row->contact*0xb8;
        water_net_event(WATER_NET_GS_HIT,source_index,0);
        gs.contact_owned=true;gs.contact_serial=u16(s.actor+0x3054+offset);gs.attacks++;
        /* This newly submitted blade has no feedback yet. Do not inherit a
         * previous strike's grade; collision publishes the new result. */
        *(uint8_t*)(GB+s.actor+0x3026+offset)=0xff;
    }
    return ok;
}
static void water_gs_row_hook(Cpu *c) {
    if(lbg.melee_row_override && c->r[0]==s.actor && c->r[1]==1 &&
       owned(s.actor) && !forced(s.actor) && u8(s.actor+0x1054)==s.area) {
        c->r[0]=scratch+448;return;
    }
    if(water_hm_wave_row(c))return;
    if(bow.row_override && c->r[0]==s.actor && c->r[1]==0 && owned(s.actor) &&
       !forced(s.actor) && u8(s.actor+0x1054)==s.area && water_bow_type(s.actor)) {
        c->r[0]=scratch+448;return;
    }
    if(hm.row_override && c->r[0]==s.actor && c->r[1]==hm.row_template && water_hm_scope(s.actor)){c->r[0]=scratch+448;return;}
    if(sa_shell_row_owner && c->r[0]==sa_shell_row_owner && c->r[1]==0){c->r[0]=scratch+448;return;}
    if(sa.row_override && c->r[0]==s.actor && c->r[1]==sa.row_template &&
       water_sa_scope(s.actor)){c->r[0]=scratch+448;return;}
    if(lance.row_override && c->r[0]==s.actor && c->r[1]==lance.row_template &&
       water_lance_scope(s.actor)){c->r[0]=scratch+448;return;}
    if(water_gl_row(c))return;
    if(sns.row_override && c->r[0]==s.actor && c->r[1]==sns.row_template && owned(s.actor) &&
       !forced(s.actor) && u8(s.actor+0x1054)==s.area){c->r[0]=scratch+448;return;}
    if(hh.row_override && c->r[0]==s.actor && c->r[1]==0) {c->r[0]=scratch+448;return;}
    if(db.row_override && c->r[0]==s.actor && c->r[1]==0) {c->r[0]=scratch+448;return;}
    if(ls.row_override && c->r[0]==s.actor && c->r[1]==ls.row_template && owned(s.actor) &&
       !forced(s.actor) && u8(s.actor+0x1054)==s.area) {c->r[0]=scratch+448;return;}
    if(gs.row_override && c->r[0]==s.actor && c->r[1]==gs.row_template && owned(s.actor) &&
       !forced(s.actor) && u8(s.actor+0x1054)==s.area) {
        c->r[0]=scratch+320;return;
    }
    original(c,MAIN+0x2a8a88);
}
static bool water_gs_idle(void) {
    if(!water_gs_guard_clear())return false;
    water_gs_clear_contact();gs.mode=GS_IDLE;gs.returns++;
    return water_gs_play(1050,4,0);
}
static bool water_gs_evade(unsigned request) {
    unsigned logical;
    switch(request) {
        case 23:logical=1064;break;case 24:logical=1066;break;
        case 25:logical=1061;break;case 26:logical=1060;break;
        case 27:logical=1062;break;case 100:logical=1068;break;
        case 101:logical=1069;break;default:return false;
    }
    water_gs_clear_contact();stop_water_velocity();gs.chord=(WaterAttackChord){0};
    gs.mode=GS_EVADE;gs.request=request;gs.starts++;gs.evade_starts++;
    if(request!=27) {
        /* 28B7C48 captures the current orientation. Do not turn a side step
         * toward a new camera target while its source root is applied. */
        s.target_yaw=u16(s.actor+0xfec);s.target_pitch=(int16_t)s.pitch;
    }
    return water_gs_play(logical,request>=100?2:4,0) && water_evade_window_begin();
}
static bool water_gs_feedback(bool *recoiled) {
    *recoiled=false;
    uint32_t a=s.actor,grade=255;
    if(!gs.contact_owned || !u8(a+0x3025) ||
       u16(a+0x3054)!=gs.contact_serial || u8(a+0x3026)==255)return true;
    /* GU consumes its own contact grade, skills and equipment exemptions.
     * Source successor row0 requests53 at grade0/1, from source frame4.
     * No damage callback hook, per-frame VM or duplicate hit computation. */
    if(f32(a+0x500)<4)return true;
    if(!invoke(0x2a87a8,a,0,0,0,&grade))return false;
    if(grade>=2)return true;
    water_gs_clear_contact();gs.mode=GS_RECOIL;gs.request=53;
    gs.starts++;gs.recoils++;gs.chord=(WaterAttackChord){0};*recoiled=true;
    return water_gs_play(1271,0,0);
}
static bool water_gs_charge_init(bool strong) {
    /* GU11681DC's equipment queries; source288B160 supplies water timing.
     * Composite skills retaining Focus must work just like native GU. */
    static const unsigned focus_skills[]={0x98,0x10a,0x11c,0x125};
    uint32_t result=0;bool focus=false,slow=false;
    for(unsigned i=0;i<sizeof focus_skills/sizeof focus_skills[0] && !focus;i++) {
        if(!invoke(0x2864c4,s.actor,focus_skills[i],0,0,&result))return false;
        focus=result!=0;
    }
    if(!focus) {
        if(!invoke(0x2864c4,s.actor,0x99,0,0,&result))return false;
        slow=result==1;
    }
    gs.charge=(WaterGsCharge){.remaining=(float)water_gs_charge_time(90,focus,slow)};
    gs.charge_levels=water_gs_charge_levels(strong,focus,slow);
    return true;
}
static bool water_gs_request(unsigned request) {
    if(!water_gs_guard_clear())return false;
    water_gs_charge_fx_stop(true);
    water_gs_clear_contact();stop_water_velocity();gs.request=request;gs.starts++;
    gs.recipe=NULL;gs.chain=(WaterWeaponChain){0};
    if(request==2) {
        gs.mode=GS_DRAW;
        return water_gs_equipment(true) && water_gs_play(1051,4,0);
    }
    if(request==44) {
        gs.mode=GS_MOVING_DRAW;
        return water_gs_equipment(true) && water_gs_play(1167,4,0);
    }
    if(request==58) {
        /* JP288DCE8 inherits the running1167; no replay at the held branch. */
        gs.mode=GS_CHARGE_START;if(!water_gs_charge_init(false))return false;
        gs.charge_fx_started=false;gs.charge_fx_disabled=false;gs.charge_fx_peak=0;
        return true;
    }
    if(request==46 || request==83) {
        gs.mode=GS_SHEATHE;
        return water_gs_equipment(false) && water_gs_play(request==46?1052:1057,4,0);
    }
    if(request==55 || request==59 || request==56 || request==57 || request==62) {
        gs.mode=request==62?GS_STRONG_CHARGE:request==55?GS_CHARGE:GS_CHARGE_START;
        if(!water_gs_charge_init(request==62))return false;
        gs.charge_fx_started=false;gs.charge_fx_disabled=false;gs.charge_fx_peak=0;
        if(request==62)gs.strong_starts++;
        unsigned logical=request==59?1155:request==56?1164:request==57?1162:request==62?1170:1150;
        return water_gs_play(logical,request==59?2:4,0);
    }
    if(request==45) {
        gs.mode=GS_SPECIAL;
        return water_gs_play(1168,4,0) && water_gs_submit(13);
    }
    if(request==69) {
        /* JP288D904/97C: guard kick has a separate prefix and contact. */
        gs.mode=GS_GUARD_KICK_START;
        return water_gs_play(1156,0,0);
    }
    if(request==61 || request==64) {
        gs.mode=request==64?GS_SIDE_START:GS_SIDE;
        return water_gs_play(request==64?1171:1169,4,0) &&
            (request==64 || water_gs_submit(24));
    }
    for(unsigned i=0;i<sizeof water_gs_basic_recipes/sizeof water_gs_basic_recipes[0];i++)
        if(water_gs_basic_recipes[i].source_request==request)gs.recipe=&water_gs_basic_recipes[i];
    if(!gs.recipe)return false;
    gs.mode=GS_CHAIN;
    return true;
}
static bool water_gs_guard_begin(void) {
    water_gs_clear_contact();stop_water_velocity();
    gs.mode=GS_GUARD_START;gs.request=6;gs.guard_elapsed=0;gs.guard_starts++;
    /* Original GU guard setup2C50E8..F4; damage query2F2E7C..8C reads this
     * flag via282F58. Actual impact/stamina/sharpness stays with GU. */
    uint32_t r=0;
    if(!(u32(s.actor+0x2510)&0x10)) {
        if(!invoke(0x283238,s.actor,0,0x10,0,&r))return false;
        gs.guard_owned=true;
    }
    return water_gs_play(1054,2,0);
}
static bool water_gs_sheath_handoff(bool moving) {
    /* Already underwater: keep pitch, heading and current native action.
     * Re-entering water here zeroed the pitch and forced an idle first frame. */
    gs.mode=GS_OFF;gs.logical=0;gs.chord=(WaterAttackChord){0};
    s.clip=~0u;s.stop_delay=moving?20:0;
    return play(moving?9:0,4);
}
static void water_gs_root_sample(WaterWeaponRoot root,float frame,float out[3]) {
    float t=fminf(fmaxf(frame*2,0),(float)root.count-1);
    unsigned i=(unsigned)t,j=i+1<root.count?i+1:i;
    for(unsigned k=0;k<3;k++)out[k]=root.xyz[i][k]+(root.xyz[j][k]-root.xyz[i][k])*(t-i);
}
static bool water_gs_move(float tick,float current,bool moving) {
    WaterWeaponRoot root=gs.clip==42?water_gs_guard_kick_root():water_weapon_root(gs.clip);
    float before[3]={0},after[3]={0};
    if(!root.count || !isfinite(current) || !isfinite(gs.previous))return false;
    water_gs_root_sample(root,gs.previous,before);water_gs_root_sample(root,current,after);
    float local[3];
    for(unsigned i=0;i<3;i++) {
        local[i]=after[i]-before[i];
        if(current<gs.previous)local[i]+=root.xyz[root.count-1][i]-root.xyz[0][i];
    }
    if(moving)local[2]+=3*tick*.5f; /* source drawn swimming additive branch */
    float yaw=u16(s.actor+0xfec)*(2*PI/65536),pitch=s.pitch*(2*PI/65536);
    float x=local[0],y=local[1]*cosf(pitch)-local[2]*sinf(pitch);
    float z=local[1]*sinf(pitch)+local[2]*cosf(pitch),dt=tick*.5f;
    stop_water_velocity();
    putf(s.actor+0x1010,(x*cosf(yaw)+z*sinf(yaw))/dt);
    putf(s.actor+0x1014,y/dt);putf(s.actor+0x1018,(z*cosf(yaw)-x*sinf(yaw))/dt);
    gs.previous=current;
    uint32_t r=0,args[]={s.actor};float fp[]={dt};
    return call(MAIN+0x280428,args,1,fp,1,&r);
}
static bool water_gs_tick(float tick) {
    if(!WATER_GS_ENABLED)return false;
    uint32_t a=s.actor,equipment=read32(a+0x13c4),r=0;
    if(!equipment || (read32(equipment+0x4d4)&255)!=0) {
        if(water_gs_active())water_gs_cancel();
        return false; /* GS only; never retain a held zero rate for another weapon. */
    }
#ifndef MHGU_GUEST_NRO
    DWORD foreground=0;GetWindowThreadProcessId(GetForegroundWindow(),&foreground);
    if(foreground!=GetCurrentProcessId()) {
        if(water_gs_active()){stop_water_velocity();return true;}
        return false;
    }
#endif
    /* Source102B8290 (sheathed) and102B5AFC (drawn idle) put the
     * automatic stun row ahead of all normal attacks and guard input. */
    if((gs.mode==GS_IDLE || (!water_gs_active() && !s.evading && !s.native_item)) &&
       (int32_t)u32(a+0x2898)>=50) {
        if(!water_weapon_request_stun())s.fault=true;
        return true;
    }
    uint16_t fresh=u16(a+0x13f8),held=u16(a+0x13f4);
    if(!invoke(0x65f93c,0,0,0,0,&r)){s.fault=true;return true;}
    uint16_t source_fresh=water_attack_from_gu(fresh,(uint16_t)r);
    uint16_t source_held=water_attack_from_gu(held,(uint16_t)r);
    bool moving=invoke(0x27e608,a,0,0,0,&r) && r!=0;
    if(!water_gs_active()) {
        if(s.evading || s.native_item)return false;
        bool drawn=(u8(a+0x2749)&1)!=0;
        uint8_t latch=water_attack_chord(&gs.chord,source_fresh,source_held,tick*.5f);
        bool attack_state=water_weapon_sheathed_attack_state();
        /* Source common15/extra37 accepts stationary R+X as well as
         * R+X+A. The moving owner requires common18 for draw guard. */
        bool draw_guard=!drawn && (source_held&0x80) && (latch&(attack_state?8:9));
        /* GS emits common24 for a simultaneous X+A without shoulder;
         * JP102B84D0 ->132:7 ->0:2. It is not an attack-chord dead end. */
        bool draw_chord=!drawn && !(source_held&0x80) && (latch&8) && !(latch&1);
        if(!drawn && !draw_guard && !draw_chord && !(latch&1))return false;
        if(!release_running() || !water_gs_bind())return false;
        gs.mode=GS_DRAW;s.clip=~0u;gs.chord=(WaterAttackChord){0};
        gs.drawn=drawn;
        if(draw_guard)water_weapon_draw_guard_target(water_weapon_raw_stick(),water_weapon_camera_angles().yaw);
        if(!(draw_guard?(water_gs_equipment(true) && water_gs_guard_begin()):
             drawn?water_gs_idle():water_gs_request(draw_chord || !attack_state?2:44)))s.fault=true;
        stop_water_velocity();return true;
    }
    /* GU116022C..274 uses common token8 for the special-attack control,
     * plus shoulder+X. Its land handler never receives ownership here. */
    bool special=invoke(0x285e2c,a,8,0,0,&r) && r!=0;
    uint8_t latch=water_attack_chord(&gs.chord,source_fresh,source_held,tick*.5f);
    uint32_t tokens=water_gs_tokens(latch,source_fresh,source_held,moving,special);
    float current=f32(a+0x500),previous=gs.previous;bool done=complete(),ok=true;
    if(gs.mode==GS_IDLE) {
        /* Source main table order: chord42, singleA41, singleX55. */
        if(fresh&0x10)ok=water_gs_request(moving?83:46);
        else if(source_held&0x80)ok=water_gs_guard_begin();
        else if((fresh&0x80) && f32(a+0x13e0)>0) {
            /* Explicit PC vertical test binding, as in public swimming.
             * Ordinary gamepad idle B retains the original request27. */
#ifdef MHGU_GUEST_NRO
            bool up=f32(a+0x1464)<=0 && !u32(a+0x1470) && (u16(a+0x13f4)&1u);
            bool down=f32(a+0x1464)<=0 && !u32(a+0x1470) && (u16(a+0x13f4)&2u);
#else
            bool up=(GetAsyncKeyState(VK_PRIOR)&0x8000)!=0;
            bool down=(GetAsyncKeyState(VK_NEXT)&0x8000)!=0;
#endif
            ok=water_gs_evade(up!=down?(up?23:24):27);
        }
        else if(tokens&(1u<<1))ok=water_gs_request(42);
        else if(tokens&(1u<<2))ok=water_gs_request(41);
        else if(tokens&(1u<<3))ok=water_gs_request(55);
        else if(tokens&(1u<<20))ok=water_gs_request(45);
        else {
#ifdef MHGU_GUEST_NRO
            bool up=f32(a+0x1464)<=0 && !u32(a+0x1470) && (u16(a+0x13f4)&1u);
            bool down=f32(a+0x1464)<=0 && !u32(a+0x1470) && (u16(a+0x13f4)&2u);
#else
            bool up=(GetAsyncKeyState(VK_PRIOR)&0x8000)!=0;
            bool down=(GetAsyncKeyState(VK_NEXT)&0x8000)!=0;
#endif
            moving=water_swim_target(moving,true,up,down);
            unsigned logical=moving?1053:1050;
            if(gs.logical!=logical)ok=water_gs_play(logical,4,0);
            water_turn(0x444,0x16c,tick);
            if(ok)ok=water_gs_move(tick,f32(a+0x500),moving);
        }
    } else if(gs.mode==GS_DRAW) {
        ok=water_gs_move(tick,current,false);
        if(ok && previous<10 && current>=10 && (source_held&0x100))ok=water_gs_request(59);
        else if(ok && done)ok=water_gs_idle();
    } else if(gs.mode==GS_MOVING_DRAW) {
        ok=water_gs_move(tick,current,false);
        if(ok && done) {
            gs.mode=GS_RELEASE;ok=water_gs_play(1166,0,18) && water_gs_submit(-4);
        } else if(ok && previous<10 && current>=10) {
            if(source_held&0x100)ok=water_gs_request(58);
            else {gs.mode=GS_MOVING_DRAW_RELEASE;ok=water_gs_play(1154,10,20);}
        }
    } else if(gs.mode==GS_MOVING_DRAW_RELEASE) {
        ok=water_gs_move(tick,current,false);
        if(ok && previous<30 && current>=30) {
            gs.mode=GS_RELEASE;ok=water_gs_play(1166,0,16) && water_gs_submit(-4);
        }
    } else if(gs.mode==GS_CHAIN) {
        if(gs.chain.phase)ok=water_gs_move(tick,current,false);
        bool branch=false;
        if(ok && gs.chain.phase==2)ok=water_gs_feedback(&branch);
        if(ok && !branch && gs.chain.phase==2 && (fresh&0x80) && f32(a+0x13e0)>0 &&
           current>=(gs.recipe->main.motion==1151?90:120)) {
            ok=water_gs_evade(water_gs_evade_choice(true,moving,u16(a+0x140c)));branch=true;
        } else if(ok && !branch && gs.chain.phase==2 && gs.recipe->main.motion==1151 &&
           current>=90 && current<=130 && (tokens&((1u<<3)|(1u<<6)))) {
            ok=water_gs_request(57);branch=true;
        } else if(ok && !branch && gs.chain.phase==2 && gs.recipe->main.motion==1152 &&
           current>=120 && current<=146 && (tokens&((1u<<3)|(1u<<6)))) {
            ok=water_gs_request(56);branch=true;
        } else if(ok && !branch && gs.chain.phase==2 && gs.recipe->main.motion==1151 &&
           current>=90 && current<=130 && (tokens&(1u<<8))) {
            ok=water_gs_request(52);branch=true;
        } else if(ok && !branch && gs.chain.phase==2 && gs.recipe->main.motion==1152 &&
           current>=120 && current<=146 && (tokens&(1u<<9))) {
            ok=water_gs_request(50);branch=true;
        }
        if(ok && !branch) {
            /* Apply the last root interval BEFORE playing the next segment. */
            WaterWeaponStep step=water_weapon_step(&gs.chain,gs.recipe,done);
            if(ok && step.kind==WATER_WEAPON_SEGMENT) {
                ok=water_gs_play(step.segment.motion,step.segment.blend,step.segment.start);
                if(ok && step.submit_attack)ok=water_gs_submit((unsigned)step.attack_row);
            } else if(ok && step.kind==WATER_WEAPON_COMPLETE)ok=water_gs_idle();
        }
    } else if(gs.mode==GS_CHARGE_START) {
        ok=water_gs_move(tick,current,false);
        if(ok && done){gs.mode=GS_CHARGE;ok=water_gs_play(1150,2,48);}
    } else if(gs.mode==GS_CHARGE) {
        ok=water_gs_move(tick,current,false);
        if(ok && current>=48 && (source_held&0x100) && !gs.charge.released)
            water_gs_charge_fx(gs.charge.level);
        WaterGsChargeStep step=water_gs_charge_step(&gs.charge,&gs.charge_levels,current>=48,
            (source_held&0x100)!=0,false,tick*.5f);
        if(ok && step.request_release) {
            water_gs_charge_fx_stop(false);
            static const unsigned rows[]={4,17,18,19};gs.mode=GS_RELEASE;
            gs.request=60;gs.starts++;
            ok=water_gs_play(1166,2,0) && water_gs_submit(rows[step.level]);
        } else if(ok && step.hold_animation) {
            water_gs_charge_fx(gs.charge.level);
            ok=water_gs_rate(true);
        }
    } else if(gs.mode==GS_RELEASE) {
        ok=water_gs_move(tick,current,false);bool recoiled=false;
        if(ok)ok=water_gs_feedback(&recoiled);
        if(ok && !recoiled) {
            if(current>=54 && current<=94 && (tokens&(1u<<8)))ok=water_gs_request(51);
            else if(current>=54 && current<=94 && (tokens&(1u<<9)))ok=water_gs_request(49);
            else if(current>=54 && current<=94 && (tokens&(1u<<12)))ok=water_gs_request(61);
            else if((fresh&0x80) && current>=54 && f32(a+0x13e0)>0)
                ok=water_gs_evade(water_gs_evade_choice(true,moving,u16(a+0x140c)));
            else if(done)ok=water_gs_idle();
        }
    } else if(gs.mode==GS_GUARD_START || gs.mode==GS_GUARD || gs.mode==GS_GUARD_END) {
        gs.guard_elapsed+=tick*.5f;
        ok=water_gs_move(tick,current,false);
        /* JP102B57FC common51 precedes the guard-kick row; extra1 is
         * stamina>=150, and the request setter clears the guard bit. */
        if(ok && gs.mode!=GS_GUARD_END && (fresh&0x80) && f32(a+0x13e0)>=150)
            ok=water_gs_guard_clear() && water_gs_evade(27);
        else if(ok && gs.mode!=GS_GUARD_END && (tokens&(1u<<20)))ok=water_gs_request(69);
        else if(ok && gs.mode==GS_GUARD_START && done) {
            gs.mode=GS_GUARD;ok=water_gs_play(1055,2,0);
        } else if(ok && gs.mode==GS_GUARD && !(source_held&0x80) && gs.guard_elapsed>16) {
            gs.mode=GS_GUARD_END;gs.request=8;ok=water_gs_play(1056,2,0);
        } else if(ok && gs.mode==GS_GUARD_END && done) {
            gs.guard_returns++;ok=water_gs_idle();
        }
    } else if(gs.mode==GS_GUARD_KICK_START) {
        ok=water_gs_move(tick,current,false);
        if(ok && done) {
            gs.mode=GS_SPECIAL;
            ok=water_gs_play(1168,0,14) && water_gs_submit(25);
        }
    } else if(gs.mode==GS_SPECIAL) {
        ok=water_gs_move(tick,current,false);
        if(ok && current>=40 && current<=87 && (tokens&(1u<<12)))ok=water_gs_request(64);
        else if(ok && (done || current>=74))ok=water_gs_idle();
    } else if(gs.mode==GS_SIDE_START) {
        ok=water_gs_move(tick,current,false);
        if(ok && done){gs.mode=GS_SIDE;ok=water_gs_play(1169,0,24) && water_gs_submit(24);}
    } else if(gs.mode==GS_SIDE) {
        ok=water_gs_move(tick,current,false);bool recoiled=false;
        if(ok)ok=water_gs_feedback(&recoiled);
        if(ok && !recoiled) {
            if(current>=56 && current<=80 && (tokens&(1u<<9)))ok=water_gs_request(67);
            else if(current>=56 && current<=80 && (tokens&(1u<<8)))ok=water_gs_request(65);
            else if(current>=56 && current<=80 && (tokens&((1u<<18)|(1u<<19))))ok=water_gs_request(56);
            else if(current>=56 && current<=80 && (tokens&(1u<<16)))ok=water_gs_request(62);
            else if((fresh&0x80) && current>=56 && f32(a+0x13e0)>0)
                ok=water_gs_evade(water_gs_evade_choice(true,moving,u16(a+0x140c)));
            else if(done)ok=water_gs_idle();
        }
    } else if(gs.mode==GS_STRONG_CHARGE) {
        ok=water_gs_move(tick,current,false);
        if(ok && !gs.charge.released) {
            WaterGsChargeStep step=water_gs_charge_step(&gs.charge,&gs.charge_levels,current>=34,
                (source_held&0x100)!=0,false,tick*.5f);
            if(step.hold_animation) {
                water_gs_charge_fx(gs.charge.level);ok=water_gs_rate(true);
            } else if(step.request_release)ok=water_gs_rate(false);
        }
        if(ok && gs.charge.released && current>=66) {
            water_gs_charge_fx_stop(false);gs.mode=GS_STRONG_RELEASE;gs.request=63;gs.starts++;
            ok=water_gs_play(1172,4,0) && water_gs_submit(20+gs.charge.level);
        }
    } else if(gs.mode==GS_STRONG_RELEASE) {
        ok=water_gs_move(tick,current,false);bool recoiled=false;
        if(ok)ok=water_gs_feedback(&recoiled);
        if(ok && !recoiled) {
            if((fresh&0x80) && current>=80 && f32(a+0x13e0)>0)
                ok=water_gs_evade(water_gs_evade_choice(true,moving,u16(a+0x140c)));
            else if(done)ok=water_gs_idle();
        }
    } else if(gs.mode==GS_EVADE) {
        water_evade_window_tick(tick);
        if(gs.request==27)water_turn(0x71c,0x71c,tick);
        ok=water_gs_move(tick,current,false);
        if(ok && done) {
            s.evade_timer_owned=false;
            if(gs.request==23 || gs.request==24) {
                unsigned recovery=gs.request==23?1065:1067;
                gs.request=gs.request==23?89:90;gs.mode=GS_EVADE_RECOVERY;
                ok=water_gs_play(recovery,8,0); /* No second cost or timer. */
            } else {
                gs.evade_finishes++;water_gs_clear_contact();gs.mode=GS_IDLE;gs.returns++;
                ok=water_gs_play(1050,8,0);
            }
        }
    } else if(gs.mode==GS_EVADE_RECOVERY) {
        ok=water_gs_move(tick,current,false);
        if(ok && done) {
            gs.evade_finishes++;gs.mode=GS_IDLE;gs.returns++;
            ok=water_gs_play(1050,8,0);
        }
    } else if(gs.mode==GS_RECOIL) {
        ok=water_gs_move(tick,current,false);
        if(ok && done)ok=water_gs_idle();
    } else if(gs.mode==GS_SHEATHE) {
        ok=water_gs_move(tick,current,false);
        if(ok && done) {
            /* 28B32B0 selects121 only at zero oxygen (REC+65C). With
             * oxygen available it selects normal water idle100, and queues
             * 0/22 immediately in either case. This project removes oxygen;
             * hand control to the existing normal swim idle without waiting
             * for a full conditional suffocation/idle clip to finish. */
            ok=water_gs_sheath_handoff(moving);
        }
    }
    if(!ok){
        if(log_line)log_line("[WaterWeapon] native-failure mode=%u request=%u motion=%u frame=%.2f rate=%.3f weight1=%.3f fresh=%04x held=%04x\n",
            gs.mode,gs.request,gs.logical,f32(a+0x500),f32(a+0x50c),f32(a+0x638),fresh,held);
        water_gs_cancel();s.fault=true;event("water GS native operation failed (development)");
    }
    return true;
}
