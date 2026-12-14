#include "water_sns_primitives.h"
static bool water_sns_guard_clear(void) {
    if(!sns.guard_owned)return true;
    sns.guard_owned=false;uint32_t r=0;
    return invoke(0x28321c,s.actor,0,0x10,0,&r);
}
static void water_sns_cancel(void) {
    water_sns_fx_stop(s.actor);
    if(water_sns_active())sns.interrupts++;
    if(sns.mode==SNS_EVADE || sns.mode==SNS_EVADE_RECOVERY)water_evade_window_cancel();
    if(!water_sns_guard_clear())s.fault=true;
    water_sns_clear_contact();sns.mode=SNS_OFF;sns.logical=0;sns.table=0;sns.row_override=false;
    sns.native_guard_reaction=false;sns.public_active=false;sns.chord=(WaterAttackChord){0};sns.previous_tokens=0;
    memset(sns.common,0,sizeof sns.common);memset(sns.previous_common,0,sizeof sns.previous_common);
    sns.drawn=(u8(s.actor+0x2749)&1)!=0;sns.b_input=(WaterGlBInput){0};sns.b_tokens=0;
}
static void water_sns_prewarm(void) {
    if(s.actor_valid && scratch && water_sns_type(s.actor)) {
        (void)water_sns_bind();(void)water_sns_geometry_bind();
        water_sns_audio_prewarm(s.actor);water_sns_fx_prewarm();
    }
}
static bool water_sns_idle_blend(float blend) {
    if(!water_sns_guard_clear())return false;
    water_sns_clear_contact();sns.mode=SNS_IDLE;sns.table=0x102bbde4;sns.returns++;
    sns.b_input.state=0;sns.swim_remaining=0;
    return water_sns_play(1050,blend,0);
}
static bool water_sns_idle(void){return water_sns_idle_blend(4);}
static bool water_sns_swim(void) {
    if(sns.logical==1053)return true;
    water_sns_clear_contact();sns.mode=SNS_IDLE;sns.table=0x102bbde4;sns.swim_remaining=20;
    if(!water_sns_play(1053,4,0))return false;
    uint32_t args[]={s.actor},r=0;float rate[]={water_swim_rate(9)};
    return call(MAIN+0x53a0f8,args,1,rate,1,&r);
}
static bool water_sns_guard(unsigned request) {
    uint32_t r=0;
    water_sns_clear_contact();sns.mode=SNS_GUARD;sns.request=request;sns.guard_elapsed=0;
    sns.table=0x102bb964;sns.command_table=0;sns.starts++;
    if(!sns.guard_owned) {
        if(!invoke(0x283238,s.actor,0,0x10,0,&r))return false;
        sns.guard_owned=(u32(s.actor+0x2510)&0x10)!=0;
    }
    return water_sns_play(request==6?1054:request==12?1070:1055,request==19?4:2,request==19?4:0);
}
static bool water_sns_request(unsigned request) {
    if(!water_sns_guard_clear())return false;
    water_sns_clear_contact();sns.starts++;sns.request=request;sns.segment=0;sns.strike=0;
    sns.table=0;sns.command_table=0;
    if(request==2){sns.mode=SNS_DRAW;return water_sns_equipment(true) && water_sns_play(1051,4,0);}
    if(request==1046 || request==1083) {
        sns.mode=SNS_SHEATHE;
        return water_sns_equipment(false) && water_sns_play(request==1046?1052:1057,4,0);
    }
    if(!water_sns_recipe(request))return false;
    if(!sns.drawn && !water_sns_equipment(true))return false;
    if(request==29 || request==30) {
        s.target_yaw=(uint16_t)(s.target_yaw+(request==29?2000:-2000));
        *(uint16_t*)(GB+s.actor+0xfec)=s.target_yaw;orientation(s.actor,s.pitch);
    }
    sns.mode=SNS_ACTION;return water_sns_segment();
}
static bool water_sns_common_has(unsigned token) {
    return token<96 && ((sns.common[token/32]|sns.previous_common[token/32])&(1u<<(token%32)));
}
static void water_sns_common_produce(uint16_t fresh,uint16_t held,unsigned latch,bool moving) {
    memset(sns.common,0,sizeof sns.common);
    if(fresh&0x10)sns.common[0]|=(1u<<1)|(1u<<13)|(1u<<14)|(1u<<20);
    /* 286A46C..4D4: R+A context tool precedes delayed weapon attack32.
     * A current/previous Y (common1) suppresses common72. */
    if((held&0x80) && (fresh&0x100) && !water_sns_common_has(1) && !water_sns_common_has(78))
        sns.common[2]|=1u<<(72-64);
    if(latch&1)sns.common[0]|=(1u<<10)|(1u<<11);
    if(held&0x80) {
        sns.common[0]|=(1u<<17)|(1u<<28);
        if(latch&9)sns.common[0]|=(1u<<15)|(1u<<16);
        if(latch&8)sns.common[0]|=(1u<<18)|(1u<<19);
    }
    if(fresh&0x80) {
        sns.common[0]|=1u<<4;
        sns.common[1]|=1u<<(51-32);
        uint16_t d=sns.direction_angle;bool directional=sns.stick.magnitude>=50;
        if(directional && water_gl_angle_in(d,0xdc72,0x238e))sns.common[1]|=1u<<(62-32);
        if(directional && water_gl_angle_in(d,0x5c72,0xa38e))sns.common[1]|=1u<<(63-32);
        if((sns.direction_projected?directional:moving) && water_gl_angle_in(d,0x238e,0x5c72))sns.common[2]|=1u<<(64-64);
        if((sns.direction_projected?directional:moving) && water_gl_angle_in(d,0xa38e,0xdc72))sns.common[2]|=1u<<(65-64);
    }
    if(sns.b_tokens&1)sns.common[1]|=1u;
    if(sns.b_tokens&2)sns.common[1]|=2u;
    if(sns.b_tokens&4)sns.common[2]|=1u<<(79-64);
    if(latch&2)sns.common[2]|=1u<<((moving?75:74)-64);
}
static bool water_sns_contact_grade(unsigned *grade) {
    if(!sns.contact_owned || u16(s.actor+0x3054)!=sns.contact_serial || u8(s.actor+0x3026)==255)return false;
    uint32_t r=255;
    if(!invoke(0x2a87a8,s.actor,0,0,0,&r) || r>5)return false;
    *grade=r;return true;
}
static bool water_sns_extra(unsigned extra) {
    switch(extra) {
        case 0:case 75:return true;
        case 1:return f32(s.actor+0x13e0)>=150;
        case 18:return (int32_t)u32(s.actor+0x2898)>=50;
        case 22:return !water_ls_near_surface();
        case 23:return f32(s.actor+0x13e0)>=150 && !water_ls_near_surface();
        /* BAD is cleared by both source water-entry handlers28B1C84/28B200C.
         * No water handler sets it. Do not alias this land state to a GU bit. */
        case 38:return false;
        case 66:return f32(s.actor+0x24e0)<=0;
        case 39:return (u8(s.actor+0x26d8)&1)!=0;
        case 46:
            if(u8(s.actor+0x1068)&0x20)return false;
            *(uint8_t*)(GB+s.actor+0x2548)=1;return u32(s.actor+0x2544)!=0;
        case 47: {
            uint32_t r=0,q=read32(MAIN+0x188ad90);
            return !(u32(s.actor+0x2770)&4) && q && invoke(0x3a5ed0,q,5,1,0,&r) && r;
        }
        case 57: {unsigned grade;return !sns.feedback_consumed && water_sns_contact_grade(&grade) && (grade<=1 || grade==5);}
        case 0x401c:return sns.mode==SNS_IDLE && sns.swim_remaining<=0;
        default:return false;
    }
}
static bool water_sns_public_request(unsigned request,bool *accepted) {
*accepted=false;uint32_t a=s.actor,r=0,q=read32(MAIN+0x188ad90);unsigned group=1,slot=18;
    if(request==248) {
        if(!invoke(0x2b98dc,a,0,0,0,&r))return false;group=2048;slot=r;
    } else if(request==246) {
        unsigned phase=u8(q+0x50);if(phase!=4 && phase!=5 && phase!=6 && phase!=7 && phase!=9)return true;
        uint32_t special=0,alternate=0,entry=read32(u32(a)+0x270);
        if(!entry || !call(entry,&a,1,NULL,0,&special))return false;
        if(special==1){group=1;slot=186;}
        else {
            entry=read32(u32(a)+0x310);
            if(!entry || !call(entry,&a,1,NULL,0,&alternate))return false;
            group=512;
            if(phase==4 || phase==9)slot=alternate==1?3:2;
            else if(phase==7)slot=alternate==1?10:9;
            else if(alternate==1){group=4;slot=19;}
            else slot=phase==5?4:5;
        }
    }
    if(!release_running())return false;
    water_sns_cancel();stop_water_velocity();s.swimming=false;s.reaction_pending=false;s.clip=~0u;s.pitch=0;
    put32(a+0xfe8,0);orientation(a,0);*(uint8_t*)(GB+a+0x2505)=0;
    if(!invoke(0x2831e0,a,group,slot,0,&r))return false;
    sns.public_active=true;*accepted=true;return true;
}
static bool water_sns_commands_step(uint32_t tokens,bool moving,bool *taken) {
    *taken=false;float frame=f32(s.actor+0x500);
    if(sns.command_table!=sns.table){sns.command_table=sns.table;memset(sns.buffered,0,sizeof sns.buffered);}
    for(unsigned i=0;i<sizeof water_sns_commands/sizeof water_sns_commands[0];i++) {
        const WaterSnsCommand *c=&water_sns_commands[i];
        if(c->table!=sns.table || (c->hi>0 && frame>c->hi) || frame<c->lo-c->buffer)continue;
        unsigned condition=c->condition&0x3fff;bool match=false;
        if(!condition)match=true;
        else if(condition==25 || condition==29)match=c->token<32 && ((tokens|sns.previous_tokens)&(1u<<c->token)) && (condition!=29 || moving);
        else if(condition==22 || condition==23)match=water_sns_common_has(c->token) && (condition!=23 || moving);
        else if(condition==9)match=sns.stick.magnitude>=25000;
        if(match)sns.buffered[i]=1;
        if(frame<c->lo)continue;
        match=match || (c->buffer>0 && sns.buffered[i]);
        if(!match)continue;
        if((c->condition&0x8000) && !water_sns_extra(c->extra)){sns.buffered[i]=0;continue;}
        unsigned group=c->group,request=c->request;
        if(group==137 || group==139 || (group==0 && request==158)) {
            if(!water_sns_public_request(request,taken))return false;
            if(*taken)return true;
            continue;
        }
        if(group==128 && request==252) {
            if(begin_water_sns_context()){*taken=true;return true;}
            continue;
        }
        if(group==128 && (request==255 || request==254)) {
            if(begin_water_sns_item()){*taken=true;return true;}
            continue;
        }
        WaterGlRequestAngles angles=water_gl_request_angles(c->flags,(c->condition&0x4000)!=0,
            sns.stick.magnitude,sns.stick.angle,sns.direction_projected,sns.camera_yaw,s.target_yaw,s.target_pitch);
        s.target_yaw=angles.yaw;s.target_pitch=angles.pitch;
        if(group==132 && request==4){*taken=true;return water_sns_guard(6);}
        if(group==4){*taken=true;return water_sns_request(request);}
        if(group==1 && request==6){*taken=true;return water_sns_swim();}
        if(group==0 && (request==46 || request==83)){*taken=true;return water_sns_request(1000+request);}
        if(group==0 && (request==23 || request==24 || request==25 || request==26 || request==27 || request==100 || request==101)) {
            *taken=true;return water_sns_guard_clear() && water_sns_evade(request);
        }
        if(group==6 && request==35){*taken=true;return water_weapon_request_stun();}
    }
    return true;
}
/* The first draw row wins in102B8290 (idle owner) and its water swim
 * subset. Common12/24 have no2869E10 producer; keep them as source predicates,
 * never synthesize buttons for those alternative upper-level inputs. */
