/* JP v96 24279E0 /24280B8 /2423378 /2423AF4.
 * Included after the existing native service adapters. No additional clock,
 * collision/damage code or input policy. Natural-root admission is separate. */
static bool source_frame_query(unsigned mode,float begin,float end,bool *value) {
    uint32_t r=0,args[]={ab.actor,mode,0};float fp[]={begin,end};
    if(!call(0xb0a24,args,3,fp,2,&r))return false;
    *value=r!=0;return true;
}
static bool source_next_attack(unsigned action) {
    uint32_t r=0;
    /* Source25B5CB8 waits for25A087C local execution authority, then
     * installs with flags5. GU76984 retains both that queue and death guard.
     * The request may still be pending; do not force an immediate install. */
    return invoke(0x76984,ab.actor,7,action,0,&r);
}
static bool source_yaw_curve(unsigned angle,float begin,float end) {
    uint32_t r=0,args[]={ab.actor,angle};float fp[]={begin,end};
    return call(0x76e8c,args,2,fp,2,&r);
}
static void source_finish_action(void) {
    ab.completions++;
    if(!source_complete())block("source natural action continuation unavailable");
}
static void source_water_look_around(void) {
    /* 3U2423494: request5/20, shared by flash event8/0 and ordinary
     * look-around scripts. The native interpreter still owns selection. */
    uint32_t r=0;
    if(ab.phase==0) {
        if(!invoke(0xbc8b0,ab.actor,2,0,0,&r) || !play(46,1,20)) {
            block("source46 water look-around entry unavailable");return;
        }
        ab.phase=1;event("source46 water look-around entered");return;
    }
    if(!invoke(0xb0a84,ab.actor,0,0,0,&r)) {
        block("source46 water look-around completion unavailable");return;
    }
    if(r)source_finish_action();
}
static bool source_swim_turn_request(unsigned action,unsigned *side,unsigned *mode) {
    switch(action) {
    case 5:case 6:*mode=0;*side=action-5;return true;
    case 7:case 8:*mode=1;*side=action-7;return true;
    case 22:case 23:*mode=2;*side=action-22;return true;
    case 34:case 35:*mode=3;*side=action-34;return true;
    default:return false;
    }
}
static void source_swim_turn(void) {
    /* Original2421764, using the shared25BC54C/25BC71C adapter.
     * Keep source flags3/5 and the animation's80..130 window. GU bit200
     * substitutes an elapsed clock and suppresses completed-turn reselection.
     * The private m07 underwater regions have the original water plane Y0;
     * this is not a general replacement for source rec134 scene sampling. */
    uint32_t a=ab.actor,r=0;unsigned side=0,mode=0;bool gate=false,done=false;
    *(uint8_t*)(GB+a+30024)=1; /* Source24217B8, every phase. */
    if(!source_swim_turn_request(u8(a+0x73e1),&side,&mode)) {
        block("source swim turn request unavailable");return;
    }
    uint32_t table=natural_turn_data+side*64;
    if(ab.phase==0) {
        if(!invoke(0xbc8b0,a,2,0,0,&r)) {block("source swim turn mode unavailable");return;}
        unsigned angle=mode?0x1800:0x3000;
        if(mode) {
            if(!source_progress_init(0xa,0,&r)){block("source swim turn progress entry unavailable");return;}
        } else {
            memcpy(ab.source_snapshot,(void*)(GB+ab.record+0x1d0),12);
            float y=fminf(ab.source_snapshot[1]+2000,0);
            memcpy((void*)(GB+ab.record+0x1d4),&y,4);
        }
        if(!turn_begin(table,side?3:5,side?(int)angle:-(int)angle)) {
            block("source swim turn native entry unavailable");return;
        }
        ab.source_subphase=ab.source_loops=0;ab.phase=1;return;
    }
    if(ab.phase==1) {
        if(!turn_update(table,&done) ||
           (mode && !source_progress_step(0,0,&r))) {
            block("source swim turn first phase unavailable");return;
        }
        /* 25B9418 mode1 reads the completed source cursor. GU's query
         * predicts cursor+increment, admitting successors one tick early. */
        if(f32(a+0x500)>=180){ab.source_timer=1000;ab.source_loops=0;ab.phase=2;}
        return;
    }
    if(ab.phase==2) {
        bool reached=false;
        if(mode==1 || mode==2) {
            if(!source_progress_step(0,0x20,&r)){block("source swim turn progress unavailable");return;}
            reached=r!=0;
        }
        float frame=f32(a+0x500);
        gate=frame>=80 && frame<=130; /* Source2278B5C mode3, inclusive. */
        if(!mode) {
            if(!invoke(0x76d64,a,64,gate?128:64,0,&r)){block("source swim turn aim unavailable");return;}
            ab.water_pitch_hold=true; /* Source2421AA8. */
        } else {
            /* Source25B93EC returns twice the actual motion rate, then the
             * handler truncates before multiplying the half-rate clock. */
            int rate=(int)((gate?160.0f:0)*f32(a+0x50c)*2);
            int step=(int)(rate*f32(a+0x1c)*AB_SOURCE_TIME_FACTOR);
            uint16_t yaw=u16(ab.record+0x54);
            put32(ab.record+0x54,(uint16_t)(yaw+(u16(a+0x4b4)==41?step:-step)));
        }
        if(!invoke(0xb0a84,a,0,0,0,&r)){block("source swim turn completion query unavailable");return;}
        done=r!=0;
        if(mode==3)reached=done;
        if(ab.source_timer>0)ab.source_timer-=f32(a+0x1c)*AB_SOURCE_TIME_FACTOR;
        if(reached || ab.source_timer<=0) {
            gate=frame>=50 && frame<=200;
            if(!gate) {
                ab.phase=3;ab.source_subphase=mode<2;
                if(!play(mode<2?47:35,1,mode<2?30:20))block("source swim turn deceleration unavailable");
            }
        } else if(done) {
            if(!mode && ++ab.source_loops>=2) {
                ab.phase=3;ab.source_subphase=0;
                memcpy((void*)(GB+ab.record+0x1d0),ab.source_snapshot,12);
                if(!play(19,1,20))block("source swim turn target recovery unavailable");
            } else if(!ab.source_subphase && !play(u16(a+0x4b4)==41?44:41,1,24))
                block("source swim turn alternate unavailable");
        }
        return;
    }
    if(ab.source_subphase) {
        if(!invoke(0xb0a84,a,0,0,0,&r)){block("source swim turn rest query unavailable");return;}
        if(r)source_finish_action();
        return;
    }
    ab.water_pitch_hold=true; /* Source24220D8, final attack handoff only. */
    gate=f32(a+0x500)>=20;
    if((gate && !invoke(0x76d64,a,64,512,0,&r)) ||
       !invoke(0xb0a84,a,0,0,0,&r)){block("source swim turn attack handoff unavailable");return;}
    if(r) {
        unsigned next=32;
        if(!mode) {
            if(!source_electrical_state(a,&r)){block("source swim turn electrical state unavailable");return;}
            next=r?37:31;
        }
        if(!play(mode?36:67,0,10) || !source_next_attack(next))block("source swim turn immediate attack unavailable");
    }
}
static void source_swim_prepare(void) {
    /* Source2422D4C, parameter0/1. Source motion multiplier8E4 maps
     * to GU398: AFDA4 resets it on install and B0870 consumes it alongside
     * base394/status38C. Never halve the base or permanently alter rage. */
    uint32_t a=ab.actor,r=0;bool special=u8(a+0x73e1)==44,gate=false;
    *(uint8_t*)(GB+a+30024)=1; /* Source2422D90, every phase. */
    if(ab.phase==0) {
        if(!invoke(0xbc8b0,a,2,0,0,&r) || !play(57,1,10)) {
            block("source57 preparation entry unavailable");return;
        }
        if(special) {
            /* B0870 is a float-argument setter (ARM s0), not a no-argument
             * rate recalculation. Passing it through invoke() overwrites398
             * with a stale SIMD value after AFDA4 installed the motion. */
            float mult=0.5f;
            if(!call(0xb0870,&a,1,&mult,1,&r)){block("source57 native half rate unavailable");return;}
        }
        ab.phase=1;return;
    }
    float y=ab_source_height(f32(ab.record+68),f32(ab.record+0x1d4),10,f32(a+0x1c));
    if(!frame_at(28,&gate)){block("source57 height gate unavailable");return;}
    if(gate) {
        float relative=fminf((f32(a+0x500)-30)*10,100);
        /* Compiled em069 metadata1021269C+74=150, multiplied only here
         * by native entity scale, as source25AD744 does. Plane0 is m07. */
        float cap=-(150+relative)*f32(ab.record+0x1ac)*f32(ab.record+0x1b0);
        y=fminf(y,cap);
    }
    memcpy((void*)(GB+ab.record+68),&y,4);
    if(!special) {
        if(!frame_at(64,&gate) || (gate && !invoke(0x76cc4,a,48,0,0,&r)) ||
           !invoke(0xb0a84,a,0,0,0,&r)){block("source57 normal exit unavailable");return;}
        if(r)source_finish_action();
        return;
    }
    float frame=f32(a+0x500);
    ab.water_pitch_hold=frame>=24; /* Source2422F5C mode1 query. */
    uint32_t args[]={a,3,effect_scratch+496};float fp[]={24,48};
    /* The output is the fraction of this UPDATE covered by the window,
     * not elapsed animation/window length. Use GU's retained exact query. */
    if(!call(0xb0a24,args,3,fp,2,&r)){block("source57 native interval fraction unavailable");return;}
    if(r) {
        float p=f32(effect_scratch+496);
        unsigned pitch=(uint16_t)(int32_t)(p*2*65536/360+0.5f);
        unsigned yaw=(uint16_t)(int32_t)(p*2.6f*65536/360+0.5f);
        if(!invoke(0x76d64,a,pitch,yaw,0,&r)){block("source57 special aim unavailable");return;}
    }
    /* SourceFF is action authority, not a random readiness timer. GU7420
     * is the authority consumed by the already connected79 successor path. */
    if(u8(a+0x7420) && frame>=50 && !source_next_attack(90))
        block("source57 authority ->7/90 unavailable");
}
static void source_movement_event(void) {
    uint32_t a=ab.actor,r=0;unsigned action=u8(a+0x73e1);bool reached=false;
    if(action==19 && !invoke(0x7fcbc,a,0,0,0,&r)) {
        block("source45 native reaction guard unavailable");return;
    }
    if(ab.phase==0) {
        if(!invoke(0xbc8b0,a,2,0,0,&r) ||
           !play(action==9?53:action==19?45:58,action==19?0:1,action==9?20:action==19?6:10) ||
           (action==30 && !attack_arm(0,37,0))) {
            block("source preparation45/58 entry unavailable");return;
        }
        if(action==19) {
            float dx=f32(ab.record+0x1d0)-f32(ab.record+64);
            float dz=f32(ab.record+0x1d8)-f32(ab.record+72);
            uint16_t angle=(uint16_t)(int32_t)(atan2f(dx,dz)*10430.3779296875f+0.5f);
            uint16_t delta=(uint16_t)(angle-u16(ab.record+0x54));
            ab.source_subphase=delta>0x8000?(delta<=0xc000?128:0):delta>>8;
        }
        if(action==9)ab.source_timer=ab.source_timer_previous=0;
        ab.phase=1;event("source movement event entered; original45/53/58");return;
    }
    if(action==9) {
#if WATER_ABYSSAL_NATURAL_ROOT
        /* 2422350..2422534: uEffect039 kinds2/0/1/3, bone2 and
         * local(0,-50,100). These are handler events, not242FA68 events. */
        bool window=false,fire=false;
        if(source_frame_query(3,6,112,&window) && window && source_effect_period(4))
            source_roar_post(1395);
        if(frame_crossed(112,&fire) && fire)source_roar_post(1393);
        if(source_frame_query(3,114,258,&window) && window) {
            if((unsigned)(ab.source_timer/7)!=(unsigned)(ab.source_timer_previous/7))
                source_roar_post(1394);
            ab.source_timer_previous=ab.source_timer;
            ab.source_timer+=f32(a+0x1c)*AB_SOURCE_TIME_FACTOR;
        }
        if(frame_crossed(280,&fire) && fire)source_roar_post(1396);
#endif
        if(!frame_crossed(114,&reached) || (reached && !attack_arm(0,20,5)) ||
           !invoke(0xb0a84,a,0,0,0,&r)){block("source53 encounter attack/completion unavailable");return;}
        if(r)source_finish_action();
    } else if(action==19) {
        if(!source_yaw_curve(ab.source_subphase<<8,30,110) ||
           !invoke(0xb0a84,a,0,0,0,&r)) {
            block("source45 curve/guard/completion unavailable");return;
        }
        if(r)source_finish_action();
    } else if(ab.phase==1) {
        if(!frame_at(54,&reached)){block("source58 frame54 unavailable");return;}
        if(reached) {
            if(!invoke(0x7e048,a,0,0,0,&r) || !play_at(58,1,24,92)) {
                block("source58 cancel slot and resume92 unavailable");return;
            }
            ab.phase=2;
        }
    } else {
        if(!invoke(0xb0a84,a,0,0,0,&r)){block("source58 completion unavailable");return;}
        if(r)source_finish_action();
    }
}
static void source_turn_attack(void) {
    uint32_t a=ab.actor,r=0;unsigned action=u8(a+0x73e1);
    unsigned parameter=action==31?0:action==37?1:action==89?2:3;
    bool crossed=false,before=false;
    if(ab.phase==0) {
        bool single=action==32;
        if(!invoke(0xbc8b0,a,2,0,0,&r) ||
           !invoke(0xbd494,a,(uint32_t)(int32_t)-10,0,0,&r) ||
           !play_at(single?37:68,single || parameter<2?0:1,
                    single?6:parameter<2?4:parameter==2?20:30,
                    single || parameter<2?0:parameter==2?30:40) ||
           !attack_arm(0,single?25:parameter<2?22:parameter==2?66:64,single?0:8) ||
           !attack_arm(1,single?26:parameter==0?23:parameter==1?29:parameter==2?67:65,single?0:16)) {
            block("source68/37 body attack entry unavailable");return;
        }
        ab.source_timer=ab.source_timer_previous=0;
        ab.phase=1;event("source68/37 internal successor entered");return;
    }
    if(ab.phase==2) {
        if(!source_yaw_curve(0x8000,70,80) || !frame_at(80,&before)) {
            block("source73 successor curve unavailable");return;
        }
        if(before && !source_next_attack(89))block("source73 ->7/89 unavailable");
        return;
    }
    ab.water_pitch_hold=f32(a+0x500)<190; /* Source2427D64/24281F4. */
    if(!source_frame_query(2,action==32 || parameter<2?30:160,0,&before) ||
       (before && (action==32 || parameter!=3) &&
        !invoke(0x76d64,a,parameter==2?36:384,parameter==2?55:640,0,&r))) {
        block("source68/37 native aim unavailable");return;
    }
    if(action==90) {
        if(!frame_at(160,&before)){block("source68 variant frame160 unavailable");return;}
        if(before) {
            if(!play(73,1,30)){block("source68 ->73 unavailable");return;}
            ab.phase=2;
        }
    } else {
        if(!source_yaw_curve(0x8000,action==32?160:190,action==32?230:240) ||
           !invoke(0xb0a84,a,0,0,0,&r)) {
            block("source68/37 native curve/completion unavailable");return;
        }
        if(r){source_finish_action();return;}
    }
    /* Source68 parameter0 also posts a water disturbance at70. Cosmetic
     * emitter/audio adaptation is tracked separately from body-hit coverage. */
    if(action==31 && !frame_crossed(70,&crossed))block("source68 event70 query unavailable");
#if WATER_ABYSSAL_NATURAL_ROOT
    if(action!=32 && parameter!=0) {
        float frame=f32(a+0x500);
        bool interval=frame>=45 && frame<=150;
        if(interval) {
            /* 2427F0C uses a local timer, not the quest-wide particle clock.
             * 205F214 compares truncated period indices before advancement. */
            if((unsigned)(ab.source_timer/6)!=(unsigned)(ab.source_timer_previous/6)) {
                source_turn_model_begin();
                const float zero[3]={0,0,0};float position[3],degrees[3];
                if(source_bone_offset(1,zero,position)) {
                    for(unsigned i=0;i<3;i++)degrees[i]=(float)(uint16_t)u32(ab.record+80+4*i)*(360.f/65536.f);
                    /* 20D5880 is world-position construction: its800 offset
                     * table applies only to the owner-linked constructor. */
                    source_post_fx_pose(1379,position,degrees,
                        2*f32(ab.record+0x1ac)*f32(ab.record+0x1b0));
                }
            }
            ab.source_timer_previous=ab.source_timer;
            /* 2427FE4 reads record30 directly; unlike movement, this
             * action-local timer has no additional half-speed factor. */
            ab.source_timer+=f32(a+0x1c);
        }
    }
#endif
}
