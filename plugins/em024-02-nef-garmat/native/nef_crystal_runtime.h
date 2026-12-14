/* XR uEm123. State and handles live on this quest's em120 instance.
 * Neither transient EFL completion nor a player's action serial owns the clock. */
/* 32A400 mode 1 removes the old draw nodes now. A graceful stop can
 * leave a persistent model particle at its previous world position. */
static void crystal_remove(Cpu *c,uint32_t *h,unsigned pid,uint32_t channel){
    if(a05_live(*h,pid,channel)){
        uint32_t child=read32(*h+336u);
        guest_call4(c,RVA_EFX_STOP,*h,1u,0u,0u);
        if(host_log && (pid==2900u || pid==2907u))
            host_log("[NefCrystal] stop pid=%u core=%08x child=%08x status=%u\n",pid,*h,child,read8(*h+48u));
    }
    *h=0;
}
static void crystal_stop_visual(Cpu *c,NefCrystal *x){
    crystal_remove(c,&x->model,x->state==CR_HELD?2907u:2900u,x->channel);
    crystal_remove(c,&x->light,2902,x->channel);
    crystal_remove(c,&x->aura,2905,x->channel);
    crystal_remove(c,&x->mark,2906,x->channel);
}
static uint32_t crystal_post(Cpu *c,uint32_t actor,unsigned pid,const float pos[3],float roll){
    float rot[3]={roll,0,0};
    const float unit[3]={1.f,1.f,1.f};
    return basic_post_world(c,actor,pid,pos,rot,unit);
}
static void crystal_show(Cpu *c,uint32_t actor,uint32_t *h,unsigned pid,const float pos[3],float roll){
    NefCrystal *x=&g_nef.crystal;
    if(!a05_live(*h,pid,x->channel)){
        /* As for the beam, detach only the monster motion notices. */
        *h=basic_mouth_fx(crystal_post(c,actor,pid,pos,roll));
        if(!a05_live(*h,pid,x->channel))return;
    }
    float rot[3]={roll,0,0};
    a05_pose_world(c,*h,pos,rot);
}
static void crystal_clear(Cpu *c,uint32_t actor,bool timeout){
    NefCrystal *x=&g_nef.crystal;
    if(x->channel && x->channel==read32(actor+0xb624u)){
        crystal_stop_visual(c,x);
        if(timeout){
            crystal_post(c,actor,2904,x->pos,0);
            move07_play_world_se(c,actor,10093,x->pos[0],x->pos[1],x->pos[2]);
        }
    }
    if(host_log && x->state)host_log("[NefCrystal] exit state=%u timeout=%d remaining=%.1f\n",x->state,timeout,x->total);
    memset(x,0,sizeof(*x));
}
static bool crystal_land_point(Cpu *c,uint32_t actor,float p[3],const float start[3]){
    uint32_t pl=basic_local_player(),rec=read32(actor+0x1428u);
    float y=readf32(rec+0x44u),hit[3],wall[3]={p[0],y+80.f,p[2]};
    float origin[3]={readf32(rec+0x40u),y+80.f,readf32(rec+0x48u)};
    if(basic_segment(c,actor,origin,wall,3,hit,NULL)){
        p[0]=hit[0];p[2]=hit[2];
    }
    for(unsigned i=0;i<=15;i++){
        float ground;
        wall[0]=p[0];wall[2]=p[2];
        if(nef_floor_contact(c,actor,p[0],y+80.f,p[2],&ground,NULL) &&
           !basic_segment(c,actor,origin,wall,3,hit,NULL)){
            p[1]=ground;return true;
        }
        if(!pl || !move05_unit_live(pl))break;
        float dx=readf32(pl+64u)-p[0],dz=readf32(pl+72u)-p[2];
        float dist=sqrtf(dx*dx+dz*dz);
        if(dist<=0.001f)break;
        float k=fminf(1.f,500.f/dist);
        p[0]+=dx*k;p[2]+=dz*k;
    }
    p[0]=start[0];p[2]=start[2];
    return nef_floor_contact(c,actor,p[0],y+80.f,p[2],p+1,NULL);
}
static bool crystal_target(Cpu *c,uint32_t actor,float from[3],float to[3]){
    uint32_t rec=read32(actor+0x1428u);
    if(!get_nef_joint_world_pos(actor,144,from,from+1,from+2))return false;
    float yaw=read16(rec+0x54u)*(6.283185307179586f/65536.f);
    float dx=sinf(yaw),dz=cosf(yaw);
    to[0]=from[0]-200.f*dx;to[2]=from[2]-200.f*dz;
    from[0]-=60.f*dx;from[2]-=60.f*dz;
    return crystal_land_point(c,actor,to,from);
}
static void crystal_throw(Cpu *c,uint32_t actor,const float from[3],const float to[3],bool first){
    NefCrystal *x=&g_nef.crystal;
    x->channel=read32(actor+0xb624u);x->area=read8(actor+0x1054u);
    x->draw_events=0;
    x->state=CR_AIR;x->holder=0;x->flight=0;x->ground=first?600.f:240.f;
    if(first)x->total=2700.f;
    memcpy(x->start,from,sizeof(x->start));memcpy(x->pos,from,sizeof(x->pos));
    memcpy(x->target,to,sizeof(x->target));
    if(!first)move07_play_world_se(c,actor,10083,from[0],from[1],from[2]);
    if(host_log)host_log("[NefCrystal] throw first=%u budget=%.1f ground=%.1f at %.1f %.1f %.1f\n",first,x->total,x->ground,to[0],to[1],to[2]);
}
static bool crystal_begin_break(Cpu *c,uint32_t actor,uint32_t rec,uint8_t cat,uint8_t act,uint16_t serial){
    NefCrystal *x=&g_nef.crystal;
    if(!x->pending)return false;
    x->pending=false;
    if(g_nef.ctrl_mode!=NEF_CTRL_NORMAL_AI ||
       !g_nef.move05_raised || g_nef.move05_raise_step ||
       (cat>3 && cat!=7 && !(cat==10 && act==7)) ||
       (g_act.active && g_act.aerial_mode) || read8(rec+0x5cdcu)==2 || read8(rec+0x1a8u)&4u ||
       read32(actor+0xb624u)<0x10000u || (int32_t)read32(rec+0x370u)<=0)return false;
    float from[3],to[3];
    if(!crystal_target(c,actor,from,to))return false;
    if(!a15_motion(c,actor,0x264u,6.f,0.f))return false;
    if(g_basic_beam.actor==actor)basic_stop_beam(c,read32(actor+0xb624u));
    move05_release(c,actor);move07_release(c,actor);move15_release(c,actor);a05_release(c,actor);
    disarm_nef_hitboxes(c,actor);
    restore_nef_ground_physics(c,actor);
    move05_stop(c,&g_move05.raised_fx,2307u);move05_stop(c,&g_move05.screen_fx,2308u);
    memset(&g_act,0,sizeof(g_act));g_act.active=true;g_act.actor=actor;
    g_act.kind=NEF_CUST_CRYSTAL_LOSS;g_act.cat=cat;g_act.act=act;g_act.serial=serial;
    g_act.source_arc_channel=read32(actor+0xb624u);g_act.owned_motion=0x264u;
    write8(rec+0x1a1u,1);
    guest_call4(c,RVA_SET_TARGET_MODE,actor,0,0,0);
    guest_call4(c,RVA_STOP_MOVE,actor,0,0,0);
    g_nef.move05_raised=false;g_nef.phase=NEF_PHASE_NORMAL;g_nef.move05_raise_step=0;
    g_nef.tail_crystal_attached=false;g_nef.pending_phase2_trans=false;
    g_nef.hunt_raised_once=true;
    set_nef_motion_speed(c,actor,1.f);
    sync_nef_vis_mask(actor);
    crystal_throw(c,actor,from,to,true);
    return true;
}
static void crystal_reaction(Cpu *c,uint32_t actor){
    if(!basic_end(c,actor))return;
    if(!g_act.stage && basic_to(c,actor,0x265u,2.f,0,1))return;
    end_nef_custom_action(c,actor);
}
static bool crystal_knockdown(uint32_t pl){
    /* GU 2F22E8 -> 2831E0 commits group 64. Sample accepted actions
     * (2506/250A), never attack type or the guard candidate. */
    if(read16(pl+0x2506u)!=64u)return false;
    switch(read16(pl+0x250au)){
        case 4:case 5:case 6:case 7:case 26:case 38:return true;
        default:return false;
    }
}
/* XR 20721F4 -> 2072218 samples the holder joint, not the monster's
 * previous pose. Keep timers and ownership exclusively in crystal_tick. */
