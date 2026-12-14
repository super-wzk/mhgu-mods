/* Android em_cmd00.g1 macros, em120::move_move / hover_move.
 * The guest keeps one Cat7 serial. Interrupts discard its continuation.
 * Values 1..29 are Cat2 requests, the remainder are internal steps. */
enum { NR_WAIT=30,NR_LIFT,NR_TURN_AIR,NR_HOVER,NR_STRIKE,NR_FORK,NR_AIR,NR_LAND };
static const uint8_t kNefRoute[73][5]={
 [1]={NR_LIFT,NR_AIR},[2]={3,NR_STRIKE},[6]={6},[8]={3,8},[9]={NR_WAIT},
 [12]={3,6,NR_STRIKE},[13]={3,18,NR_AIR},[17]={NR_TURN_AIR,NR_STRIKE},
 [18]={NR_TURN_AIR,NR_HOVER,NR_STRIKE},[19]={NR_TURN_AIR,NR_STRIKE},
 [33]={NR_TURN_AIR,NR_STRIKE},[41]={3,NR_STRIKE},[42]={29,NR_STRIKE},
 [47]={3,NR_STRIKE},[49]={3,NR_STRIKE},[54]={3,NR_STRIKE},[55]={3,21,NR_STRIKE},
 [56]={3,21,3,NR_STRIKE},[57]={3,21,3,NR_STRIKE},[58]={3,21,3,NR_STRIKE},
 [59]={3,21,3,NR_STRIKE},[61]={3,25,NR_FORK},[62]={3,24,NR_STRIKE},
 [63]={23,NR_FORK},[64]={27},[65]={3,NR_STRIKE},[67]={28,NR_STRIKE},
 [68]={29,NR_STRIKE},[69]={3,8,NR_STRIKE},[71]={3,8,NR_STRIKE},
 [72]={3,NR_STRIKE}
};

/* sub_7A314 takes the offset in stack argument 5. All table reads are
 * synchronous in 795AC/79ABC. Turn03 uses the original GU table verbatim.
 * The short turn and hover data are XR 2990D90/2990D50 in GU float layout. */
