/* Existing GU hunter record and room channel, as used by the seven weapons.
 * Body snapshots never emit arrows. Bit13 marks a committed source VOLLEY
 * event sent immediately on the native action channel; bit12 selects arc.
 * Remote factories retain native ownership/contact authority and serials.
 * 38: marker15/common14/source motion0..11;3A: play generation;
 * 3C remains the native actor2522 serial. Charge/drawn use native10 flags;
 * 3A carries play generation8/aim8 inside the private action envelope.
 */
typedef struct {
    uint32_t actor;
    unsigned key,generation,source_motion,common_bank,meta;
    WaterBowMotionRuntime motions;
    uint32_t shots[64];
    unsigned shot_masks[64];
    unsigned shot_count,shot_cursor;
    bool active;
} WaterBowPeer;
static WaterBowPeer bow_peers[3];
static struct {unsigned key,generation,meta;float elapsed;} bow_net;
static unsigned bow_net_firing;
static const WaterBowNativeVolley *bow_net_volley;
static WaterBowPeer *water_bow_peer(uint32_t actor,bool create) {
    WaterBowPeer *free_peer=NULL;
    for(unsigned i=0;i<3;i++) {
        if(bow_peers[i].actor==actor)return &bow_peers[i];
        if(!bow_peers[i].actor)free_peer=&bow_peers[i];
    }
    if(create && free_peer){free_peer->actor=actor;return free_peer;}
    return NULL;
}
static void water_bow_net_reset(void) {
    water_bow_guide_stop(true);
    memset(bow_peers,0,sizeof bow_peers);memset(&bow_net,0,sizeof bow_net);bow_net_firing=0;bow_net_volley=NULL;
}
static bool water_bow_net_remote(uint32_t actor) {
    WaterBowPeer *p=water_bow_peer(actor,false);
    return p && p->active && !forced(actor) && private_action(actor) &&
        u8(actor+0x1054)>0 && u8(actor+0x1054)<4;
}
static unsigned water_bow_net_motion(uint32_t actor) {
    WaterBowPeer *p=water_bow_peer(actor,false);
    return water_bow_net_remote(actor)?p->source_motion:0;
}
static bool water_bow_net_play(uint32_t actor,unsigned motion) {
    WaterBowPeer *p=water_bow_peer(actor,false);unsigned bank=motion/1000;
    return p && bank>=8 && bank<16 && (bank==p->motions.bank || bank==p->common_bank);
}
static void water_bow_peer_release(WaterBowPeer *p) {
    WaterBowMotionRuntime local=bow_motion;bow_motion=p->motions;
    water_bow_motions_stop_aim(p->actor);water_bow_fx_stop(p->actor,0);
    p->motions=bow_motion;p->active=false;bow_motion=local;
}
static void water_bow_net_forget(uint32_t actor) {
    WaterBowPeer *p=water_bow_peer(actor,false);
    if(p){if(p->active)water_bow_peer_release(p);memset(p,0,sizeof *p);}
}
static bool water_bow_net_snapshot(unsigned *key,unsigned *meta) {
    if(!s.actor_valid || !water_bow_type(s.actor) || s.area<1 || s.area>3 ||
       forced(s.actor) || !(s.swimming || s.hurt_active || s.native_item || s.native_carve))return false;
    unsigned motion=water_bow_active()?bow_motion.motion:water_ls_common_source(s.clip);
    if(!motion)return false;
    *key=0x8000|(water_bow_active()?0:0x4000)|motion;
    if(bow_net_firing)*key|=0x2000|(bow_net_firing==3?0x1000:0);
    *meta=(bow.charge.level&3)|((u8(s.actor+0x2749)&1)<<2)|((unsigned)(uint8_t)bow.aim<<8);
    return true;
}
static void water_bow_net_pack_hook(Cpu *c) {
    uint32_t record=c->r[0],actor=c->r[1];original(c,MAIN+0x1fed90);
    unsigned key,meta;
    if(actor!=local_actor || !span(record,0x98) || !water_bow_net_snapshot(&key,&meta))return;
    *(uint16_t*)(GB+record+0x36)=GROUP;*(uint16_t*)(GB+record+0x38)=(uint16_t)key;
    *(uint16_t*)(GB+record+0x3a)=(uint16_t)((s.plays&255)|(meta&0xff00));
    /*1FEE40/1FF530 encode/decode Bow charge in bits4..7;1FF39C
     * consumes drawn bit0. Native3C must reach actor2522 unchanged. */
    put32(record+0x10,(u32(record+0x10)&~0xf1u)|(1u<<(4+(meta&3)))|((meta&4)?1:0));
    putf(record+0xc,f32(actor+0x500));
    if(bow_net_volley) {
        /*1FF070/0D4/0FC write zero to the fourth vector components.
         * Keep native XYZ position/velocity/acceleration intact. The existing
         * private action envelope uses only these three padding words and
         * serial padding3E, restored to zero before the native consumer. */
        static const unsigned padding[]={0x2c,0x4c,0x5c};
        for(unsigned i=0;i<3;i++)putf(record+padding[i],bow_net_volley->anchor[i]);
        *(uint16_t*)(GB+record+0x3e)=(uint16_t)bow_net_volley->mask;
        *(uint16_t*)(GB+record+0x32)=u16(actor+0xfec);
    }
}
static unsigned water_bow_peer_aim_pair(unsigned motion) {
    switch(motion) {
        case 1150:return 1151;case 1154:return 1155;case 1157:return 1158;
        case 1164:return 1165;case 1167:return 1168;
        default:return 0;
    }
}
static bool water_bow_peer_apply(WaterBowPeer *p,unsigned key,unsigned generation,unsigned meta,float frame) {
    unsigned motion=key&2047;key&=~0x3000u;bool common=(key&0x4000)!=0,drawn=(meta&4)!=0;
    unsigned clip=common?water_ls_common_clip(motion,drawn):water_bow_clip(motion);
    if(clip==~0u)return false;
    Swim local=s;WaterBowRuntime runtime=bow;WaterBowMotionRuntime local_motion=bow_motion;
    s=(Swim){.actor=p->actor,.actor_valid=true,.swimming=true,.area=u8(p->actor+0x1054),.bank=p->common_bank,.clip=~0u};
    bow=(WaterBowRuntime){.mode=common?BOW_OFF:BOW_ACTION,.aim=(int8_t)(meta>>8)};
    bow.charge.level=meta&3;bow_motion=p->motions;
    if(!bow_motion.resource){bow_motion.resource=local_motion.resource;bow_motion.validated=local_motion.validated;}
    bool fresh=!p->active || p->key!=key || p->generation!=generation;
    bool ok=common?bind_bank():water_bow_motions_bind(p->actor);
    p->motions=bow_motion;p->common_bank=s.bank;p->source_motion=motion;p->active=ok;
    water_bow_audio_prewarm(p->actor);water_bow_fx_prewarm();
    if(ok)ok=water_bow_equipment(drawn);
    if(ok && fresh)ok=common?play_at(clip,2,frame):water_bow_motions_play(p->actor,motion,2,frame);
    unsigned pair=common?0:water_bow_peer_aim_pair(motion);
    if(ok && pair)ok=water_bow_motions_aim(p->actor,pair,pair+1,bow.aim);
    else if(ok && bow_motion.aim_enabled)water_bow_motions_stop_aim(p->actor);
    p->motions=bow_motion;p->common_bank=s.bank;p->key=key;p->generation=generation;p->meta=meta;p->active=ok;
    s=local;bow=runtime;bow_motion=local_motion;return ok;
}
/* Native1FF160 carries the coating identity,1FF100 the actor random/serial,
 * and1FF078..090 the actual body angles. Receipt of an idle/charge/release
 * animation alone is insufficient to enter this consumer. Inventory belongs
 * exclusively to the sender. Contact authority stays in4A1C00/27BCD0. */
