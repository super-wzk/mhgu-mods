/* Type8 extension of the existing GU native record; no new hooks. */
/* Native GU room consumer. Source action identities are independent of the
 * bank selected on each console. Position/status remain native record data. */
typedef struct {
    uint32_t actor;bool active;
    unsigned key,generation,common_bank,source_motion,contact;
    WaterSaRuntime runtime;
} WaterSaPeer;
static WaterSaPeer sa_peers[3];
static struct {unsigned key,meta,generation;float elapsed;} sa_net;
static WaterSaPeer *water_sa_peer(uint32_t a,bool create) {
    WaterSaPeer *free_peer=NULL;
    for(unsigned i=0;i<3;i++) {
        if(sa_peers[i].actor==a)return &sa_peers[i];
        if(!sa_peers[i].actor)free_peer=&sa_peers[i];
    }
    if(create && free_peer){free_peer->actor=a;return free_peer;}
    return NULL;
}
static void water_sa_net_reset(void){memset(sa_peers,0,sizeof sa_peers);memset(&sa_net,0,sizeof sa_net);water_sa_parts_forget(0);water_sa_source_models_forget(0,false);}
static void water_sa_net_forget(uint32_t a){WaterSaPeer *p=water_sa_peer(a,false);if(p)memset(p,0,sizeof *p);water_sa_parts_forget(a);water_sa_source_models_forget(a,false);}
static bool water_sa_net_remote(uint32_t a) {
    WaterSaPeer *p=water_sa_peer(a,false);
    return p && p->active && !forced(a) && u8(a+0x1054)>0 && u8(a+0x1054)<4;
}
static bool water_sa_net_play(uint32_t a,unsigned motion) {
    WaterSaPeer *p=water_sa_peer(a,false);unsigned bank=motion/1000;
    return p && bank>=8 && bank<16 && (bank==p->common_bank || bank==p->runtime.bank);
}
static unsigned water_sa_net_motion(uint32_t a) {
    WaterSaPeer *p=water_sa_peer(a,false);return p && p->active?p->source_motion:0;
}
/* Private common bank identities. These are source motion numbers, never
 * transmitted private clip numbers. Item and reaction variants share identity
 * and select their equipment event copy using the native logical draw bit. */
