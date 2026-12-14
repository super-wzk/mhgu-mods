/* JP96 28AB01C/128/208. GU settles incoming HP/guard/status before group64.
 * This owner replaces the land reaction, not the hit or HP calculation.
 * Source root intervals use the existing native XYZ integrator/collision.
 * Unmapped special reactions, cart and abnormal states remain native. */
#include "../build/WATER-A033/hurt-motion-development/water_hurt_roots.development.h"

static unsigned water_hurt_source(unsigned native_slot) {
    switch(native_slot) {
        case 0:return 10;case 1:return 11;
        case 2:return 8;case 3:return 9;
        case 4:return 12;case 5:return 13;
        /* GU 2EE508 type3/30 requests64:6/7 at2F0224; JP96 type3
         * enters2898128 ->289816C and requests6:12/13 instead.
         * Both use253/255 ->258 in water, not GU's land launch2BB164. */
        case 6:return 12;case 7:return 13;
        /* Type2 <=30 requests64:25/36 in GU2EFB58. JP96 instead uses
         * 6:39/40 ->28AD66C ->256/257. Damage and reaction power differ. */
        case 25:return 39;case 36:return 40;
        /* Native type18/19 has already applied earplug admission. JP96
         * 2898BA4 ->6:19/20 ->28ABE34 is the WATER roar reaction. */
        case 21:return 19;case 22:return 20;
        default:return ~0u;
    }
}
static bool water_hurt_timer(float source_ticks) {
    uint32_t r=0,args[]={s.actor,0};float fp[]={source_ticks*2};
    /* Source updates consume actor1C*.5; GU consumes actor1C. Never shorten
     * a longer invulnerability already installed by the native hit. */
    return call(MAIN+0x2a6760,args,2,fp,1,&r);
}
static bool water_hurt_play(unsigned motion,float blend) {
    unsigned clip=motion==250?66:motion==251?67:motion==252?68:
        motion==253?69:motion==255?70:motion==258?71:motion==1251?72:
        motion==256?73:motion==257?74:motion==265?84:motion==266?85:motion==263?88:motion==264?89:motion==262?92:~0u;
    if(clip==~0u)return false;
    /* The same source body is used with the weapon drawn or sheathed.
     * Private copies75..83 supply GU's explicit hand event1;66..74 supply
     * back event2. An empty event group does not preserve an attachment. */
    if(u8(s.actor+0x2749)&1)clip+=clip==92?1:clip>=84?2:9;
    if(water_gl_type(s.actor) || water_lance_type(s.actor))clip=water_gl_hurt_clip(clip);
    s.clip=~0u;s.hurt_motion=motion;s.hurt_previous=0;
    return play(clip,blend);
}
static bool water_hurt_move(float tick) {
    float current=f32(s.actor+0x500),before[3],after[3];
    unsigned common=water_gl_hurt_original(s.clip);
    unsigned physical=common>=90?common-2:common>=88?common:common>=86?common-2:
        common>=75 && common<=83?common-9:common;
    WaterHurtRoot root=water_hurt_root(physical);
    /* 265 loops66..90; its source root is constant. */
    if((s.hurt_motion==265 || s.hurt_motion==263) && current<s.hurt_previous)s.hurt_previous=current;
    if(!root.count || !isfinite(current) || current<s.hurt_previous)return false;
    for(unsigned n=0;n<2;n++) {
        float frame=n?current:s.hurt_previous;
        float t=fminf(fmaxf(frame*2,0),(float)root.count-1);
        unsigned i=(unsigned)t,j=i+1<root.count?i+1:i;
        for(unsigned k=0;k<3;k++)(n?after:before)[k]=root.xyz[i][k]+(root.xyz[j][k]-root.xyz[i][k])*(t-i);
    }
    float yaw=u16(s.actor+0xfec)*(2*PI/65536),pitch=s.pitch*(2*PI/65536);
    float x=after[0]-before[0],y0=after[1]-before[1],z0=after[2]-before[2];
    float y=y0*cosf(pitch)-z0*sinf(pitch),z=y0*sinf(pitch)+z0*cosf(pitch),dt=tick*.5f;
    stop_water_velocity();
    putf(s.actor+0x1010,(x*cosf(yaw)+z*sinf(yaw))/dt);
    putf(s.actor+0x1014,y/dt);putf(s.actor+0x1018,(z*cosf(yaw)-x*sinf(yaw))/dt);
    s.hurt_previous=current;
    uint32_t r=0,args[]={s.actor};float fp[]={dt};
    return call(MAIN+0x280428,args,1,fp,1,&r);
}
static bool water_hurt_cleanup(void) {
    uint32_t a=s.actor,r=0;
    /* Actual 2B99D4 common prefix. These helpers clear request/history state;
     * neither performs HP loss. Do not enter a land launch then undo its Y. */
    if(!invoke(0x2a0624,a,0,0,0,&r))return false;
    *(uint8_t*)(GB+a+0x2749)&=0x3f;
    put32(a+0x2830,0);put32(a+0x2838,0);
    return invoke(0x283238,a,0,0,512,&r) && invoke(0x2f70f0,a,0,0,0,&r);
}
static bool dispatch_water_stun(Cpu *c) {
    uint32_t a=s.actor,r=0;
    if(s.fault || s.area==0 || s.area>3 || u16(a+0x2506)!=64 ||
       u16(a+0x250a)!=26 || (!s.swimming && !s.reaction_pending))return false;
    put32(a+0x2500,u32(a+0x2500)&~1u);
    if(s.dispatched){c->r[0]=0;return true;}
    s.dispatched=true;
    float tick=f32(a+0x1c);
    if(!(tick>0) || !isfinite(tick)){c->r[0]=0;return true;}
    bool begin=!s.hurt_active || s.hurt_slot!=26 || u8(a+5)==0;
    if(begin && u8(a+5)!=0)return false;
    bool ok=water_hurt_cleanup();
    if(begin) {
        water_gs_cancel();water_gl_cancel();water_ls_cancel();water_sns_cancel();water_db_cancel();water_lance_cancel();water_hm_cancel();water_hh_cancel();water_bow_cancel();water_lbg_cancel();cancel_water_evade();
        s.native_item=false;s.mapped_motion=0;
        ok=ok && release_running() && (s.bank || bind_bank());
        s.swimming=true;s.reaction_pending=false;s.hurt_active=true;
        s.hurt_slot=26;s.hurt_starts++;
        /* Reuse native admission, stun-counter reset, equipment and head
         * effect. Replace its land clip before this update samples a pose.
         * Later updates use JP96 28AC378(mode1), not GU's 4x750 timer. */
        ok=ok && invoke(0x2bcfd0,a,0,0,0,&r) && water_hurt_play(262,4);
        *(uint8_t*)(GB+a+0x2505)=2;
        s.stun_remaining=300;s.stun_levels=5;s.stun_inputs=0;
        if(log_line)log_line("[WaterHurt] water stun source=28AC378 mode=1 motion=262 levels=5 timer=300 source_ticks native_status_and_head_effect=1\n");
    } else {
        /* Original102B5FC4: each accepted recovery input contributes once.
         * Source checks truncated countdown first; an expiry does not also
         * consume input. Skill9 doubles the current threshold. */
        static const unsigned thresholds[]={5,5,5,5,7,10};
        s.stun_remaining-=tick*.5f;
        bool advance=(int)s.stun_remaining<=0;
        if(!advance) {
            ok=ok && invoke(0x27f590,a,0,0,0,&r);
            if(ok && r) {
                unsigned threshold=thresholds[s.stun_levels];
                ok=invoke(0x2864c4,a,9,0,0,&r);
                if(r)threshold*=2;
                advance=++s.stun_inputs>=threshold;
            }
        }
        if(advance) {
            s.stun_remaining=300;s.stun_inputs=0;
            if(--s.stun_levels==0) {
                ok=ok && invoke(0x2f4760,a,0,0,0,&r);
                s.hurt_active=false;s.hurt_finishes++;
                ok=ok && enter_water_state(false);
                if(u8(a+0x2749)&1)ok=ok && water_weapon_resume_drawn();
                else ok=ok && play(0,6);
                if(log_line)log_line("[WaterHurt] water stun recovered; native status cleared, swimming resumed\n");
            }
        }
    }
    stop_water_velocity();
    if(ok){memcpy(s.hurt_position,(void*)(GB+a+0x40),12);s.hurt_position_ready=true;}
    else {s.fault=true;event("water stun native operation unavailable");}
    c->r[0]=0;return true;
}
static bool dispatch_water_hurt(Cpu *c) {
    uint32_t a=s.actor;
    if(s.fault || s.area==0 || s.area>3 || u16(a+0x2506)!=64 ||
       (!s.swimming && !s.reaction_pending))return false;
    unsigned slot=u16(a+0x250a),source=water_hurt_source(slot);
    if(source==~0u)return false;
    /* JP96 type36 ->2898330/394 ->6:60 ->28AB378(4), two water
     * shock loops263 then264. GU land64:2/3 is only its admission. */
    if((slot==2 || slot==3) && u8(a+0x3216)==36)source=60;
    put32(a+0x2500,u32(a+0x2500)&~1u);
    if(s.dispatched){c->r[0]=0;return true;}
    s.dispatched=true;
    float tick=f32(a+0x1c);
    if(!(tick>0) || !isfinite(tick)){c->r[0]=0;return true;}
    bool begin=!s.hurt_active || u8(a+5)==0 || s.hurt_slot!=slot;
    /* Incoming-hit fields describe the current contact, not a persistent
     * action. The admitted source reaction belongs to it until it finishes;
     * re-reading type36 next update changed263 into an ordinary251/252
     * reaction and skipped the entire264 recovery. */
    if(!begin)source=s.hurt_source;
    if(begin) {
        if(u8(a+5)!=0)return false; /* never join an already-run land entry */
        water_gs_cancel();water_gl_cancel();water_ls_cancel();water_sns_cancel();water_db_cancel();water_lance_cancel();water_hm_cancel();water_hh_cancel();water_bow_cancel();water_lbg_cancel();cancel_water_evade();
        s.native_item=false;s.mapped_motion=0;
        if(!release_running() || (!s.bank && !bind_bank())){s.fault=true;return false;}
        s.swimming=true;s.reaction_pending=false;s.hurt_active=true;
        s.hurt_slot=slot;s.hurt_source=source;s.hurt_phase=1;s.hurt_loops=0;s.hurt_starts++;
        stop_water_velocity();
    }
    bool ok=water_hurt_cleanup();
    bool roar=source==19 || source==20;
    bool shock=source==60;
    if(!roar && !shock && source!=10 && source!=11)ok=ok && water_hurt_timer(2);
    if(begin) {
        uint32_t r=0;
        ok=ok && invoke(0x282fd8,a,0,0,1,&r);
        *(uint8_t*)(GB+a+5)=1;*(uint8_t*)(GB+a+0x2505)=2;
        unsigned motion=source==8?251:source==9?252:source==12?253:source==13?255:
            source==39?256:source==40?257:shock?263:roar?265:
            (u8(a+0x2749)&1)?1251:250;
        ok=ok && water_hurt_play(motion,(roar || shock)?4:0);
        if(log_line && event_count++<160)
            log_line("[WaterHurt] GU=64:%u source=6:%u motion=%u incoming-type=%u entry=once xyz=(%.1f,%.1f,%.1f)\n",
                slot,source,motion,u8(a+0x3216),f32(a+0x40),f32(a+0x44),f32(a+0x48));
    } else {
        float previous=s.hurt_previous,current=f32(a+0x500);
        ok=ok && water_hurt_move(tick);
        bool recover=false;
        if(roar && s.hurt_phase<3) {
            /* JP96 28ABF4C..28AC154; constants44/40/88, push-18,
             * frame/42*90*2pi/360. Actual2278B5C mode1 is >= (including
             * a wrap interval), NOT a one-shot crossing; mode2 is <. */
            bool cross44=current>=44 || current<previous;
            bool cross88=current>=88 || current<previous;
            if(s.hurt_phase==1 && source==19 && cross44)recover=true;
            else if(s.hurt_phase==1 && current<40) {
                float z=-18*sinf(current/42*90*(2*PI)/360);
                float yaw=u16(a+0xfec)*(2*PI/65536),pitch=s.pitch*(2*PI/65536);
                putf(a+0x40,f32(a+0x40)+z*sinf(yaw)*cosf(pitch));
                putf(a+0x44,f32(a+0x44)-z*sinf(pitch));
                putf(a+0x48,f32(a+0x48)+z*cosf(yaw)*cosf(pitch));
            } else if(s.hurt_phase==1 && source==20)s.hurt_phase=2;
            else if(s.hurt_phase==2 && cross88)recover=++s.hurt_loops>=2;
            if(recover) {
                s.hurt_phase=3;ok=ok && water_hurt_play(266,4);
                if(log_line)log_line("[WaterHurt] roar recover source=6:%u loops=%u motion=266 frame=%.1f\n",source,s.hurt_loops,current);
            }
        }
        if(shock && s.hurt_phase==1 && complete()) {
            if(++s.hurt_loops>=2) {
                s.hurt_phase=2;recover=true;ok=ok && water_hurt_play(264,2);
            }
        }
        if(ok && !recover && (!roar || s.hurt_phase==3) && (!shock || s.hurt_phase==2) && complete()) {
            if((source==12 || source==13) && s.hurt_phase==1) {
                s.hurt_phase=2;*(uint8_t*)(GB+a+5)=2;
                ok=water_hurt_play(258,4);
            } else {
                float pitch=s.pitch;int16_t target=s.target_pitch;
                if(!roar && !shock && source!=10 && source!=11)ok=water_hurt_timer(6);
                s.hurt_active=false;s.hurt_finishes++;
                ok=ok && enter_water_state(false);
                s.pitch=pitch;s.target_pitch=target;put32(a+0xfe8,(uint16_t)(int16_t)pitch);
                if(u8(a+0x2749)&1)ok=ok && water_weapon_resume_drawn();
                else ok=ok && play(0,(roar || shock)?12:4);
                event("source water injury finished; control returned");
            }
        }
    }
    /* Include the recovery/handoff update: native animation sampling still
     * follows it even though hurt_active was just cleared. */
    if(ok){memcpy(s.hurt_position,(void*)(GB+a+0x40),12);s.hurt_position_ready=true;}
    if(!ok){s.fault=true;event("water injury native operation unavailable");}
    c->r[0]=0;return true;
}
