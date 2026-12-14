/* Type3 extension of the existing GU native record; no new hooks. */
/* Native GU room consumer. Source action identities are independent of the
 * bank selected on each console. Position/status remain native record data. */
typedef struct {
    uint32_t actor;bool active;
    unsigned key,generation,common_bank,source_motion,contact;
    WaterLanceRuntime runtime;
} WaterLancePeer;
static WaterLancePeer lance_peers[3];
static struct {unsigned key,meta,generation;float elapsed;} lance_net;
static WaterLancePeer *water_lance_peer(uint32_t a,bool create) {
    WaterLancePeer *free_peer=NULL;
    for(unsigned i=0;i<3;i++) {
        if(lance_peers[i].actor==a)return &lance_peers[i];
        if(!lance_peers[i].actor)free_peer=&lance_peers[i];
    }
    if(create && free_peer){free_peer->actor=a;return free_peer;}
    return NULL;
}
static void water_lance_net_reset(void){memset(lance_peers,0,sizeof lance_peers);memset(&lance_net,0,sizeof lance_net);}
static void water_lance_net_forget(uint32_t a){WaterLancePeer *p=water_lance_peer(a,false);if(p)memset(p,0,sizeof *p);}
static bool water_lance_net_remote(uint32_t a) {
    WaterLancePeer *p=water_lance_peer(a,false);
    return p && p->active && !forced(a) && u8(a+0x1054)>0 && u8(a+0x1054)<4;
}
static bool water_lance_net_play(uint32_t a,unsigned motion) {
    WaterLancePeer *p=water_lance_peer(a,false);unsigned bank=motion/1000;
    return p && bank>=8 && bank<16 && (bank==p->common_bank || bank==p->runtime.bank);
}
static unsigned water_lance_net_motion(uint32_t a) {
    WaterLancePeer *p=water_lance_peer(a,false);return p && p->active?p->source_motion:0;
}
/* Private common bank identities. These are source motion numbers, never
 * transmitted private clip numbers. Item and reaction variants share identity
 * and select their equipment event copy using the native logical draw bit. */