static bool water_sa_net_snapshot(unsigned *key,unsigned *meta) {
    if(!s.actor_valid || !water_sa_type(s.actor) || s.area<1 || s.area>3 ||
       forced(s.actor) || !(s.swimming || s.hurt_active || s.native_item || s.native_carve))return false;
    unsigned mode=sa.mode,identity=sa.request;
    if(mode==SA_OFF) {
        identity=water_ls_common_source(water_gl_hurt_original(s.clip));if(!identity)return false;
    } else if(mode==SA_IDLE)identity=sa.logical;
    *key=0x8000|(mode<<12)|identity|(sa.rate_owned?2048:0);
    *meta=(sa.contact_serial&511)|((u8(s.actor+0x2749)&1)<<9)|
        ((sa.segment&1)<<10)|(water_sa_sword(s.actor)?2048:0)|
        (sa.contact_owned && sa.source_row>=16?((sa.source_row-15)<<12):0);
    return true;
}
static void water_sa_net_pack_hook(Cpu *c) {
    uint32_t record=c->r[0],a=c->r[1];original(c,MAIN+0x1fed90);
    unsigned key,meta;
    if(a!=local_actor || !span(record,0x98) || !water_sa_net_snapshot(&key,&meta))return;
    *(uint16_t*)(GB+record+0x36)=GROUP;*(uint16_t*)(GB+record+0x38)=(uint16_t)key;
    *(uint16_t*)(GB+record+0x3a)=(uint16_t)s.plays;*(uint16_t*)(GB+record+0x3c)=(uint16_t)meta;
    putf(record+0xc,f32(a+0x500));
}
static void water_sa_peer_release(WaterSaPeer *p) {
    water_sa_fx_stop(p->actor);
    Swim local=s;WaterSaRuntime runtime=sa;
    s=(Swim){.actor=p->actor,.actor_valid=true,.swimming=true};sa=p->runtime;
    water_sa_clear_contact();
    if(sa.rate_owned){sa.rate_owned=false;(void)water_sa_rate(1);}
    p->runtime=sa;p->active=false;
    s=local;sa=runtime;
}
static unsigned water_sa_peer_motion(unsigned mode,unsigned identity,unsigned segment) {
 if(mode==SA_IDLE)return identity==1050 || identity==1053?identity:0;
 if(mode==SA_DRAW)return identity==2?1051:0;
 if(mode==SA_SHEATHE)return identity==1046?1052:identity==1083?1057:0;
 if(mode==SA_ACTION) {
  if(identity==63)return segment?1157:1156;
  const WaterSaRecipe *r=water_sa_recipe(identity);
  return r && segment<r->count?r->segment[segment].motion:0;
 }
 if(mode==SA_EVADE_RECOVERY)return identity==23 || identity==81?1065:identity==24 || identity==82?1067:0;
 if(mode==SA_EVADE)switch(identity) {
  case 23:case 81:return 1064;case 24:case 82:return 1066;case 25:return 1061;case 26:return 1060;
  case 27:return 1062;case 100:return 1068;case 101:return 1069;
 }
 return 0;
}
static bool water_sa_peer_apply(WaterSaPeer *p,unsigned key,unsigned generation,unsigned meta,float frame) {
    unsigned mode=(key>>12)&7,identity=key&2047,segment=(meta>>10)&1;
    bool drawn=(meta&512)!=0;
    unsigned motion=mode?water_sa_peer_motion(mode,identity,segment):identity;
    unsigned common_clip=mode?~0u:water_ls_common_clip(motion,drawn);
    if(!mode && common_clip!=~0u)common_clip=water_gl_hurt_clip(common_clip);
    if(!motion || (!mode && common_clip==~0u))return false;
    Swim local=s;WaterSaRuntime runtime=sa;
    s=(Swim){.actor=p->actor,.actor_valid=true,.swimming=true,.area=u8(p->actor+0x1054),.bank=p->common_bank,.clip=~0u};
    sa=p->runtime;
    bool new_pose=!p->active || p->key!=key || p->generation!=generation;
    bool new_request=new_pose || sa.segment!=segment;
    bool ok=true;
    if(new_request){water_sa_clear_contact();sa.strike=0;sa.finish_shell_fired=false;}
    if(ok)ok=mode?water_sa_bind():bind_bank();
    water_sa_audio_prewarm(p->actor);
    water_sa_fx_prewarm();
    water_sa_source_models_prewarm();
    p->runtime.bank=sa.bank;p->common_bank=s.bank;
    sa.mode=(WaterSaMode)mode;
    if(ok)ok=water_sa_equipment(drawn);
    /* Received state controls the peer only. Never call request/gauge_change,
     * which have local cost/restore semantics. */
    put32(p->actor+0x3328,(meta>>11)&1);
    p->source_motion=motion;p->active=ok;
    if(ok)water_sa_source_models_tick(p->actor);
    if(ok && new_pose) {
        if(mode)ok=water_sa_play(motion,2,frame);
        else ok=play_at(common_clip,2,frame);
        if(ok)ok=water_sa_rate((key&2048)?.7f:1);
        sa.rate_owned=ok && (key&2048)!=0;
    }
    sa.mode=(WaterSaMode)mode;sa.request=identity;sa.segment=segment;
    sa.logical=mode?motion:0;
    unsigned row=(meta>>12)&15;
    if(ok && mode==SA_ACTION && row && (new_request || p->contact!=(meta&511))) {
        int source=(int)row+15;const WaterSaRecipe *r=water_sa_recipe(identity);
        for(unsigned i=0;r && i<r->strikes;i++)
            if((unsigned)abs(r->strike[i].row)==(unsigned)source)source=r->strike[i].row;
        ok=water_sa_submit(source,0);
    }
    if(ok && mode==SA_ACTION && (identity==81 || identity==82) && frame>=12 && !sa.finish_shell_fired) {
        ok=water_sa_shell_fire(identity==81?3:5);sa.finish_shell_fired=ok;
    }
    p->contact=meta&511;
    p->runtime=sa;p->common_bank=s.bank;p->source_motion=motion;
    p->key=key;p->generation=generation;p->active=ok;
    s=local;sa=runtime;return ok;
}
static void water_sa_net_receive_hook(Cpu *c) {
    uint32_t record=c->r[0],a=c->r[1];
    if(!quest_active() || a==local_actor || !span(record,0x98) || !span(a,0x3400) || !water_sa_type(a)) {
        original(c,MAIN+0x1ff308);return;
    }
    WaterSaPeer *p=water_sa_peer(a,false);unsigned key=u16(record+0x38);
    Cpu *old=active_cpu;bool nested=in_call;active_cpu=c;in_call=false;
    if(u16(record+0x36)!=GROUP || !(key&0x8000)) {
        if(p && p->active)water_sa_peer_release(p);
        original(c,MAIN+0x1ff308);
    } else if(u8(a+0x1054)>0 && u8(a+0x1054)<4) {
        p=water_sa_peer(a,true);
        if(p) {
            unsigned generation=u16(record+0x3a),meta=u16(record+0x3c);uint32_t frame_bits=u32(record+0xc);
            float frame=f32(record+0xc);
            /* Native receive still consumes position, inventory and status.
             * Replace extension fields only while the GU request consumer runs. */
            bool was_active=p->active;p->active=true;
            *(uint16_t*)(GB+record+0x38)=SLOT;*(uint16_t*)(GB+record+0x3a)=0;
            *(uint16_t*)(GB+record+0x3c)=0;putf(record+0xc,0);
            original(c,MAIN+0x1ff308);
            p->active=was_active;
            *(uint16_t*)(GB+record+0x38)=(uint16_t)key;*(uint16_t*)(GB+record+0x3a)=(uint16_t)generation;
            *(uint16_t*)(GB+record+0x3c)=(uint16_t)meta;put32(record+0xc,frame_bits);
            /* Native received status wins over an older action record. */
            if(forced(a) || u8(a+0x1054)==0 || u8(a+0x1054)>3 || !private_action(a)) {
                if(p->active)water_sa_peer_release(p);
            } else if(water_sa_peer_apply(p,key,generation,meta,frame))
                *(uint8_t*)(GB+a+0x2505)=2;
            else water_sa_peer_release(p);
        }
    } else original(c,MAIN+0x1ff308);
    active_cpu=old;in_call=nested;
}
static void water_sa_net_tick(void) {
    unsigned key,meta;if(!water_sa_net_snapshot(&key,&meta))return;
    sa_net.elapsed+=f32(s.actor+0x1c);
    if(key==sa_net.key && meta==sa_net.meta && (s.plays&65535)==sa_net.generation && sa_net.elapsed<6)return;
    uint32_t manager=read32(MAIN+0x18571e8),channel=0,flags=0,r=0;
    if(!manager || !invoke(0x2f722c,s.actor,0,0,0,&flags) ||
       (!(flags&4) && (int32_t)u32(s.actor+0x2940)<=0) ||
       !invoke(0x227b3c,manager,(flags&4)?2:1,0,0,&channel) || !channel)return;
    if(invoke((flags&4)?0x1ffd2c:0x1ffc7c,channel,s.actor,0,0,&r)) {
        sa_net.key=key;sa_net.meta=meta;sa_net.generation=s.plays&65535;sa_net.elapsed=0;
    }
}
static void water_sa_net_peer_tick(uint32_t a) {
    WaterSaPeer *p=water_sa_peer(a,false);if(!p || !p->active)return;
    if(forced(a) || u8(a+0x1054)==0 || u8(a+0x1054)>3 || !private_action(a))water_sa_peer_release(p);
    else {
        orientation(a,(int16_t)u16(a+0xfe8));
        /* Received frames seed the native animation clock. Between packets,
         * fire at the same source frame12 as the local terminal update. The
         * per-request latch also suppresses the next packet's replay. */
        if(p->runtime.mode==SA_ACTION && (p->runtime.request==81 || p->runtime.request==82) &&
           !p->runtime.finish_shell_fired && f32(a+0x500)>=12 && !((u8(a+0x4b6)&4)!=0)) {
            Swim local=s;WaterSaRuntime runtime=sa;
            s=(Swim){.actor=a,.actor_valid=true,.swimming=true,.area=u8(a+0x1054)};sa=p->runtime;
            bool ok=water_sa_shell_fire(sa.request==81?3:5);sa.finish_shell_fired=ok;
            p->runtime=sa;s=local;sa=runtime;
            if(!ok)water_sa_peer_release(p);
        }
    }
}
static void water_sa_net_destroy_hook(Cpu *c) {
    uint32_t a=c->r[0];WaterSaPeer *p=water_sa_peer(a,false);
    if(p && p->active) {
        Cpu *old=active_cpu;bool nested=in_call;active_cpu=c;in_call=false;
        water_sa_peer_release(p);active_cpu=old;in_call=nested;
    }
    water_sa_net_forget(a);original(c,MAIN+0x2b2928);
}
