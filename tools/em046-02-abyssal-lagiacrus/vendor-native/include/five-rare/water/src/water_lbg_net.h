/* Existing hunter action channel. Keys carry JP logical motions, never local
 * bank/clip numbers. Native3C (actor2522) remains intact. Only the existing
 * private envelope's3E and vector padding2C/4C/5C carry extra data.
 * A pose cannot create a bullet; a committed fire event re-enters GU1193FFC
 * once, without1194458. Native serial/contact/children/authority stay native. */
typedef struct {
    uint32_t actor;bool active;
    unsigned key,generation,common_bank,source_motion;
    WaterLbgRuntime runtime;
    uint32_t shots[64];unsigned shot_count,shot_cursor;
} WaterLbgPeer;
static WaterLbgPeer lbg_peers[3];
static struct {unsigned key,meta,generation;float elapsed;} lbg_net;
static bool lbg_net_firing;
static unsigned lbg_net_shell;
static float lbg_net_scale;
static bool lbg_net_first;
static WaterLbgPeer *water_lbg_peer(uint32_t actor,bool create) {
    WaterLbgPeer *free_peer=NULL;
    for(unsigned i=0;i<3;i++) {
        if(lbg_peers[i].actor==actor)return &lbg_peers[i];
        if(!lbg_peers[i].actor)free_peer=&lbg_peers[i];
    }
    if(create && free_peer){free_peer->actor=actor;return free_peer;}
    return NULL;
}
static void water_lbg_net_reset(void) {
    memset(lbg_peers,0,sizeof lbg_peers);memset(&lbg_net,0,sizeof lbg_net);
    lbg_net_firing=false;
}
static bool water_lbg_net_remote(uint32_t actor) {
    WaterLbgPeer *p=water_lbg_peer(actor,false);
    return p && p->active && !forced(actor) && private_action(actor) &&
        u8(actor+0x1054)>0 && u8(actor+0x1054)<4;
}
static unsigned water_lbg_net_motion(uint32_t actor) {
    WaterLbgPeer *p=water_lbg_peer(actor,false);
    return water_lbg_net_remote(actor)?p->source_motion:0;
}
static bool water_lbg_net_play(uint32_t actor,unsigned motion) {
    WaterLbgPeer *p=water_lbg_peer(actor,false);unsigned bank=motion/1000;
    return p && bank>=8 && bank<16 && (bank==p->runtime.bank || bank==p->common_bank);
}
static void water_lbg_peer_release(WaterLbgPeer *p) {
    Swim local=s;WaterLbgRuntime runtime=lbg;
    s=(Swim){.actor=p->actor,.actor_valid=true,.swimming=true};lbg=p->runtime;
    water_lbg_cancel();p->runtime=lbg;p->active=false;
    s=local;lbg=runtime;
}
static void water_lbg_net_forget(uint32_t actor) {
    WaterLbgPeer *p=water_lbg_peer(actor,false);if(p)memset(p,0,sizeof *p);
}
static const float water_lbg_net_rates[]={1,1.25f,.75f,1.4f,.7f,.56f,.42000001668930054f};
static bool water_lbg_net_snapshot(unsigned *key,unsigned *meta) {
    if(!s.actor_valid || !water_lbg_type(s.actor) || s.area<1 || s.area>3 ||
       forced(s.actor) || !(s.swimming || s.hurt_active || s.native_item || s.native_carve))return false;
    bool common=!water_lbg_active();
    unsigned motion=common?water_ls_common_source(s.clip):lbg.logical;
    if(!motion)return false;
    unsigned rate=0;float speed=f32(s.actor+0x50c);
    for(unsigned i=0;i<sizeof water_lbg_net_rates/sizeof *water_lbg_net_rates;i++)
        if(speed==water_lbg_net_rates[i])rate=i;
    *key=0x8000|(common?0x4000:0)|(lbg_net_firing?0x2000:0)|motion;
    *meta=(uint8_t)lbg.aim_tilt|((unsigned)lbg.precision.active<<8)|(rate<<9);
    return true;
}
static void water_lbg_net_pack_hook(Cpu *c) {
    uint32_t record=c->r[0],actor=c->r[1];original(c,MAIN+0x1fed90);
    unsigned key,meta;
    if(actor!=local_actor || !span(record,0x98) || !water_lbg_net_snapshot(&key,&meta))return;
    *(uint16_t*)(GB+record+0x36)=GROUP;*(uint16_t*)(GB+record+0x38)=(uint16_t)key;
    *(uint16_t*)(GB+record+0x3a)=(uint16_t)s.plays;
    *(uint16_t*)(GB+record+0x3e)=(uint16_t)meta;
    putf(record+0xc,f32(actor+0x500));
    if(lbg_net_firing) {
        put32(record+0x2c,lbg_net_shell);putf(record+0x4c,lbg_net_scale);
        put32(record+0x5c,lbg_net_first);
    }
}
static unsigned water_lbg_peer_pair(unsigned motion) {
    switch(motion) {
    case 1050:return 1080;case 1150:return 1151;case 1154:return 1155;
    case 1157:return 1158;case 1153:return 1163;case 1161:return 1165;
    case 1188:return 1189;case 1191:return 1192;case 1194:return 1195;
    case 1197:return 1198;
    default:return 0;
    }
}
static bool water_lbg_peer_apply(WaterLbgPeer *p,unsigned key,unsigned generation,
    unsigned meta,bool drawn,float frame) {
    key&=~0x2000u;bool common=(key&0x4000)!=0;unsigned motion=key&2047;
    unsigned clip=common?water_ls_common_clip(motion,drawn):water_bowgun_clip(p->actor,motion);
    unsigned rate=(meta>>9)&7;
    if(clip==~0u || rate>=sizeof water_lbg_net_rates/sizeof *water_lbg_net_rates)return false;
    Swim local=s;WaterLbgRuntime runtime=lbg;
    s=(Swim){.actor=p->actor,.actor_valid=true,.swimming=true,.area=u8(p->actor+0x1054),
        .bank=p->common_bank,.clip=~0u};lbg=p->runtime;
    bool fresh=!p->active || p->key!=key || p->generation!=generation;
    bool ok=common?bind_bank():water_lbg_bind();
    p->runtime.bank=lbg.bank;p->common_bank=s.bank;p->source_motion=motion;p->active=ok;
    if(water_hbg_type(p->actor))water_hbg_audio_prewarm(p->actor);else water_lbg_audio_prewarm(p->actor);
    uint32_t fn=read32(read32(p->actor)+0x46c),r=0,args[]={p->actor,drawn};
    if(ok)ok=fn && call(fn,args,2,NULL,0,&r);
    lbg.mode=common?LBG_OFF:LBG_ACTION;lbg.aim_tilt=(int8_t)meta;
    lbg.precision.active=(meta&256)!=0;
    if(ok && fresh) {
        water_lbg_melee_clear();
        ok=common?play_at(clip,2,frame):water_lbg_play(motion,2,frame,water_lbg_net_rates[rate]);
        if(ok && !common && motion==1162)ok=water_lbg_melee_submit();
    }
    unsigned pair=common?0:water_lbg_peer_pair(motion);
    if(ok && pair)ok=water_lbg_overlay(pair,pair+1);
    else if(ok && lbg.overlay_owned){ok=water_lbg_overlay_weights(1,0);lbg.overlay_owned=false;}
    p->runtime=lbg;p->common_bank=s.bank;p->key=key;p->generation=generation;p->active=ok;
    s=local;lbg=runtime;return ok;
}
static bool water_lbg_net_projectile(WaterLbgPeer *p,uint32_t record,unsigned generation) {
    uint32_t identity=((uint32_t)u16(record+0x3c)<<16)|generation;
    for(unsigned i=0;i<p->shot_count;i++)if(p->shots[i]==identity)return true;
    unsigned shell=u32(record+0x2c);float scale=f32(record+0x4c);
    /* The producer's shell domain is independent of selected config. A GU
     * config can map to a different shell; never reverse-map an ambiguous ID. */
    bool known=false;
    for(unsigned i=0;i<74;i++)if(water_lbg_gu_shell[i]==shell)known=true;
    if(!known || !isfinite(scale))return false;
    Swim local=s;WaterLbgRuntime runtime=lbg;
    s=(Swim){.actor=p->actor,.actor_valid=true,.swimming=true,.area=u8(p->actor+0x1054)};
    lbg=p->runtime;
    bool ok=water_bowgun_native_submit(p->actor,shell,scale,u32(record+0x5c)!=0);
    p->runtime=lbg;s=local;lbg=runtime;
    if(ok) {
        p->shots[p->shot_cursor]=identity;p->shot_cursor=(p->shot_cursor+1)%64;
        if(p->shot_count<64)p->shot_count++;
    }
    return ok;
}
static void water_lbg_net_receive_hook(Cpu *c) {
    uint32_t record=c->r[0],actor=c->r[1];
    if(!quest_active() || actor==local_actor || !span(record,0x98) || !span(actor,0x3400) || !water_lbg_type(actor)) {
        original(c,MAIN+0x1ff308);return;
    }
    WaterLbgPeer *p=water_lbg_peer(actor,false);unsigned key=u16(record+0x38);
    Cpu *old=active_cpu;bool nested=in_call;active_cpu=c;in_call=false;
    if(u16(record+0x36)!=GROUP || !(key&0x8000)) {
        if(p && p->active)water_lbg_peer_release(p);
        original(c,MAIN+0x1ff308);
    } else if(u8(actor+0x1054)>0 && u8(actor+0x1054)<4 && (p=water_lbg_peer(actor,true))) {
        unsigned generation=u16(record+0x3a),meta=u16(record+0x3e);
        uint32_t frame_bits=u32(record+0xc),saved[3];float frame=f32(record+0xc);
        static const unsigned padding[]={0x2c,0x4c,0x5c};
        bool drawn=(u32(record+0x10)&1)!=0,was_active=p->active;p->active=true;
        for(unsigned i=0;i<3;i++){saved[i]=u32(record+padding[i]);put32(record+padding[i],0);}
        *(uint16_t*)(GB+record+0x38)=SLOT;*(uint16_t*)(GB+record+0x3a)=0;
        *(uint16_t*)(GB+record+0x3e)=0;putf(record+0xc,0);
        original(c,MAIN+0x1ff308);p->active=was_active;
        *(uint16_t*)(GB+record+0x38)=(uint16_t)key;*(uint16_t*)(GB+record+0x3a)=(uint16_t)generation;
        *(uint16_t*)(GB+record+0x3e)=(uint16_t)meta;put32(record+0xc,frame_bits);
        for(unsigned i=0;i<3;i++)put32(record+padding[i],saved[i]);
        if(forced(actor) || !private_action(actor) || !u8(actor+0x1054) || u8(actor+0x1054)>3) {
            if(p->active)water_lbg_peer_release(p);
        } else if(water_lbg_peer_apply(p,key,generation,meta,drawn,frame)) {
            *(uint8_t*)(GB+actor+0x2505)=2;
            if((key&0x2000) && !(key&0x4000) && !water_lbg_net_projectile(p,record,generation))
                event("water lbg remote native shot failed");
        } else water_lbg_peer_release(p);
    } else original(c,MAIN+0x1ff308);
    active_cpu=old;in_call=nested;
}
static void water_lbg_net_send(unsigned key,unsigned meta) {
    uint32_t manager=read32(MAIN+0x18571e8),channel=0,flags=0,r=0;
    if(!manager || !invoke(0x2f722c,s.actor,0,0,0,&flags) ||
       (!(flags&4) && (int32_t)u32(s.actor+0x2940)<=0) ||
       !invoke(0x227b3c,manager,(flags&4)?2:1,0,0,&channel) || !channel)return;
    if(invoke((flags&4)?0x1ffd2c:0x1ffc7c,channel,s.actor,0,0,&r)) {
        lbg_net.key=key;lbg_net.meta=meta;lbg_net.generation=s.plays&65535;lbg_net.elapsed=0;
    }
}
static void water_lbg_net_fire_event(unsigned config,float scale,bool first) {
    unsigned key,meta;lbg_net_firing=true;lbg_net_shell=water_lbg_gu_shell[config];
    lbg_net_scale=scale;lbg_net_first=first;
    if(water_lbg_net_snapshot(&key,&meta))water_lbg_net_send(key,meta);
    lbg_net_firing=false;
}
static void water_lbg_net_tick(void) {
    unsigned key,meta;if(!water_lbg_net_snapshot(&key,&meta))return;
    lbg_net.elapsed+=f32(s.actor+0x1c);
    if(key==lbg_net.key && meta==lbg_net.meta && (s.plays&65535)==lbg_net.generation && lbg_net.elapsed<6)return;
    water_lbg_net_send(key,meta);
}
static void water_lbg_net_peer_tick(uint32_t actor) {
    WaterLbgPeer *p=water_lbg_peer(actor,false);if(!p || !p->active)return;
    if(forced(actor) || !private_action(actor) || !u8(actor+0x1054) || u8(actor+0x1054)>3)water_lbg_peer_release(p);
    else {
        p->runtime.part_previous=p->runtime.previous;p->runtime.previous=f32(actor+0x500);
        orientation(actor,(int16_t)u16(actor+0xfe8));
    }
}