static bool water_lance_net_snapshot(unsigned *key,unsigned *meta) {
    if(!s.actor_valid || !water_lance_type(s.actor) || s.area<1 || s.area>3 ||
       forced(s.actor) || !(s.swimming || s.hurt_active || s.native_item || s.native_carve))return false;
    unsigned mode=lance.mode,identity=lance.request;
    if(mode==LANCE_OFF) {
        identity=water_ls_common_source(water_gl_hurt_original(s.clip));if(!identity)return false;
    } else if(mode==LANCE_IDLE)identity=lance.logical;
    else if(mode==LANCE_GUARD_IMPACT)identity=lance.guard_slot;
    else if(mode>=LANCE_GUARD_START)identity=lance.logical;
    *key=0x8000|(mode<<11)|identity;
    *meta=(lance.contact_serial&511)|((u8(s.actor+0x2749)&1)<<9)|
        ((lance.segment&1)<<10)|(lance.overlay_owned?2048:0)|((lance.strike&15)<<12);
    return true;
}
static void water_lance_net_pack_hook(Cpu *c) {
    uint32_t record=c->r[0],a=c->r[1];original(c,MAIN+0x1fed90);
    unsigned key,meta;
    if(a!=local_actor || !span(record,0x98) || !water_lance_net_snapshot(&key,&meta))return;
    *(uint16_t*)(GB+record+0x36)=GROUP;*(uint16_t*)(GB+record+0x38)=(uint16_t)key;
    *(uint16_t*)(GB+record+0x3a)=(uint16_t)s.plays;*(uint16_t*)(GB+record+0x3c)=(uint16_t)meta;
    putf(record+0xc,f32(a+0x500));
}
static void water_lance_peer_release(WaterLancePeer *p) {
    water_lance_fx_stop(p->actor);
    Swim local=s;WaterLanceRuntime runtime=lance;
    s=(Swim){.actor=p->actor,.actor_valid=true,.swimming=true};lance=p->runtime;
    water_lance_clear_contact();(void)water_lance_guard_clear();p->runtime=lance;p->active=false;
    s=local;lance=runtime;
}
static unsigned water_lance_peer_motion(unsigned mode,unsigned identity,unsigned segment) {
    if(mode==LANCE_IDLE)return identity==1050 || identity==1053 || identity==1054 || identity==1055 || identity==1056?identity:0;
    if(mode==LANCE_DRAW)return identity==2?1051:0;
    if(mode==LANCE_SHEATHE)return identity==1046?1052:identity==1083?1057:0;
    if(mode==LANCE_ACTION) {
        const WaterLanceRecipe *r=water_lance_recipe(identity);
        return r && segment<r->count?r->segment[segment].motion:0;
    }
    if(mode==LANCE_GUARD_START)return identity==1070?1070:1054;
    if(mode==LANCE_GUARD)return 1055;
    if(mode==LANCE_GUARD_END)return 1056;
    if(mode==LANCE_GUARD_SWIM)return 1059;
    if(mode==LANCE_GUARD_IMPACT)return identity==3?1261:1262;
    if(mode==LANCE_EVADE && identity>=140 && identity<=149) {
        unsigned v=identity==149?2:(identity-140)%3;return v==0?1061:v==1?1060:1062;
    }
    if(mode==LANCE_EVADE_RECOVERY)return identity==23?1065:identity==24?1067:0;
    if(mode==LANCE_EVADE)switch(identity) {
        case 23:return 1064;case 24:return 1066;case 25:return 1061;
        case 26:return 1060;case 27:return 1062;case 100:return 1068;case 101:return 1069;
    }
    return 0;
}
static bool water_lance_peer_apply(WaterLancePeer *p,unsigned key,unsigned generation,unsigned meta,float frame) {
    unsigned mode=(key>>11)&15,identity=key&2047,segment=(meta>>10)&1;
    bool drawn=(meta&512)!=0;
    unsigned motion=mode?water_lance_peer_motion(mode,identity,segment):identity;
    unsigned common_clip=mode?~0u:water_ls_common_clip(motion,drawn);
    if(!mode && common_clip!=~0u)common_clip=water_gl_hurt_clip(common_clip);
    if(!motion || (!mode && common_clip==~0u))return false;
    Swim local=s;WaterLanceRuntime runtime=lance;
    s=(Swim){.actor=p->actor,.actor_valid=true,.swimming=true,.area=u8(p->actor+0x1054),.bank=p->common_bank,.clip=~0u};
    lance=p->runtime;
    bool new_pose=!p->active || p->key!=key || p->generation!=generation;
    bool new_request=new_pose || lance.segment!=segment;
    bool ok=true;
    if(new_request){water_lance_clear_contact();ok=water_lance_guard_clear();lance.strike=0;}
    if(ok)ok=mode?water_lance_bind():bind_bank();
    
    p->runtime.bank=lance.bank;p->common_bank=s.bank;
    lance.mode=(WaterLanceMode)mode;
    if(ok)ok=water_lance_equipment(drawn);
    /* Native play/contact consumers query the current source identity and
     * spirit grade synchronously. Publish this record before either call. */
    p->source_motion=motion;p->active=ok;
    if(ok && new_pose) {
        if(mode)ok=water_lance_play(motion,2,frame);
        else ok=play_at(common_clip,2,frame);
    }
    lance.mode=(WaterLanceMode)mode;lance.request=identity;lance.segment=segment;
    lance.logical=mode?motion:0;
    if(ok && mode==LANCE_ACTION) {
        const WaterLanceRecipe *r=water_lance_recipe(identity);unsigned cursor=(meta>>12)&15;
        /* The sender's actual event cursor decides which source attack exists.
         * Repeated records cannot reconstruct an already consumed contact. */
        while(lance.strike<cursor && lance.strike<r->strikes) {
            const WaterLanceStrike *e=&r->strike[lance.strike++];
            if(e->segment==segment)ok=water_lance_submit(e->row,e->variant) && ok;
        }
    }
    if(ok && mode==LANCE_ACTION && (identity==52 || identity==53) && motion==1152 &&
       lance.strike==((meta>>12)&15) && !new_request && (meta&511)!=p->contact)ok=water_lance_submit(20,2);
    p->contact=meta&511;
    if(ok && mode==LANCE_ACTION && identity==47 && (meta&2048) && !lance.overlay_owned)
        ok=water_lance_guard_overlay();
    p->runtime=lance;p->common_bank=s.bank;p->source_motion=motion;
    p->key=key;p->generation=generation;p->active=ok;
    s=local;lance=runtime;return ok;
}
static void water_lance_net_receive_hook(Cpu *c) {
    uint32_t record=c->r[0],a=c->r[1];
    if(!quest_active() || a==local_actor || !span(record,0x98) || !span(a,0x3400) || !water_lance_type(a)) {
        original(c,MAIN+0x1ff308);return;
    }
    WaterLancePeer *p=water_lance_peer(a,false);unsigned key=u16(record+0x38);
    Cpu *old=active_cpu;bool nested=in_call;active_cpu=c;in_call=false;
    if(u16(record+0x36)!=GROUP || !(key&0x8000)) {
        if(p && p->active)water_lance_peer_release(p);
        original(c,MAIN+0x1ff308);
    } else if(u8(a+0x1054)>0 && u8(a+0x1054)<4) {
        p=water_lance_peer(a,true);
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
                if(p->active)water_lance_peer_release(p);
            } else if(water_lance_peer_apply(p,key,generation,meta,frame))
                *(uint8_t*)(GB+a+0x2505)=2;
            else water_lance_peer_release(p);
        }
    } else original(c,MAIN+0x1ff308);
    active_cpu=old;in_call=nested;
}
static void water_lance_net_tick(void) {
    unsigned key,meta;if(!water_lance_net_snapshot(&key,&meta))return;
    lance_net.elapsed+=f32(s.actor+0x1c);
    if(key==lance_net.key && meta==lance_net.meta && (s.plays&65535)==lance_net.generation && lance_net.elapsed<6)return;
    uint32_t manager=read32(MAIN+0x18571e8),channel=0,flags=0,r=0;
    if(!manager || !invoke(0x2f722c,s.actor,0,0,0,&flags) ||
       (!(flags&4) && (int32_t)u32(s.actor+0x2940)<=0) ||
       !invoke(0x227b3c,manager,(flags&4)?2:1,0,0,&channel) || !channel)return;
    if(invoke((flags&4)?0x1ffd2c:0x1ffc7c,channel,s.actor,0,0,&r)) {
        lance_net.key=key;lance_net.meta=meta;lance_net.generation=s.plays&65535;lance_net.elapsed=0;
    }
}
static void water_lance_net_peer_tick(uint32_t a) {
    WaterLancePeer *p=water_lance_peer(a,false);if(!p || !p->active)return;
    if(forced(a) || u8(a+0x1054)==0 || u8(a+0x1054)>3 || !private_action(a))water_lance_peer_release(p);
    else orientation(a,(int16_t)u16(a+0xfe8));
}
static void water_lance_net_destroy_hook(Cpu *c) {
    uint32_t a=c->r[0];WaterLancePeer *p=water_lance_peer(a,false);
    if(p && p->active) {
        Cpu *old=active_cpu;bool nested=in_call;active_cpu=c;in_call=false;
        water_lance_peer_release(p);active_cpu=old;in_call=nested;
    }
    water_lance_net_forget(a);original(c,MAIN+0x2b2928);
}