static bool nef_route_turn(Cpu *c,uint32_t actor,uint8_t op,bool init){
    uint32_t table=MAIN+0x16a43e4u,offset=0;
    bool air=op==NR_TURN_AIR;
    uint32_t saved[16],sp=c->r[13];
    if(op!=3){
        if(sp<0x11000u)return false;
        table=(sp-64u)&~15u;
        if(!readable_span(table,64u))return false;
        memcpy(saved,(void *)(GB+table),64);
        c->r[13]=table;
        writef32(table,0.f);writef32(table+4,air?0.f:40.f);
        writef32(table+8,air?0.f:40.f);
        write32(table+12,air?0x40008000u:0x238e238eu);
        for(unsigned i=0;i<3;i++){
            uint32_t p=table+16+16*i;
            write32(p,air?(i?0x108u:0x102u):14u);
            writef32(p+4,4.f);
            write32(p+8,0);write32(p+12,0);
        }
        if(init && op==28)offset=nef_hunt_yaw(read32(actor+0x1428u))&0x8000u?0x4000u:0xc000u;
    }
    uint32_t done=init?guest_call5(c,0x7a314u,actor,table,op==29,
                       (op==28 || op==29)?0x40u:0u,offset):
                       guest_call4(c,0x7a338u,actor,table,0,0);
    if(op!=3){memcpy((void *)(GB+table),saved,64);c->r[13]=sp;}
    /* The native turn uses AFDA4 directly, bypassing the AFF40 wrapper. */
    uint16_t mot=read16(actor+0x4b4u);
    if(init || mot!=g_act.owned_motion){
        if(init && !(air?(mot==0x102u || mot==0x108u):(mot>=12 && mot<=14)))return false;
        g_act.owned_motion=mot;g_nef.last_mot=mot;
        g_nef.motion_start=0.f;g_nef.motion_epoch++;
        set_nef_motion_speed(c,actor,1.f);
    }
    return init || done!=0;
}
static bool nef_route_motion(Cpu *c,uint32_t actor,uint16_t mot,float blend,float start,uint8_t stage){
    if(basic_to(c,actor,mot,blend,start,stage))return true;
    end_nef_custom_action(c,actor);
    return false;
}
static void nef_route_next(Cpu *c,uint32_t actor){
    uint32_t rec=read32(actor+0x1428u);
    uint8_t m=g_act.hunt_macro,op=g_act.route[g_act.route_pos++];
    g_act.route_op=op;
    if(!op || g_nef.ctrl_mode!=NEF_CTRL_NORMAL_AI){end_nef_custom_action(c,actor);return;}
    if(op==NR_AIR){nef_hunt_air_continue(c,actor);return;}
    if(op==NR_STRIKE || op==NR_FORK){
        uint16_t yaw=nef_hunt_yaw(rec);
        unsigned e=nef_ground_entry(m,yaw);
        if(op==NR_FORK){
            if(nef_roll(g_act.serial)>=50u){
                g_act.route[0]=3;g_act.route[1]=8;g_act.route[2]=0;
                g_act.route_pos=0;nef_route_next(c,actor);return;
            }
            float dx=readf32(rec+0x1d0)-readf32(rec+0x40);
            float dy=readf32(rec+0x1d4)-readf32(rec+0x44);
            float dz=readf32(rec+0x1d8)-readf32(rec+0x48);
            bool close=m==63 && sqrtf(dx*dx+dy*dy+dz*dz)<=kHuntDist[1];
            e=(close?38u:54u)+(yaw>0x8000u);
        }else if(m==17)e=15;
        else if(m==18)e=12;
        else if(m==19 || m==33)e=g_act.route_follow?35:11;
        else if(m==47)e=45;
        else if(m==72)e=64;
        else if(m==52 || m==53)e=46;
        else if(m==42 || m==67 || m==68)e=g_act.route_entry;
        NefCustomKind kind=nef_kind_from_entry(e,g_nef.move05_raised);
        if(kind!=NEF_CUST_NONE){
            start_nef_custom_action(c,actor,rec,kind,g_act.serial,g_act.cat,g_act.act);
            if(g_act.active && nef_accepted_kind(kind)){
                nef_hunt_accept(m);return;
            }
        }
        end_nef_custom_action(c,actor);return;
    }
    disarm_nef_hitboxes(c,actor);
    g_act.flags=0;g_act.stage=0;
    if(op==3 || op==28 || op==29 || op==NR_TURN_AIR){
        if(op==3){
            int16_t sy=(int16_t)nef_hunt_yaw(rec);
            if(sy>=-2912 && sy<=2912){nef_route_next(c,actor);return;}
        }
        basic_air(c,actor,op==NR_TURN_AIR?3:0);
        if(!nef_route_turn(c,actor,op,true)){
            /* 0x07A314 already aligned the heading without launching a turn clip;
             * advance smoothly to the next route step instead of aborting the strike. */
            nef_route_next(c,actor);
        }
        return;
    }
    if(op==NR_HOVER){
        basic_air(c,actor,3);
        if(!nef_route_motion(c,actor,NEF_BASIC_M11,4,0,0))return;
        guest_call_motion(c,0x78b88u,actor,0,500.f,0);
        return;
    }
    if(op==NR_LAND){
        basic_air(c,actor,3);
        if(nef_route_motion(c,actor,NEF_BASIC_M11,4,66,0))g_nef.flight_cd=1500.f;
        return;
    }
    basic_air(c,actor,0);
    if(op==NR_WAIT){nef_route_motion(c,actor,NEF_BASIC_M31,4,0,0);return;}
    if(op==NR_LIFT){
        bool idle=read16(actor+0x4b4u)==1;
        nef_route_motion(c,actor,idle?NEF_BASIC_M30:NEF_BASIC_M10,4,0,idle?0:1);
        return;
    }
    if(op==18 || op==23 || op>=24)g_nef.breath_cd=900.f;
    if(op==8 || op==21 || op==24 || op==25 || op==27){
        /* emMoveDistInit: current XZ distance plus scaled signed offset.
         * Use GU's own projected root motion and collision-aware move. */
        /* 78BF4 applies the actor scale via BECF0 once. */
        float delta=(op==21 || op==27)?-900.f:700.f;
        if(!guest_call_motion(c,0x78b88u,actor,0,delta,0)){end_nef_custom_action(c,actor);return;}
        /* GU 79330 clamps the scaled XZ travel to zero when we are
         * already inside the stop radius. Do not start M21 / HDE84
         * and cut to M24 a tick later for a non-existent run. Op21
         * always has a continuation: keep its serial and next turn/strike. */
        if(op==21 && readf32(rec+0x1f0u)==0.f){
            nef_route_next(c,actor);
            return;
        }
        if(op!=27 || readf32(rec+0x1f0u)>=1.f){
            if(nef_route_motion(c,actor,NEF_BASIC_M21,4,0,0))
                arm_nef_hitbox(c,actor,84u,0,3,true);
            return;
        }
    }
    nef_route_motion(c,actor,NEF_BASIC_M25,4,0,2);
}
static void nef_route_start(Cpu *c,uint32_t actor,uint8_t m,uint16_t serial,uint8_t cat,uint8_t act,bool follow,bool air){
    uint32_t rec=read32(actor+0x1428u);
    memset(&g_act,0,sizeof(g_act));g_act.active=true;
    g_act.actor=actor;g_act.serial=serial;g_act.cat=cat;g_act.act=act;
    g_act.kind=NEF_CUST_ROUTE;g_act.source_arc_channel=read32(actor+0xb624u);
    g_act.hunt_macro=m;g_act.route_follow=follow;
    g_act.route_entry=(uint8_t)nef_ground_entry(m,nef_hunt_yaw(rec));
    if(follow){
        if(m==33){g_act.route[0]=NR_TURN_AIR;g_act.route[1]=NR_STRIKE;}
        else if(m==59)g_act.route[0]=8;
        else if(m==65){g_act.route[0]=3;g_act.route[1]=8;}
        else g_act.route[0]=NR_WAIT;
    }else if(air && (m==52 || m==53 || m==47 || m==72)){
        g_act.route[0]=NR_LAND;
        if(m==47 || m==72)g_act.route[1]=3;
        g_act.route[(m==47 || m==72)?2:1]=NR_STRIKE;
    }else memcpy(g_act.route,kNefRoute[m],sizeof(g_act.route));
    write8(rec+0x1a1u,1);
    nef_route_next(c,actor);
}
static void nef_hunt_recover(Cpu *c,uint32_t actor){
    uint8_t m=g_act.hunt_macro;
    if(g_nef.ctrl_mode==NEF_CTRL_NORMAL_AI &&
       (m==47 || m==72 || m==54 || m==56 || m==58 || m==61 || (m==63 && g_act.source_a03) || m==59 || m==65 || m==33))
        nef_route_start(c,actor,m,g_act.serial,g_act.cat,g_act.act,true,false);
    else end_nef_custom_action(c,actor);
}
static void tick_nef_route(Cpu *c,uint32_t actor){
    uint8_t op=g_act.route_op;
    uint32_t rec=read32(actor+0x1428u);
    float frame=readf32(actor+0x500u);
    bool end=basic_end(c,actor),wrap=readf32(actor+0x4fcu)<frame;
    if(op==3 || op==28 || op==29 || op==NR_TURN_AIR){
        if(nef_route_turn(c,actor,op,false))nef_route_next(c,actor);
        return;
    }
    if(op==NR_HOVER){
        /* hover03(0) accelerates along the current heading at constant 30. */
        if(!g_act.stage){
            float step=30.f*get_unit_dt(actor);
            float a=read16(rec+0x54u)*(6.2831853071795864769f/65536.f);
            writef32(rec+0x40u,readf32(rec+0x40u)+sinf(a)*step);
            writef32(rec+0x48u,readf32(rec+0x48u)+cosf(a)*step);
            guest_call4(c,0x76cc4u,actor,0x40u,0,0);
            float left=readf32(rec+0x1f0u)-step;writef32(rec+0x1f0u,left);
            if(left<=0)g_act.stage=1;
        }else if(end||wrap)nef_route_next(c,actor);
        return;
    }
    if(op==NR_LAND){
        if(!g_act.stage){
            if((end||wrap) && nef_route_motion(c,actor,NEF_BASIC_M17,4,0,1))writef32(rec+460u,0);
        }else{
            if(g_act.stage==1 && frame>=70.f){basic_air(c,actor,0);g_act.stage=2;}
            if(frame>=146.f || end)nef_route_next(c,actor);
        }
        return;
    }
    if(op==NR_LIFT){
        if(!g_act.stage){if(end)nef_route_motion(c,actor,NEF_BASIC_M10,0,0,1);return;}
        if(g_act.stage==1 && frame>=48.f){basic_air(c,actor,3);writef32(rec+460u,0);g_act.stage=2;}
        if(g_act.stage==2 && end){
            if(nef_route_motion(c,actor,NEF_BASIC_M11,0,0,3))writef32(rec+460u,NEF_AERIAL_FLOAT_OFFSET);
        }else if(g_act.stage==3)nef_route_next(c,actor);
        return;
    }
    if(op==NR_WAIT){if(end||wrap)nef_route_next(c,actor);return;}
    switch(g_act.stage){
    case 0:
        if(guest_call4(c,0x78c34u,actor,0,0,0)){
            disarm_nef_hitboxes(c,actor);
            nef_route_motion(c,actor,NEF_BASIC_M24,4,0,1);
        }else if(end){
            if(g_act.owned_motion==NEF_BASIC_M21)nef_route_motion(c,actor,NEF_BASIC_M22,0,0,0);
            else if(g_act.owned_motion==NEF_BASIC_M22)nef_route_motion(c,actor,NEF_BASIC_M23,0,0,0);
        }
        break;
    case 1:
        if(op==8 || op==21){if(end)nef_route_next(c,actor);}
        else nef_route_motion(c,actor,NEF_BASIC_M25,4,0,2);
        break;
    case 2:
        if(op!=6 && move05_cross(c,actor,58.f)){
            basic_post(c,actor,2490u+g_nef.move05_raised);
            basic_launch(c,actor,28u+g_nef.move05_raised,true);
        }
        if(end){
            if(op==18 || op==24){
                if(nef_route_motion(c,actor,NEF_BASIC_M27,4,0,4)){
                    basic_air(c,actor,3);writef32(rec+460u,50.f);
                }
            }else nef_route_motion(c,actor,NEF_BASIC_M26,0,0,3);
        }
        break;
    case 3:
        if(end){
            if(op==6)nef_route_motion(c,actor,NEF_BASIC_M31,4,0,5);
            else nef_route_next(c,actor);
        }
        break;
    case 4:
        if(end && nef_route_motion(c,actor,NEF_BASIC_M11,0,28,5))
            writef32(rec+460u,NEF_AERIAL_FLOAT_OFFSET);
        break;
    case 5: if(end||wrap)nef_route_next(c,actor);break;
    }
}