static void crystal_player_late(Cpu *c,uint32_t pl){
    NefCrystal *x=&g_nef.crystal;
    uint32_t actor=g_nef.actor;
    if(x->state!=CR_HELD || pl!=x->holder || g_in_guest_call ||
       !is_active_nef_quest() || !move05_unit_live(pl) || read8(pl+0x1054u)!=x->area ||
       !move05_unit_live(actor) || read32(actor+0xb624u)!=x->channel)return;
    float feet[3]={readf32(pl+64u),readf32(pl+68u),readf32(pl+72u)};
    if(!get_nef_joint_world_pos(pl,2,x->pos,x->pos+1,x->pos+2))
        memcpy(x->pos,feet,sizeof(feet));
    crystal_show(c,actor,&x->aura,2905,feet,0);
    crystal_show(c,actor,&x->mark,2906,x->pos,0);
    crystal_show(c,actor,&x->model,2907,x->pos,0);
}
static void crystal_tick(Cpu *c,uint32_t actor,float dt){
    NefCrystal *x=&g_nef.crystal;
    if(x->state==CR_NONE)return;
    if(x->channel!=read32(actor+0xb624u) || x->area!=read8(actor+0x1054u) ||
       g_nef.ctrl_mode!=NEF_CTRL_NORMAL_AI){crystal_clear(c,actor,false);return;}
    uint32_t pl=basic_local_player();
    bool live=pl && move05_unit_live(pl) && read8(pl+0x1054u)==x->area &&
              (int16_t)read16(pl+5078u)>0;
    float roll=0;
    if(x->state==CR_AIR){
        /* move09 uses half-step motion for the XR original enemy class.
         * Evaluate the ballistic curve from its origin, not by render count. */
        x->flight=fminf(25.f,x->flight+dt*.5f);
        float t=x->flight;
        for(unsigned i=0;i<3;i++)x->pos[i]=x->start[i]+(x->target[i]-x->start[i])*(t/25.f);
        x->pos[1]+=3.f*t*(25.f-t);roll=-14.4f*t;
        if(t>=25.f){
            x->state=CR_FLOOR;crystal_post(c,actor,2901,x->pos,0);
            move07_play_world_se(c,actor,10080,x->pos[0],x->pos[1],x->pos[2]);
        }
    }else if(x->state==CR_FLOOR){
        x->ground-=dt;
        if(x->ground<=0){crystal_clear(c,actor,true);return;}
        if(live && !crystal_knockdown(pl)){
            float r2=0;
            for(unsigned i=0;i<3;i++){float d=readf32(pl+64u+4*i)-x->pos[i];r2+=d*d;}
            if(r2<=250.f*250.f){
                crystal_stop_visual(c,x);
                x->state=CR_HELD;x->holder=pl;
                crystal_post(c,actor,2903,x->pos,0);
                move07_play_world_se(c,actor,10081,x->pos[0],x->pos[1],x->pos[2]);
                crystal_player_late(c,pl);
                if(host_log)host_log("[NefCrystal] held player=%08x left=%.1f distance=%.1f model=%08x ring=%08x mark=%08x\n",
                    pl,x->total,sqrtf(r2),x->model,x->aura,x->mark);
            }
        }
    }else{
        x->total-=dt;
        if(x->total<=0){crystal_clear(c,actor,true);return;}
        if(!live || pl!=x->holder || crystal_knockdown(pl)){
            float pos[3];memcpy(pos,x->pos,sizeof(pos));
            if(pl && pl==x->holder && move05_unit_live(pl) && read8(pl+0x1054u)==x->area)
                for(unsigned i=0;i<3;i++)pos[i]=readf32(pl+64u+4*i);
            float target[3]={pos[0],pos[1],pos[2]};
            if(!crystal_land_point(c,actor,target,pos)){crystal_clear(c,actor,false);return;}
            if(host_log)host_log("[NefCrystal] release live=%d same=%d reaction=%u\n",live,pl==x->holder,
                                   live?read16(pl+0x250au):0xffffu);
            crystal_stop_visual(c,x);
            crystal_throw(c,actor,pos,target,false);
        }else{
            /* Refresh even when the player late callback is skipped. The
             * player callback can refine this pose after animation evaluation. */
            crystal_player_late(c,pl);
        }
    }
    if(x->state==CR_HELD)return;
    if(x->state==CR_FLOOR)crystal_show(c,actor,&x->light,2902,x->pos,0);
    crystal_show(c,actor,&x->model,2900,x->pos,roll);
}
