/* Native GU room consumer. Source action identities are independent of the
 * bank selected on each console. Position/status remain native record data. */
typedef struct {
    uint32_t actor;bool active;
    unsigned key,generation,common_bank,source_motion;
    WaterHmRuntime runtime;
} WaterHmPeer;
static WaterHmPeer hm_peers[3];
static struct {unsigned key,meta,generation;float elapsed;} hm_net;
static WaterHmPeer *water_hm_peer(uint32_t a,bool create) {
    WaterHmPeer *free_peer=NULL;
    for(unsigned i=0;i<3;i++) {
        if(hm_peers[i].actor==a)return &hm_peers[i];
        if(!hm_peers[i].actor)free_peer=&hm_peers[i];
    }
    if(create && free_peer){free_peer->actor=a;return free_peer;}
    return NULL;
}
static void water_hm_net_reset(void){memset(hm_peers,0,sizeof hm_peers);memset(&hm_net,0,sizeof hm_net);}
static void water_hm_net_forget(uint32_t a){water_hm_wave_forget(a);WaterHmPeer *p=water_hm_peer(a,false);if(p)memset(p,0,sizeof *p);}
static bool water_hm_net_remote(uint32_t a) {
    WaterHmPeer *p=water_hm_peer(a,false);
    return p && p->active && !forced(a) && u8(a+0x1054)>0 && u8(a+0x1054)<4;
}
static bool water_hm_net_play(uint32_t a,unsigned motion) {
    WaterHmPeer *p=water_hm_peer(a,false);unsigned bank=motion/1000;
    return p && bank>=8 && bank<16 && (bank==p->common_bank || bank==p->runtime.bank);
}
static unsigned water_hm_net_motion(uint32_t a) {
    WaterHmPeer *p=water_hm_peer(a,false);return p && p->active?p->source_motion:0;
}
static bool water_hm_net_snapshot(unsigned *key,unsigned *meta) {
    if(!s.actor_valid || !water_hm_type(s.actor) || s.area<1 || s.area>3 ||
       forced(s.actor) || !(s.swimming || s.hurt_active || s.native_item || s.native_carve))return false;
    unsigned mode=hm.mode,identity=hm.request;
    if(mode==HM_OFF) {
        identity=water_ls_common_source(s.clip);if(!identity)return false;
    } else if(mode==HM_IDLE)identity=hm.logical;
    *key=0x8000|(mode<<12)|identity;
    *meta=(hm.charge.level&255)|((unsigned)hm.wave_fired<<8)|
        ((u8(s.actor+0x2749)&1)<<9)|((hm.segment&3)<<10)|((hm.strike&15)<<12);
    return true;
}
static void water_hm_net_pack_hook(Cpu *c) {
    uint32_t record=c->r[0],a=c->r[1];original(c,MAIN+0x1fed90);
    unsigned key,meta;
    if(a!=local_actor || !span(record,0x98) || !water_hm_net_snapshot(&key,&meta))return;
    *(uint16_t*)(GB+record+0x36)=GROUP;*(uint16_t*)(GB+record+0x38)=(uint16_t)key;
    *(uint16_t*)(GB+record+0x3a)=(uint16_t)s.plays;*(uint16_t*)(GB+record+0x3c)=(uint16_t)meta;
    putf(record+0xc,f32(a+0x500));
}
static void water_hm_peer_release(WaterHmPeer *p) {
    water_hm_fx_stop(p->actor);
    Swim local=s;WaterHmRuntime runtime=hm;
    s=(Swim){.actor=p->actor,.actor_valid=true,.swimming=true};hm=p->runtime;
    water_hm_clear_contact();p->runtime=hm;p->active=false;
    s=local;hm=runtime;
}
static unsigned water_hm_peer_motion(unsigned mode,unsigned identity,unsigned segment) {
    if(mode==HM_IDLE)return identity==1050 || identity==1053 || identity==1054 || identity==1055 || identity==1056?identity:0;
    if(mode==HM_DRAW)return identity==2?1051:0;
    if(mode==HM_SHEATHE)return identity==1046?1052:identity==1083?1057:0;
    if(mode==HM_ACTION) {
        const WaterHmRecipe *r=water_hm_recipe(identity);
        return r && segment<r->count?r->segment[segment].motion:0;
    }
    if(mode==HM_EVADE_RECOVERY)return identity==23?1065:identity==24?1067:0;
    if(mode==HM_EVADE)switch(identity) {
        case 23:return 1064;case 24:return 1066;case 25:return 1061;
        case 26:return 1060;case 27:return 1062;case 100:return 1068;case 101:return 1069;
    }
    return 0;
}
static bool water_hm_peer_apply(WaterHmPeer *p,unsigned key,unsigned generation,unsigned meta,float frame) {
    unsigned mode=(key>>12)&7,identity=key&4095,segment=(meta>>10)&3;
    bool drawn=(meta&512)!=0;
    unsigned motion=mode?water_hm_peer_motion(mode,identity,segment):identity;
    unsigned common_clip=mode?~0u:water_ls_common_clip(motion,drawn);
    if(!motion || (!mode && common_clip==~0u))return false;
    Swim local=s;WaterHmRuntime runtime=hm;
    s=(Swim){.actor=p->actor,.actor_valid=true,.swimming=true,.area=u8(p->actor+0x1054),.bank=p->common_bank,.clip=~0u};
    hm=p->runtime;
    bool new_pose=!p->active || p->key!=key || p->generation!=generation;
    bool new_request=new_pose || hm.segment!=segment;
    if(new_request){water_hm_clear_contact();hm.strike=0;hm.wave_fired=false;}
    bool ok=mode?water_hm_bind():bind_bank();
    water_hm_audio_prewarm(p->actor);water_hm_fx_prewarm();
    p->runtime.bank=hm.bank;p->common_bank=s.bank;
    hm.mode=(WaterHmMode)mode;
    if(ok)ok=water_hm_equipment(drawn);
    /* Native play/contact consumers query the current source identity and
     * Hammer charge level synchronously. Publish this record before either call. */
    hm.charge.level=meta&255;
    p->source_motion=motion;p->active=ok;
    if(ok && new_pose) {
        if(mode)ok=water_hm_play(motion,2,frame);
        else ok=play_at(common_clip,2,frame);
    }
    hm.mode=(WaterHmMode)mode;hm.request=identity;hm.segment=segment;
    hm.logical=mode?motion:0;
    if(ok && mode==HM_ACTION) {
        const WaterHmRecipe *r=water_hm_recipe(identity);unsigned cursor=(meta>>12)&15;
        if(identity==54) {
            if(hm.strike!=cursor && cursor) {
                /* Source1162 loops from38:26 only crosses once;52 repeats. */
                int row=segment?33:cursor==1?34:cursor==2?31:32;
                ok=water_hm_submit(row,0);hm.strike=cursor;
            }
        } else while(hm.strike<cursor && hm.strike<r->strikes) {
            const WaterHmStrike *e=&r->strike[hm.strike++];
            if(e->segment==segment)ok=water_hm_submit(e->row,e->variant) && ok;
        }
    }
    if(ok && mode==HM_ACTION && identity==53 && ((meta&256) || frame>=74))ok=water_hm_wave_fire();
    p->runtime=hm;p->common_bank=s.bank;p->source_motion=motion;
    p->key=key;p->generation=generation;p->active=ok;
    s=local;hm=runtime;return ok;
}
static void water_hm_net_receive_hook(Cpu *c) {
    uint32_t record=c->r[0],a=c->r[1];
    if(!quest_active() || a==local_actor || !span(record,0x98) || !span(a,0x3400) || !water_hm_type(a)) {
        original(c,MAIN+0x1ff308);return;
    }
    WaterHmPeer *p=water_hm_peer(a,false);unsigned key=u16(record+0x38);
    Cpu *old=active_cpu;bool nested=in_call;active_cpu=c;in_call=false;
    if(u16(record+0x36)!=GROUP || !(key&0x8000)) {
        if(p && p->active)water_hm_peer_release(p);
        original(c,MAIN+0x1ff308);
    } else if(u8(a+0x1054)>0 && u8(a+0x1054)<4) {
        p=water_hm_peer(a,true);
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
                if(p->active)water_hm_peer_release(p);
            } else if(water_hm_peer_apply(p,key,generation,meta,frame))
                *(uint8_t*)(GB+a+0x2505)=2;
            else water_hm_peer_release(p);
        }
    } else original(c,MAIN+0x1ff308);
    active_cpu=old;in_call=nested;
}
static void water_hm_net_tick(void) {
    unsigned key,meta;if(!water_hm_net_snapshot(&key,&meta))return;
    hm_net.elapsed+=f32(s.actor+0x1c);
    if(key==hm_net.key && meta==hm_net.meta && (s.plays&65535)==hm_net.generation && hm_net.elapsed<6)return;
    uint32_t manager=read32(MAIN+0x18571e8),channel=0,flags=0,r=0;
    if(!manager || !invoke(0x2f722c,s.actor,0,0,0,&flags) ||
       (!(flags&4) && (int32_t)u32(s.actor+0x2940)<=0) ||
       !invoke(0x227b3c,manager,(flags&4)?2:1,0,0,&channel) || !channel)return;
    if(invoke((flags&4)?0x1ffd2c:0x1ffc7c,channel,s.actor,0,0,&r)) {
        hm_net.key=key;hm_net.meta=meta;hm_net.generation=s.plays&65535;hm_net.elapsed=0;
    }
}
static void water_hm_net_peer_tick(uint32_t a) {
    WaterHmPeer *p=water_hm_peer(a,false);if(!p || !p->active)return;
    if(forced(a) || u8(a+0x1054)==0 || u8(a+0x1054)>3 || !private_action(a))water_hm_peer_release(p);
    else orientation(a,(int16_t)u16(a+0xfe8));
}
static void water_hm_net_destroy_hook(Cpu *c) {
    uint32_t a=c->r[0];WaterHmPeer *p=water_hm_peer(a,false);
    if(p && p->active) {
        Cpu *old=active_cpu;bool nested=in_call;active_cpu=c;in_call=false;
        water_hm_peer_release(p);active_cpu=old;in_call=nested;
    }
    water_hm_net_forget(a);original(c,MAIN+0x2b2928);
}