static unsigned water_sns_sheathed_request(bool travelling) {
    if(water_sns_common_has(travelling?18:15))return 12;
    if(travelling && (water_sns_common_has(12) || water_sns_common_has(11)))return 25;
    if(water_sns_common_has(10))return 2;
    return 0;
}
static bool water_sns_tick(float tick) {
    if(!water_sns_type(s.actor)){if(water_sns_active())water_sns_cancel();return false;}
#ifndef MHGU_GUEST_NRO
    DWORD foreground=0;GetWindowThreadProcessId(GetForegroundWindow(),&foreground);
    if(foreground!=GetCurrentProcessId()){if(water_sns_active()){stop_water_velocity();return true;}return false;}
#endif
    uint32_t a=s.actor,r=0;uint16_t fresh=u16(a+0x13f8),held=u16(a+0x13f4);
    if(!invoke(0x65f93c,0,0,0,0,&r)){s.fault=true;return true;}
    uint16_t sf=water_attack_from_gu(fresh,(uint16_t)r),sh=water_attack_from_gu(held,(uint16_t)r);
    /* GU type1 producer1169554 tests actor13F9 bit10 (fresh1000). */
    if(fresh&0x1000)sf|=0x8000;
    if(held&0x1000)sh|=0x8000;
    bool restricted=f32(a+0x1464)>0 || u32(a+0x1470)!=0;
    sns.stick=restricted?(WaterGlStick){0}:water_weapon_raw_stick();
    WaterGlRequestAngles camera=water_weapon_camera_angles();sns.camera_yaw=camera.yaw;sns.camera_pitch=camera.pitch;
    sns.direction_projected=u32(a+0x2540)==0;
    sns.direction_angle=water_gl_relative_angle(sns.stick.angle,sns.direction_projected,s.target_yaw,sns.camera_yaw);
    bool moving=sns.stick.magnitude>=12000;
    sns.b_tokens=water_gl_b_step(&sns.b_input,(fresh&0x80)!=0,(held&0x80)!=0,restricted,restricted?1:gl_boundary.menu.current,tick*.5f,sns.stick);
    unsigned latch=water_attack_chord(&sns.chord,sf,sh,tick*.5f);
    uint32_t tokens=water_sns_tokens(latch,sf,sh,sns.stick.magnitude,sns.direction_angle);
    water_sns_common_produce(fresh,sh,latch,moving);
    bool ok=true,taken=false;
    if(!water_sns_active()) {
        if(s.evading || s.native_item)goto history;
        bool drawn=(u8(a+0x2749)&1)!=0,travelling=water_weapon_sheathed_attack_state();
        unsigned draw_request=drawn?0:water_sns_sheathed_request(travelling);
        bool draw_guard=draw_request==12;
        if(!drawn && !draw_request)goto history;
        if(!release_running() || !water_sns_bind()){s.fault=true;return true;}
        s.clip=~0u;sns.drawn=drawn;
        if(draw_guard)water_weapon_draw_guard_target(sns.stick,sns.camera_yaw);
        ok=draw_guard?(water_sns_equipment(true) && water_sns_guard(12)):
            drawn?water_sns_idle():water_sns_request(draw_request);
        if(ok && drawn)ok=water_sns_commands_step(tokens,moving,&taken);
    } else {
        float current=f32(a+0x500),previous=sns.previous;bool done=complete();
        if(sns.swim_remaining>0)sns.swim_remaining-=tick*.5f;
        if(sns.mode==SNS_IDLE && sns.logical==1053 && sns.stick.magnitude>=25000) {
            WaterGlRequestAngles target=water_gl_camera_target(sns.camera_yaw,sns.camera_pitch,sns.stick.angle,gl_boundary.surface_state!=0,s.target_pitch);
            s.target_yaw=target.yaw;s.target_pitch=target.pitch;
        }
        water_turn(0x444,0x16c,tick);
        ok=water_sns_move(tick,current,moving);
        if(ok && sns.mode==SNS_ACTION)ok=water_sns_strikes();
        if(ok && sns.table)ok=water_sns_commands_step(tokens,moving,&taken);
        if(sns.public_active)return true;
        if(ok && !taken && sns.mode==SNS_ACTION && !sns.feedback_consumed) {unsigned grade;if(water_sns_contact_grade(&grade))sns.feedback_consumed=true;}
        if(ok && !taken) {
            if(sns.mode==SNS_ACTION) {
                const WaterSnsRecipe *recipe=water_sns_recipe(sns.request);
                if(sns.request==32 && sns.segment==0 && current>=60 && previous<60) {
                    /* Source28A35F0 ORs610; GU283238 ORs2510. */
                    ok=invoke(0x283238,a,0,0x10,0,&r);
                    if(ok)sns.guard_owned=true;
                }
                if(done && sns.segment+1<recipe->count){sns.segment++;sns.guard_elapsed=0;ok=water_sns_segment();}
                /* JP28D3C74..CAC waits >10 on the attack's recovery timer.
                 * The later guard owner's >16 release gate is separate. */
                else if(recipe->return_group==5 && sns.segment+1==recipe->count){sns.guard_elapsed+=tick*.5f;if(sns.guard_elapsed>10)ok=water_sns_guard(7);}
                /* 28B3418(3, blend, 0) is water return with blend, not
                 * a group3 request. 28B2F08 selects drawn idle1050. */
                else if(done)ok=water_sns_idle_blend((float)recipe->return_slot);
            } else if(sns.mode==SNS_DRAW && done)ok=water_sns_idle();
            else if(sns.mode==SNS_SHEATHE && done) {
                water_sns_cancel();s.clip=~0u;s.stop_delay=moving?20:0;ok=play(moving?9:0,4);
            } else if(sns.mode==SNS_IDLE && sns.logical==1053 && !moving && sns.swim_remaining<=0)ok=water_sns_idle_blend(10);
            else if(sns.mode==SNS_GUARD) {
                sns.guard_elapsed+=tick*.5f;
                if((sns.request==6 || sns.request==12) && done)ok=water_sns_guard(7);
                else if(sns.request==8 && done)ok=water_sns_idle();
                else if((sns.request==7 || sns.request==19) && sns.guard_elapsed>16 && !water_sns_common_has(17)) {
                    sns.request=8;sns.table=0;ok=water_sns_guard_clear() && water_sns_play(1056,2,0);
                }
            } else if(sns.mode==SNS_EVADE) {
                water_evade_window_tick(tick);
                if(done) {
                    s.evade_timer_owned=false;
                    if(sns.request==23 || sns.request==24){sns.mode=SNS_EVADE_RECOVERY;ok=water_sns_play(sns.request==23?1065:1067,8,0);}
                    else ok=water_sns_idle();
                }
            } else if(sns.mode==SNS_EVADE_RECOVERY && done)ok=water_sns_idle();
        }
    }
    if(!ok){water_sns_cancel();s.fault=true;event("water swordshield native operation failed");}
history:
    sns.previous_tokens=tokens;memcpy(sns.previous_common,sns.common,sizeof sns.common);
    return water_sns_active() || s.native_item;
}
