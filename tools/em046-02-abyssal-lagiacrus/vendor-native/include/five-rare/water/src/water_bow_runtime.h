/* JP96 body/command adapter. Unknown presentation/special endpoints are
 * explicit failures recorded by operation, never replacement land attacks.
 * Object ownership is independent of this body controller's lifetime. */
#include "water_bow_inventory.h"
#include "water_bow_source_equipment.h"
#include "water_bow_commands.h"
#include "water_bow_melee.h"

static bool water_bow_request(unsigned request);
static bool water_bow_idle(void);
static bool water_bow_body_emit(void *context,WaterBowBodyEvent e);
static void water_bow_net_fire_event(unsigned mode,const WaterBowNativeVolley *volley);
static void water_bow_string_prewarm(void);
static void water_bow_guide_prewarm(void);
static void water_bow_guide_stop(bool release);
static bool water_bow_type(uint32_t actor) {
    uint32_t equipment=read32(actor+0x13c4);
    return equipment && (read32(equipment+0x4d4)&255)==10;
}
static void water_bow_prewarm(void) {
    if(s.actor && water_bow_type(s.actor)) {
        (void)water_bow_motions_bind(s.actor);
        (void)water_bow_native_root_ready(0);(void)water_bow_native_root_ready(1);
        (void)water_bow_native_ready();
        (void)water_bow_native_arc_ready();
        (void)water_bow_melee_ready();
        water_bow_audio_prewarm(s.actor);
        water_bow_fx_prewarm();
        water_bow_string_prewarm();
        water_bow_guide_prewarm();
    }
}
static bool water_bow_equipment(bool drawn) {
    uint32_t fn=read32(read32(s.actor)+0x46c),args[]={s.actor,drawn},r=0;
    if(!fn || !call(fn,args,2,NULL,0,&r))return false;
    bow.drawn=drawn;return true;
}
static void water_bow_install(uint32_t table) {
    bow.table=table;memset(bow.buffered,0,sizeof bow.buffered);
}
static void water_bow_cancel(void) {
    water_bow_guide_stop(false);
    water_bow_arc_guide_stop(s.actor);
    bow.public_active=false;
    if(!water_bow_active())return;
    water_bow_melee_clear();
    if(bow.mode==BOW_EVADE || bow.mode==BOW_EVADE_RECOVERY)water_evade_window_cancel();
    water_bow_motions_stop_aim(s.actor);
    water_bow_fx_stop(s.actor,8);water_bow_fx_stop(s.actor,9);
    bow.mode=BOW_OFF;bow.table=0;bow.pending=false;bow.stamina_pause=false;
    bow.charge=(WaterBowCharge){0};bow.chord=(WaterAttackChord){0};
    bow.aim=0;bow.aim_clock=0;bow.aim_dpad=0;bow.aim_dpad_actor=0;
    bow.turn_lean=0;memset(bow.move_local,0,sizeof bow.move_local);
    memset(bow.move_world,0,sizeof bow.move_world);
    bow.b_input=(WaterLsBInput){0};bow.tokens=bow.previous_tokens=bow.history=0;
    memset(bow.common,0,sizeof bow.common);memset(bow.previous_common,0,sizeof bow.previous_common);
    /* No forget_owner here: action completion/interruption leaves arrows live. */
}
static bool water_bow_idle_blend(float blend) {
    water_bow_melee_clear();
    bow.mode=BOW_IDLE;bow.stamina_pause=false;bow.pending=false;
    water_bow_install(0x102a5b68);
    return water_bow_motions_play(s.actor,1050,blend,0);
}
static bool water_bow_idle(void){return water_bow_idle_blend(4);}
static bool water_bow_resume_drawn(void) {
    return water_bow_motions_bind(s.actor) && water_bow_idle();
}
static bool water_bow_pose(unsigned motion) {
    if(bow_motion.motion!=motion && !water_bow_motions_play(s.actor,motion,0,0))return false;
    /* Shared native input/UI veto is captured after5584A0. Source mode3
     * reads its own bow direction tokens, never native land-style tokens. */
    if(bow.camera_control_blocked || f32(s.actor+0x1464)>0 || u32(s.actor+0x1470)) {
        bow.aim_clock=0;return true;
    }
    /* GU2A0AE8..2A0B30 uses GOT1838BB4 -> global188CA48 -> options68. */
    uint32_t settings=read32(MAIN+0x188ca48);
    WaterBowAim next=water_bow_aim_advance((WaterBowAim){s.target_yaw,bow.aim},
        bow.tokens|bow.previous_tokens,settings?u8(settings+0x68):0,bow.dt,&bow.aim_clock);
    bow.aim=next.tilt;s.target_yaw=next.yaw;return true;
}
static WaterBowBodyInput water_bow_body_input(void) {
    WaterBowInventory inventory={0};
    bool have_inventory=water_bow_inventory_read(s.actor,&inventory);
    return (WaterBowBodyInput){.frame=f32(s.actor+0x500),.tick=bow.dt,
        .load_rate=bow.body.request==33?water_bow_loading_rate(s.actor):1,
        /*JP22775B0 and GU53A0D8 both test the primary blend clock >0.
         * A constant false bypasses the source pose/table occupancy gates. */
        .complete=complete(),.pose_busy=f32(s.actor+0x4f4)>0,
        .local=true,.coated=have_inventory && inventory.loaded,
        .selected_item=inventory.item==0xce?0x88:inventory.item,.aim=bow.aim,
        .block_chain=((bow.tokens|bow.previous_tokens)&(1u<<3))!=0,
        .followup=((bow.tokens|bow.previous_tokens)&(1u<<1))!=0,
        .charge=((bow.tokens|bow.previous_tokens)&1)!=0,
        .idle_exit=((bow.tokens|bow.previous_tokens)&(1u<<6))!=0,
        .moving=bow.stick_magnitude>=12000};
}
static void water_bow_swim_target(void) {
    /*286C130 +28C7110, shared with the existing GL water owner. */
    WaterGlRequestAngles next=water_gl_camera_target(bow.camera_yaw,bow.camera_pitch,
        bow.stick_angle,gl_boundary.surface_state!=0,s.target_pitch);
    s.target_yaw=next.yaw;
    s.target_pitch=water_gl_pitch_adjust(next.pitch,false,false,false);
}
static bool water_bow_charge_step(void) {
    const WaterBowSourceEquipment *equipment=water_bow_equipment_source(s.actor);
    if(!equipment)return false;
    static const unsigned focus_skills[]={152,266,284,293};bool focus=false;
    for(unsigned i=0;i<4 && !focus;i++)focus=water_db_element_skill(s.actor,focus_skills[i]);
    bool slow=!focus && water_db_element_skill(s.actor,153);
    bool unlock=water_db_element_skill(s.actor,137);
    water_bow_charge_advance(&bow.charge,bow.dt,equipment->record7,focus,slow,unlock);
    /*2866604(-2) ->286648C multiplies source tick*.5. Native2A5CE4
     * uses host tick*.5, so its parameter is-1. Native effective stamina
     * statuses/skills remain the producer. The main-update gate below owns
     * regeneration suppression, rather than a second compensating drain. */
    uint32_t args[]={s.actor,0},r=0;float cost[]={-1};
    if(!call(MAIN+0x2a5ce4,args,2,cost,1,&r))return false;
    /* The only established source correspondence is JP record85 (type10).
     * Source2851420's alternate effects require weapon type17, not GU style. */
    return water_bow_fx_level(s.actor,bow.charge.previous_level,bow.charge.level,false);
}
static bool water_bow_fire(unsigned mode) {
    const WaterBowSourceEquipment *equipment=water_bow_equipment_source(s.actor);
    WaterBowInventory inventory;
    if(!equipment || !water_bow_inventory_read(s.actor,&inventory))return false;
    if(mode!=0 && mode!=2){bow.missing_operation=BOW_BODY_VOLLEY+1;return false;}
    WaterBowNativeVolley volley;
    bool ok=mode==2?
        water_bow_native_fire_arc(s.actor,equipment->arc,bow.charge.level,inventory.source,
            equipment->flags,(uint16_t)s.pitch,u16(s.actor+0xfec),bow.aim,&volley):
        water_bow_native_fire_ordinary(s.actor,equipment->shot[bow.charge.level],bow.charge.level,
            inventory.source,equipment->flags,(uint16_t)s.pitch,u16(s.actor+0xfec),bow.aim,&volley);
    if(volley.created) {
        bow.volleys++;bow.arrows+=volley.created;
        water_bow_net_fire_event(mode,&volley);
        if(mode==0)(void)water_bow_fx_release(s.actor);
        /* Native11B7570's equipment consumer runs once after the volley,
         * including uncoated shots. It forwards to the native attack/contact
         * component through282780; this is not the bow/string model channel. */
        uint32_t fn=read32(read32(s.actor)+0x8a8),args[]={s.actor,0},r=0;
        bool visual=fn && call(fn,args,2,NULL,0,&r);ok=ok && visual;
        /* A partial queue already owns live arrows. Pay once before reporting
         * the adapter failure, since body_step cannot reach its later pay op. */
        if(!ok && inventory.loaded) {
            if(!water_bow_inventory_pay(s.actor))return false;
            bow.payments++;
        }
    }
    bow.volley_partial=!ok && volley.created!=0;return ok;
}
static bool water_bow_body_emit_impl(void *context,WaterBowBodyEvent e) {
    (void)context;uint32_t r=0;uint32_t a=s.actor;
    switch(e.kind) {
        case BOW_BODY_PLAY:
            bow.aim_up=bow.aim_down=0;
            return water_bow_motions_play(a,e.a,(float)e.b,(float)e.c);
        case BOW_BODY_AIM_PAIR:
            bow.aim_up=e.a;bow.aim_down=e.b;
            return water_bow_motions_aim(a,e.a,e.b,bow.aim);
        case BOW_BODY_TABLE:water_bow_install(e.a);return true;
        case BOW_BODY_CHARGE_RESET:bow.charge=(WaterBowCharge){0};return true;
        case BOW_BODY_CHARGE_UPDATE:return water_bow_charge_step();
        case BOW_BODY_CHARGE_EFFECT:return water_bow_fx_charge(a);
        case BOW_BODY_STOP_EFFECT:water_bow_fx_stop(a,e.a);return true;
        case BOW_BODY_STAMINA_PAUSE:bow.stamina_pause=e.a!=0;return true;
        case BOW_BODY_DRAWN:return water_bow_equipment(true);
        case BOW_BODY_ACTOR_STATE:
            /*28A3620 maps modes1..3 to REC3D and updates610 bits1/2/4.
             * Private water turn/movement consume these flags below; writing
             * a native land owner would let GU style logic replace them. */
            bow.posture=(e.a&255)>=1 && (e.a&255)<=3?(e.a&255):0;
            bow.movement_flags=(bow.movement_flags&~7u)|
                ((e.a&0x8000)?0:1)|(e.b?2:0)|(e.c?4:0);return true;
        case BOW_BODY_MOVE_FLAGS:bow.movement_flags|=e.a;return true;
        case BOW_BODY_SWIM_TARGET:water_bow_swim_target();return true;
        case BOW_BODY_BACKSTEP: {
            /*28538AC..3904 adds yaw-rotated(0,0,3), without pitch or
             * tick scaling. Keep it apart from the pitched motion root. */
            float delta[3]={0,0,e.value};water_bow_rotate(delta,0,u16(a+0xfec));
            for(unsigned i=0;i<3;i++)bow.move_world[i]+=delta[i];return true;
        }
        case BOW_BODY_RESET_FRAME_TIMER:
            /*28A3528 resets REC440/444's frame baseline, not610 flags.
             * The immediate primary play below supplies our new baseline. */
            bow.body.timer=bow.body.previous_timer=f32(a+0x500);return true;
        case BOW_BODY_VOLLEY:return water_bow_fire(e.a);
        case BOW_BODY_CONTACT:return water_bow_melee_submit(e.a,e.b);
        case BOW_BODY_COATING_PAY:
            if(!water_bow_inventory_pay(a))return false;
            bow.payments++;return true;
        case BOW_BODY_COATING_LOAD:return water_bow_inventory_toggle(a);
        case BOW_BODY_COATING_UNLOAD:return water_bow_inventory_unload(a);
        case BOW_BODY_COATING_VISUAL: {
            WaterBowInventory v;
            if(!water_bow_inventory_read(a,&v))return false;
            bow.staged_slot=v.slot;bow.staged_quantity=v.quantity;bow.staged_native=v.native;
            return true;
        }
        case BOW_BODY_RETURN:
            bow.pending=true;bow.pending_group=e.a;bow.pending_request=e.b;bow.pending_flags=e.c;return true;
        case BOW_BODY_PITCH:s.pitch=(int16_t)e.a;put32(a+0xfe8,e.a);return true;
        case BOW_BODY_RATE: {
            uint32_t args[]={a};float rate[]={e.value};return call(MAIN+0x53a0f8,args,1,rate,1,&r);
        }
        case BOW_BODY_POSE:
            /* Converted source loops already return to their source loop
             * frame. Reinstalling every update would discard animation time. */
            return water_bow_pose(e.a);
        default:bow.missing_operation=(unsigned)e.kind+1;return false;
    }
}
static bool water_bow_body_emit(void *context,WaterBowBodyEvent e) {
    bool ok=water_bow_body_emit_impl(context,e);
    if(!ok)bow.failed_operation=(unsigned)e.kind+1;
    return ok;
}
static bool water_bow_request(unsigned request) {
    water_bow_melee_clear();
    bow.starts++;bow.stamina_pause=false;bow.pending=false;water_bow_install(0);
    bow.mode=BOW_ACTION;bow.movement_flags=0;
    bow.body=(WaterBowBody){.request=request,.pitch=(uint16_t)s.pitch};
    WaterBowBodyInput in=water_bow_body_input();
    return water_bow_body_step(&bow.body,&in,water_bow_body_emit,NULL);
}
static bool water_bow_evade(unsigned request) {
    water_bow_melee_clear();
    unsigned motion;
    switch(request) {
        case 23:motion=1064;break;case 24:motion=1066;break;
        case 27:motion=1062;break;case 100:motion=1068;break;case 101:motion=1069;break;
        case 124:case 145:motion=1063;break;
        default:return false;
    }
    bow.mode=BOW_EVADE;bow.evade_request=request;bow.stamina_pause=false;
    bow.chord=(WaterAttackChord){0};water_bow_install(0);
    bow.posture=3;bow.movement_flags=0x1001;
    if(request==124 || request==145)water_bow_install(0x102a4ba8);
    if(request!=27){s.target_yaw=u16(s.actor+0xfec);s.target_pitch=(int16_t)s.pitch;}
    return water_bow_motions_play(s.actor,motion,(request==100 || request==101)?2:4,0) && water_evade_window_begin();
}
static bool water_bow_dispatch(unsigned group,unsigned request,unsigned flags) {
    (void)flags;
    if(group==4)return water_bow_request(request);
    if(group==3 && request==4)return water_bow_idle();
    if(group==3 && request==10)return water_bow_idle();
    if(group==1 && request==6) {
        bow.posture=3;bow.movement_flags=0xc1;
        bow.mode=BOW_SWIM;bow.swim_remaining=20;water_bow_install(0x102a5b68);
        return water_bow_motions_play(s.actor,1053,4,0);
    }
    if(group==0 && (request==46 || request==83)) {
        bow.mode=BOW_SHEATHE;bow.stamina_pause=false;water_bow_install(0);
        return water_bow_equipment(false) && water_bow_motions_play(s.actor,request==83?1058:1052,4,0);
    }
    if(group==0 && (request==23 || request==24 || request==27 || request==100 || request==101 || request==124 || request==145))
        return water_bow_evade(request);
    if(group==6 && request==35)return water_weapon_request_stun();
    return false;
}
static WaterBowExtraResult water_bow_extra(void *ctx,const WaterBowCommand *c,unsigned index) {
    (void)ctx;(void)index;
    switch(c->extra) {
        case 0:return true;
        case 1:return f32(s.actor+0x13e0)>=150;
        case 2:
            /*289EE5C returns success without dispatch when owner matches.
             * The row consumes this selection, so later rows cannot win. */
            if(c->group&0x80)return BOW_EXTRA_SKIP;
            if((c->group==4 && bow.mode==BOW_ACTION && c->request==bow.body.request) ||
               (c->group==1 && bow.mode==BOW_SWIM && c->request==6) ||
               (c->group==3 && bow.mode==BOW_IDLE && c->request==4))return BOW_EXTRA_KEEP_OWNER;
            return BOW_EXTRA_ACCEPT;
        case 18:return (int32_t)u32(s.actor+0x2898)>=50;
        case 22:return !water_ls_near_surface();
        case 23:return f32(s.actor+0x13e0)>=150 && !water_ls_near_surface();
        case 39:return (u8(s.actor+0x26d8)&1)!=0;
        case 46:
            if(u8(s.actor+0x1068)&0x20)return false;
            *(uint8_t*)(GB+s.actor+0x2548)=1;return u32(s.actor+0x2544)!=0;
        case 47: {
            uint32_t quest=water_gl_quest(),r=0;
            return !(u32(s.actor+0x2770)&4) && quest &&
                invoke(0x3a5ed0,quest,5,1,0,&r) && r!=0;
        }
        case 65: {
            WaterBowInventory v;
            /* Source24 is its inventory capacity; GU2FF990's actual
             * capacity is32 hex. Do not compare a GU slot to source24. */
            return water_bow_inventory_read(s.actor,&v) && (v.slot>0x31 || (v.item!=0xce && !v.loaded));
        }
        case 70:return !(bow.history&8);
        case 0x401c:return bow.mode==BOW_IDLE || (bow.mode==BOW_SWIM && bow.swim_remaining<=0);
        default:return false;
    }
}
static bool water_bow_commands_step(unsigned magnitude,bool *taken) {
    WaterBowCommandInput in={.tokens=bow.tokens,.previous_tokens=bow.previous_tokens,
        .magnitude=magnitude,.frame=f32(s.actor+0x500)};
    memcpy(in.common,bow.common,sizeof in.common);memcpy(in.previous_common,bow.previous_common,sizeof in.previous_common);
    const WaterBowCommand *command=water_bow_command_select(bow.table,bow.buffered,&in,water_bow_extra,NULL,taken);
    if(command && ((command->group==137 && command->request==246) ||
       (command->group==139 && command->request==248) ||
       (command->group==0 && command->request==158)))
        return water_weapon_public_request(command->request,taken,&bow.public_active,water_bow_cancel);
    if(command) {
        WaterGlRequestAngles target=water_gl_request_angles(command->flags,
            (command->condition&0x4000)!=0,bow.stick_magnitude,bow.stick_angle,
            u8(s.actor+0x2540)==0,bow.camera_yaw,s.target_yaw,s.target_pitch);
        s.target_yaw=target.yaw;s.target_pitch=target.pitch;
    }
    return !command || water_bow_dispatch(command->group,command->request,command->flags);
}
static void water_bow_inputs(uint16_t fresh,uint16_t held,uint16_t shoulder,
        WaterGlStick stick,bool restricted) {
    uint32_t a=s.actor;
    uint16_t sf=water_attack_from_gu(fresh,shoulder);
    /* The native producer has reserved the physical D-pad for this owner.
     * Its land camera/art consumers see no D-pad; source28545EC still does. */
    uint16_t directions=bow.aim_dpad_actor==a?bow.aim_dpad:held;
    uint16_t sh=water_attack_from_gu(held,shoulder)|water_bow_dpad_from_gu(directions);
    WaterGlRequestAngles camera=water_weapon_camera_angles();
    bow.stick_angle=stick.angle;bow.stick_magnitude=stick.magnitude;
    bow.camera_yaw=camera.yaw;bow.camera_pitch=camera.pitch;
    uint16_t direction=water_gl_relative_angle(stick.angle,u8(a+0x2540)==0,s.target_yaw,camera.yaw);
    unsigned b=water_ls_b_step(&bow.b_input,(fresh&0x80)!=0,(held&0x80)!=0,
        restricted,restricted?1:0,bow.dt,(WaterLsStick){stick.angle,stick.magnitude});
    memset(bow.common,0,sizeof bow.common);
    if(fresh&0x10)bow.common[0]|=(1u<<13)|(1u<<14);
    if(sh&0x80)bow.common[0]|=(1u<<17)|(1u<<28);
    if(fresh&0x80) {
        bow.common[0]|=1u<<4;
        if(stick.magnitude>=50) {
            if(water_gl_angle_in(direction,0xdc72,0x238e))bow.common[1]|=1u<<30;
            if(water_gl_angle_in(direction,0x5c72,0xa38e))bow.common[1]|=1u<<31;
            if((u8(a+0x2540)==0 || stick.magnitude>=12000) &&
               water_gl_angle_in(direction,0x238e,0x5c72))bow.common[2]|=1;
            if((u8(a+0x2540)==0 || stick.magnitude>=12000) &&
               water_gl_angle_in(direction,0xa38e,0xdc72))bow.common[2]|=2;
        }
    }
    if(b&1){bow.common[1]|=1;bow.common[1]|=1u<<16;}
    if(b&2){bow.common[1]|=2;bow.common[1]|=1u<<17;}
    if(b&4)bow.common[2]|=1u<<15;
    /*2854600..468C: held shoulder strictly longer than8 source ticks,
     * drawn state1, no history8, and admitted camera controls. Native144C
     * is that same shoulder's60Hz hold clock: source=(native+1)/2. */
    if(!(bow.history&8) && !restricted && !bow.camera_control_blocked &&
       !(u32(a+0x1434)&0x40) && (sh&0x80) && f32(a+0x144c)>15 &&
       (u8(a+0x2749)&1))bow.common[0]|=1u<<29;
    uint8_t latch=water_attack_chord(&bow.chord,sf,sh,bow.dt);
    if(latch&1)bow.common[0]|=(1u<<10)|(1u<<11);
    if(sh&0x80) {
        bow.common[1]|=1u<<18; /*286A044: common50, sheathed sprint row15. */
        if(latch&8)bow.common[0]|=(1u<<15)|(1u<<18);
        else if(latch&1)bow.common[0]|=1u<<15;
    }
    uint32_t common=bow.common[0]|bow.previous_common[0];
    WaterBowInput input=water_bow_tokens(latch,sh,sf,f32(a+0x13e0),bow.charge.level,
        bow.history,0,(common&(1u<<13))!=0,(common&(1u<<28))!=0,(common&(1u<<29))!=0);
    bow.tokens=input.tokens;bow.history=input.history;bow.common[0]|=input.common;
}
static bool water_bow_move(float tick) {
    memset(bow.move_world,0,sizeof bow.move_world);
    unsigned clip=bow_motion.clip;WaterBowRoot root=water_bow_root(clip);
    if(!root.count || tick<=0)return false;
    float current=f32(s.actor+0x500),local[3]={0};
    float frames[]={bow_motion.previous,current};
    for(unsigned k=0;k<2;k++) {
        float t=fminf(fmaxf(frames[k]*2,0),(float)root.count-1);unsigned i=(unsigned)t,j=i+1<root.count?i+1:i;
        for(unsigned axis=0;axis<3;axis++)local[axis]+=(k?1:-1)*(root.xyz[i][axis]+(root.xyz[j][axis]-root.xyz[i][axis])*(t-i));
    }
    if(current<bow_motion.previous) {
        int loop=water_bow_motions[clip].loop;unsigned start=loop>0?(unsigned)loop*2:0;
        for(unsigned axis=0;axis<3;axis++)local[axis]+=root.xyz[root.count-1][axis]-root.xyz[start][axis];
    }
    memcpy(bow.move_local,local,sizeof local);bow_motion.previous=current;return true;
}
static bool water_bow_body_integrate(float tick) {
    float local[3];memcpy(local,bow.move_local,sizeof local);
    water_bow_rotate(local,(uint16_t)s.pitch,u16(s.actor+0xfec));stop_water_velocity();
    for(unsigned axis=0;axis<3;axis++)putf(s.actor+0x1010+4*axis,(local[axis]+bow.move_world[axis])/(tick*.5f));
    uint32_t args[]={s.actor},r=0;float dt[]={tick*.5f};
    return call(MAIN+0x280428,args,1,dt,1,&r);
}
static void water_bow_turn(void) {
    /* Shared28A1448, with source610 C0 selecting the slower water pitch
     * branch. Bow logical clips never use generic swim3/4 roll drive. */
    bool slow_pitch=bow.posture==3 && (bow.movement_flags&0xc0)!=0;
    WaterGlTurn out=water_gl_turn_step((WaterGlTurn){u16(s.actor+0xfec),u16(s.actor+0xff0),
        (int16_t)s.pitch,bow.turn_lean},s.target_yaw,s.target_pitch,slow_pitch,bow.dt);
    bow.turn_lean=out.lean;s.pitch=out.pitch;
    put32(s.actor+0xfec,out.yaw);put32(s.actor+0x14a0,out.yaw);
    put32(s.actor+0xfe8,(uint16_t)out.pitch);put32(s.actor+0xff0,out.roll);
}
static bool water_bow_tick(float tick) {
    if(!water_bow_type(s.actor)){water_bow_cancel();return false;}
#ifndef MHGU_GUEST_NRO
    DWORD foreground=0;GetWindowThreadProcessId(GetForegroundWindow(),&foreground);
    if(foreground!=GetCurrentProcessId()) {
        if(water_bow_active()){stop_water_velocity();return true;}return false;
    }
#endif
    uint32_t a=s.actor,shoulder=0;bool ok=true,taken=false;bow.dt=tick*.5f;
    const char *stage="entry";bow.failed_operation=0;
    uint16_t fresh=u16(a+0x13f8),held=u16(a+0x13f4);
    if(!invoke(0x65f93c,0,0,0,0,&shoulder)){s.fault=true;return true;}
    bool restricted=f32(a+0x1464)>0 || u32(a+0x1470)!=0;
    WaterGlStick stick=restricted?(WaterGlStick){0}:water_weapon_raw_stick();bool moving=stick.magnitude>=12000;
    water_bow_inputs(fresh,held,(uint16_t)shoulder,stick,restricted);
    if(!water_bow_active()) {
        if(s.evading || s.native_item)return false;
        bool drawn=(u8(a+0x2749)&1)!=0;
        bool travelling=water_weapon_sheathed_attack_state();
        uint32_t common=bow.common[0]|bow.previous_common[0];
        unsigned draw_request=0;
        /*102B8290 rows9/10 map132:9 to0:22 for Bow and are skipped
         * by289E8E0..8F8. Evade rows11..14 precede sprint row15, then
         *132:5/7 ->4:28, travelling132:3 ->4:25, ordinary0:2. */
        if(!drawn) {
            unsigned evade=0;
            if(f32(a+0x13e0)>=150) {
                if((moving && (common&(1u<<4))) ||
                   ((bow.common[2]|bow.previous_common[2])&(1u<<15)))evade=27;
                else if(moving && ((bow.common[1]|bow.previous_common[1])&1) && !water_ls_near_surface())evade=23;
                else if(moving && ((bow.common[1]|bow.previous_common[1])&2))evade=24;
            }
            if(evade) {
                ok=begin_water_evade_clip(evade==27?23:evade==23?3:4);
                stop_water_velocity();goto finish;
            }
            /* Let the existing sheathed swim owner start/retain sprint.
             * common50 outranks both attack rows even during a chord. */
            if(moving && ((bow.common[1]|bow.previous_common[1])&(1u<<18)))goto history;
            if((travelling && (common&(1u<<12))) || (common&(1u<<24)))draw_request=28;
            else if(travelling && (common&(1u<<11)))draw_request=25;
            else if(common&(1u<<10))draw_request=2;
            if(!draw_request)goto history;
        }
        if(!release_running() || !water_bow_motions_bind(a)){ok=false;goto finish;}
        bow.drawn=drawn;s.clip=~0u;
        if(drawn){ok=water_bow_idle();if(ok)ok=water_bow_commands_step(stick.magnitude,&taken);}
        else if(draw_request!=2)ok=water_bow_equipment(true) && water_bow_request(draw_request);
        else {bow.mode=BOW_DRAW;bow.posture=3;bow.movement_flags=1;
            ok=water_bow_equipment(true) && water_bow_motions_play(a,1051,4,0);}
        stop_water_velocity();goto finish;
    }
    stage="motion-root";ok=water_bow_move(tick);
    if(ok && bow.mode==BOW_SWIM && stick.magnitude>=25000)water_bow_swim_target();
    if(ok && bow.mode==BOW_ACTION) {
        /*2851DC8: the first contact grade0/1/5 interrupts to water32;
         * grades2..4 consume feedback without a recoil. */
        if(bow.body.request>=26 && bow.body.request<=28 && bow.contact_owned && !bow.contact_feedback) {
            unsigned grade=255;ok=water_gl_contact_grade(&grade);
            if(ok && grade<=5) {
                bow.contact_feedback=true;
                if(grade<=1 || grade==5){taken=true;ok=water_bow_request(32);}
            }
        }
    }
    if(ok && !taken && bow.mode==BOW_ACTION) {
        stage="body";
        WaterBowBodyInput in=water_bow_body_input();
        ok=water_bow_body_step(&bow.body,&in,water_bow_body_emit,NULL);
        if(ok && bow.pending) {
            unsigned group=bow.pending_group,request=bow.pending_request,flags=bow.pending_flags;
            bow.pending=false;taken=true;ok=water_bow_dispatch(group,request,flags);
        }
    }
    if(ok && !taken && bow.table){stage="commands";ok=water_bow_commands_step(stick.magnitude,&taken);}
    if(ok && !taken) {
        if(bow.mode==BOW_DRAW && complete())ok=water_bow_idle();
        else if(bow.mode==BOW_SHEATHE && complete()) {
            water_bow_cancel();s.clip=~0u;ok=play(moving?9:0,4);
        } else if(bow.mode==BOW_SWIM) {
            bow.swim_remaining-=bow.dt;if(!moving && bow.swim_remaining<=0)ok=water_bow_idle();
        } else if(bow.mode==BOW_EVADE) {
            water_evade_window_tick(tick);
            if(complete()) {
                s.evade_timer_owned=false;
                if(bow.evade_request==23 || bow.evade_request==24) {
                    bow.mode=BOW_EVADE_RECOVERY;ok=water_bow_motions_play(a,bow.evade_request==23?1065:1067,8,0);
                } else ok=water_bow_idle_blend(8);
            }
        } else if(bow.mode==BOW_EVADE_RECOVERY && complete())ok=water_bow_idle();
    }
finish:
    if(ok && water_bow_active()){stage="integrate";water_bow_turn();ok=water_bow_body_integrate(tick);}
    if(!ok){
        if(bow_failure_log)bow_failure_log("[WaterBow-r2-fx-continuity] adapter-fault stage=%s op=%u mode=%u request=%u phase=%u motion=%u frame=%.3f native-key=%u equipment=%08x\n",
            stage,bow.failed_operation,bow.mode,bow.body.request,bow.body.phase,
            bow_motion.motion,f32(a+0x500),u16(a+0x4b4),read32(a+0x13c4));
        water_bow_cancel();s.fault=true;event("water bow adapter operation failed");
    }
history:
    bow.previous_tokens=bow.tokens;memcpy(bow.previous_common,bow.common,sizeof bow.common);
    return water_bow_active() || taken || !ok;
}