static bool water_bow_net_projectile(WaterBowPeer *p,uint32_t record,unsigned key,unsigned packed,unsigned meta) {
    if(!(key&0x2000) || (key&0x4000))return true;
    uint32_t identity=((uint32_t)u16(record+0x3c)<<8)|(packed&255);
    unsigned seen=64;
    for(unsigned i=0;i<p->shot_count;i++)if(p->shots[i]==identity){seen=i;break;}
    const WaterBowSourceEquipment *equipment=water_bow_equipment_source(p->actor);
    unsigned coating=0,charge=meta&3;WaterBowNativeVolley volley;
    float anchor[]={f32(record+0x2c),f32(record+0x4c),f32(record+0x5c)};
    unsigned mask=u16(record+0x3e)&31;
    if(!mask)return false;
    if(seen<64)mask&=~p->shot_masks[seen];
    if(!mask)return true;
    if(!equipment || !water_bow_source_coating(u16(record+0x6a),&coating))return false;
    bool ok=(key&0x1000)?
        water_bow_native_fire_arc_at(p->actor,equipment->arc,charge,coating,equipment->flags,
            u16(record+0x30),u16(record+0x32),(int8_t)(packed>>8),anchor,&volley):
        water_bow_native_fire_ordinary_at(p->actor,equipment->shot[charge],charge,coating,equipment->flags,
            u16(record+0x30),u16(record+0x32),(int8_t)(packed>>8),anchor,mask,&volley);
    if(volley.created) {
        if(seen==64 && !(key&0x1000))(void)water_bow_fx_release(p->actor);
        if(seen==64) {
            seen=p->shot_cursor;p->shot_cursor=(seen+1)%64;
            if(p->shot_count<64)p->shot_count++;
            p->shots[seen]=identity;p->shot_masks[seen]=0;
        }
        p->shot_masks[seen]|=volley.mask;
    }
    return ok;
}
static void water_bow_net_receive_hook(Cpu *c) {
    uint32_t record=c->r[0],actor=c->r[1];
    if(!quest_active() || actor==local_actor || !span(record,0x98) || !span(actor,0x3400) || !water_bow_type(actor)) {
        original(c,MAIN+0x1ff308);return;
    }
    WaterBowPeer *p=water_bow_peer(actor,false);unsigned key=u16(record+0x38);
    Cpu *old=active_cpu;bool nested=in_call;active_cpu=c;in_call=false;
    if(u16(record+0x36)!=GROUP || !(key&0x8000)) {
        if(p && p->active)water_bow_peer_release(p);
        original(c,MAIN+0x1ff308);
    } else if(u8(actor+0x1054)>0 && u8(actor+0x1054)<4) {
        p=water_bow_peer(actor,true);
        if(p) {
            unsigned packed=u16(record+0x3a),generation=packed&255,charge=0;
            for(unsigned i=0;i<4;i++)if(u32(record+0x10)&(1u<<(4+i)))charge=i;
            unsigned meta=(packed&0xff00)|charge|((u32(record+0x10)&1)?4:0);
            uint32_t frame_bits=u32(record+0xc);
            float frame=f32(record+0xc);bool was_active=p->active;p->active=true;
            static const unsigned padding[]={0x2c,0x4c,0x5c};uint32_t saved_padding[3];
            unsigned mask=u16(record+0x3e);
            for(unsigned i=0;i<3;i++) {
                saved_padding[i]=u32(record+padding[i]);
                if(key&0x2000)put32(record+padding[i],0);
            }
            if(key&0x2000)*(uint16_t*)(GB+record+0x3e)=0;
            *(uint16_t*)(GB+record+0x38)=SLOT;*(uint16_t*)(GB+record+0x3a)=8;
            putf(record+0xc,0);
            original(c,MAIN+0x1ff308);p->active=was_active;
            *(uint16_t*)(GB+record+0x38)=(uint16_t)key;*(uint16_t*)(GB+record+0x3a)=(uint16_t)packed;
            put32(record+0xc,frame_bits);
            for(unsigned i=0;i<3;i++)put32(record+padding[i],saved_padding[i]);
            *(uint16_t*)(GB+record+0x3e)=(uint16_t)mask;
            if(forced(actor) || u8(actor+0x1054)==0 || u8(actor+0x1054)>3 || !private_action(actor)) {
                if(p->active)water_bow_peer_release(p);
            } else if(water_bow_peer_apply(p,key,generation,meta,frame)) {
                *(uint8_t*)(GB+actor+0x2505)=2;
                if(!water_bow_net_projectile(p,record,key,packed,meta))event("water bow remote volley failed");
            }
            else water_bow_peer_release(p);
        } else original(c,MAIN+0x1ff308);
    } else original(c,MAIN+0x1ff308);
    active_cpu=old;in_call=nested;
}
static void water_bow_net_send(unsigned key,unsigned meta) {
    uint32_t manager=read32(MAIN+0x18571e8),channel=0,flags=0,r=0;
    if(!manager || !invoke(0x2f722c,s.actor,0,0,0,&flags) ||
       (!(flags&4) && (int32_t)u32(s.actor+0x2940)<=0) ||
       !invoke(0x227b3c,manager,(flags&4)?2:1,0,0,&channel) || !channel)return;
    if(invoke((flags&4)?0x1ffd2c:0x1ffc7c,channel,s.actor,0,0,&r)) {
        bow_net.key=key;bow_net.meta=meta;bow_net.generation=s.plays&255;bow_net.elapsed=0;
    }
}
static void water_bow_net_fire_event(unsigned mode,const WaterBowNativeVolley *volley) {
    unsigned key,meta;bow_net_firing=mode+1;bow_net_volley=volley;
    if(water_bow_net_snapshot(&key,&meta))water_bow_net_send(key,meta);
    bow_net_firing=0;bow_net_volley=NULL;
}
static void water_bow_net_tick(void) {
    unsigned key,meta;if(!water_bow_net_snapshot(&key,&meta))return;
    bow_net.elapsed+=f32(s.actor+0x1c);
    if(key==bow_net.key && meta==bow_net.meta && (s.plays&255)==bow_net.generation && bow_net.elapsed<6)return;
    water_bow_net_send(key,meta);
}
static void water_bow_net_peer_tick(uint32_t actor) {
    WaterBowPeer *p=water_bow_peer(actor,false);if(!p || !p->active)return;
    if(forced(actor) || u8(actor+0x1054)==0 || u8(actor+0x1054)>3 || !private_action(actor))water_bow_peer_release(p);
    else orientation(actor,(int16_t)u16(actor+0xfe8));
}
