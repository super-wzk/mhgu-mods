/* Native GU room consumer. Source action identities are independent of the
 * bank selected on each console. Position/status remain native record data. */
typedef struct {
    uint32_t actor;bool active;
    unsigned key,generation,common_bank,source_motion;
    WaterLsRuntime runtime;
} WaterLsPeer;
static WaterLsPeer ls_peers[3];
static struct {unsigned key,meta,generation;float elapsed;} ls_net;
static WaterLsPeer *water_ls_peer(uint32_t a,bool create) {
    WaterLsPeer *free_peer=NULL;
    for(unsigned i=0;i<3;i++) {
        if(ls_peers[i].actor==a)return &ls_peers[i];
        if(!ls_peers[i].actor)free_peer=&ls_peers[i];
    }
    if(create && free_peer){free_peer->actor=a;return free_peer;}
    return NULL;
}
static void water_ls_net_reset(void){memset(ls_peers,0,sizeof ls_peers);memset(&ls_net,0,sizeof ls_net);}
static void water_ls_net_forget(uint32_t a){WaterLsPeer *p=water_ls_peer(a,false);if(p)memset(p,0,sizeof *p);}
static bool water_ls_net_remote(uint32_t a) {
    WaterLsPeer *p=water_ls_peer(a,false);
    return p && p->active && !forced(a) && u8(a+0x1054)>0 && u8(a+0x1054)<4;
}
static bool water_ls_net_play(uint32_t a,unsigned motion) {
    WaterLsPeer *p=water_ls_peer(a,false);unsigned bank=motion/1000;
    return p && bank>=8 && bank<16 && (bank==p->common_bank || bank==p->runtime.bank);
}
static unsigned water_ls_net_motion(uint32_t a) {
    WaterLsPeer *p=water_ls_peer(a,false);return p && p->active?p->source_motion:0;
}
/* Private common bank identities. These are source motion numbers, never
 * transmitted private clip numbers. Item and reaction variants share identity
 * and select their equipment event copy using the native logical draw bit. */
static unsigned water_ls_common_source(unsigned clip) {
    if(clip==16)return 316;
    if(clip<=24)return 100+clip;
    if(clip==94)return 115;
    static const unsigned hurt[]={250,251,252,253,255,258,1251,256,257};
    if(clip>=66 && clip<=83)return hurt[(clip-66)%9];
    if(clip>=84 && clip<=87)return (clip&1)?266:265;
    if(clip>=88 && clip<=91)return (clip&1)?264:263;
    if(clip==92 || clip==93)return 262;
    if(clip==51)return 351;if(clip==52)return 352;
    if(clip==53)return 353;if(clip==54)return 354;if(clip==55)return 355;
    if(clip==56)return 356;if(clip==61)return 361;if(clip==62)return 362;
    return 0;
}
static unsigned water_ls_common_clip(unsigned source,bool draw) {
    if(source==316)return 16;
    if(source==115)return 94;
    if(source>=100 && source<=124)return source-100;
    static const unsigned hurt[]={250,251,252,253,255,258,1251,256,257};
    for(unsigned i=0;i<9;i++)if(source==hurt[i])return 66+i+(draw?9:0);
    if(source==265 || source==266)return 84+source-265+(draw?2:0);
    if(source==263 || source==264)return 88+source-263+(draw?2:0);
    if(source==262)return 92+(draw?1:0);
    if(source>=351 && source<=356)return 51+source-351;
    if(source==361 || source==362)return 61+source-361;
    return ~0u;
}
static bool water_ls_net_snapshot(unsigned *key,unsigned *meta) {
    if(!s.actor_valid || !water_ls_type(s.actor) || s.area<1 || s.area>3 ||
       forced(s.actor) || !(s.swimming || s.hurt_active || s.native_item || s.native_carve))return false;
    unsigned mode=ls.mode,identity=ls.request;
    if(mode==LS_OFF) {
        identity=water_ls_common_source(s.clip);if(!identity)return false;
    } else if(mode==LS_IDLE)identity=ls.logical;
    *key=0x8000|(mode<<12)|identity;
    *meta=(u32(s.actor+0x2780)&127)|((u32(s.actor+0x3330)&3)<<7)|
        ((u8(s.actor+0x2749)&1)<<9)|((ls.segment&3)<<10)|((ls.strike&15)<<12);
    return true;
}
static void water_ls_net_pack_hook(Cpu *c) {
    uint32_t record=c->r[0],a=c->r[1];original(c,MAIN+0x1fed90);
    unsigned key,meta;
    if(a!=local_actor || !span(record,0x98) || !water_ls_net_snapshot(&key,&meta))return;
    *(uint16_t*)(GB+record+0x36)=GROUP;*(uint16_t*)(GB+record+0x38)=(uint16_t)key;
    *(uint16_t*)(GB+record+0x3a)=(uint16_t)s.plays;*(uint16_t*)(GB+record+0x3c)=(uint16_t)meta;
    putf(record+0xc,f32(a+0x500));
}
static void water_ls_peer_release(WaterLsPeer *p) {
    water_ls_fx_stop(p->actor);
    Swim local=s;WaterLsRuntime runtime=ls;
    s=(Swim){.actor=p->actor,.actor_valid=true,.swimming=true};ls=p->runtime;
    water_ls_clear_contact();p->runtime=ls;p->active=false;
    s=local;ls=runtime;
}
static unsigned water_ls_peer_motion(unsigned mode,unsigned identity,unsigned segment) {
    if(mode==LS_IDLE)return identity==1050 || identity==1053 || identity==1054 || identity==1055 || identity==1056?identity:0;
    if(mode==LS_DRAW)return identity==2?1051:0;
    if(mode==LS_SHEATHE)return identity==1046?1052:identity==1083?1057:0;
    if(mode==LS_ACTION) {
        const WaterLsRecipe *r=water_ls_recipe(identity);
        return r && segment<r->count?r->segment[segment].motion:0;
    }
    if(mode==LS_EVADE_RECOVERY)return identity==23?1065:identity==24?1067:0;
    if(mode==LS_EVADE)switch(identity) {
        case 23:return 1064;case 24:return 1066;case 25:return 1061;
        case 26:return 1060;case 27:return 1062;case 100:return 1068;case 101:return 1069;
    }
    return 0;
}
static bool water_ls_peer_apply(WaterLsPeer *p,unsigned key,unsigned generation,unsigned meta,float frame) {
    unsigned mode=(key>>12)&7,identity=key&4095,segment=(meta>>10)&3;
    bool drawn=(meta&512)!=0;
    unsigned motion=mode?water_ls_peer_motion(mode,identity,segment):identity;
    unsigned common_clip=mode?~0u:water_ls_common_clip(motion,drawn);
    if(!motion || (!mode && common_clip==~0u))return false;
    Swim local=s;WaterLsRuntime runtime=ls;
    s=(Swim){.actor=p->actor,.actor_valid=true,.swimming=true,.area=u8(p->actor+0x1054),.bank=p->common_bank,.clip=~0u};
    ls=p->runtime;
    bool new_pose=!p->active || p->key!=key || p->generation!=generation;
    bool new_request=new_pose || ls.segment!=segment;
    if(new_request){water_ls_clear_contact();ls.strike=0;}
    bool ok=mode?water_ls_bind():bind_bank();
    water_ls_audio_prewarm(p->actor);water_ls_fx_prewarm();
    p->runtime.bank=ls.bank;p->common_bank=s.bank;
    ls.mode=(WaterLsMode)mode;
    if(ok)ok=water_ls_equipment(drawn);
    /* Native play/contact consumers query the current source identity and
     * spirit grade synchronously. Publish this record before either call. */
    put32(p->actor+0x2780,meta&127);put32(p->actor+0x3330,(meta>>7)&3);
    p->source_motion=motion;p->active=ok;
    if(ok && new_pose) {
        if(mode)ok=water_ls_play(motion,2,frame);
        else ok=play_at(common_clip,2,frame);
    }
    ls.mode=(WaterLsMode)mode;ls.request=identity;ls.segment=segment;
    ls.logical=mode?motion:0;
    if(ok && mode==LS_ACTION) {
        const WaterLsRecipe *r=water_ls_recipe(identity);unsigned cursor=(meta>>12)&15;
        /* The sender's actual event cursor decides which source attack exists.
         * Repeated records cannot reconstruct an already consumed contact. */
        while(ls.strike<cursor && ls.strike<r->strikes) {
            const WaterLsStrike *e=&r->strike[ls.strike++];
            if(e->segment==segment)ok=water_ls_submit(e->row,e->variant) && ok;
        }
    }
    p->runtime=ls;p->common_bank=s.bank;p->source_motion=motion;
    p->key=key;p->generation=generation;p->active=ok;
    s=local;ls=runtime;return ok;
}
static void water_ls_net_receive_hook(Cpu *c) {
    uint32_t record=c->r[0],a=c->r[1];
    if(!quest_active() || a==local_actor || !span(record,0x98) || !span(a,0x3400) || !water_ls_type(a)) {
        original(c,MAIN+0x1ff308);return;
    }
    WaterLsPeer *p=water_ls_peer(a,false);unsigned key=u16(record+0x38);
    Cpu *old=active_cpu;bool nested=in_call;active_cpu=c;in_call=false;
    if(u16(record+0x36)!=GROUP || !(key&0x8000)) {
        if(p && p->active)water_ls_peer_release(p);
        original(c,MAIN+0x1ff308);
    } else if(u8(a+0x1054)>0 && u8(a+0x1054)<4) {
        p=water_ls_peer(a,true);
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
                if(p->active)water_ls_peer_release(p);
            } else if(water_ls_peer_apply(p,key,generation,meta,frame))
                *(uint8_t*)(GB+a+0x2505)=2;
            else water_ls_peer_release(p);
        }
    } else original(c,MAIN+0x1ff308);
    active_cpu=old;in_call=nested;
}
static void water_ls_net_tick(void) {
    unsigned key,meta;if(!water_ls_net_snapshot(&key,&meta))return;
    ls_net.elapsed+=f32(s.actor+0x1c);
    if(key==ls_net.key && meta==ls_net.meta && (s.plays&65535)==ls_net.generation && ls_net.elapsed<6)return;
    uint32_t manager=read32(MAIN+0x18571e8),channel=0,flags=0,r=0;
    if(!manager || !invoke(0x2f722c,s.actor,0,0,0,&flags) ||
       (!(flags&4) && (int32_t)u32(s.actor+0x2940)<=0) ||
       !invoke(0x227b3c,manager,(flags&4)?2:1,0,0,&channel) || !channel)return;
    if(invoke((flags&4)?0x1ffd2c:0x1ffc7c,channel,s.actor,0,0,&r)) {
        ls_net.key=key;ls_net.meta=meta;ls_net.generation=s.plays&65535;ls_net.elapsed=0;
    }
}
static void water_ls_net_peer_tick(uint32_t a) {
    WaterLsPeer *p=water_ls_peer(a,false);if(!p || !p->active)return;
    if(forced(a) || u8(a+0x1054)==0 || u8(a+0x1054)>3 || !private_action(a))water_ls_peer_release(p);
    else orientation(a,(int16_t)u16(a+0xfe8));
}
static bool water_ls_net_hit(Cpu *c) {
    uint32_t a=read32(c->r[13]);WaterLsPeer *p=water_ls_peer(a,false);
    if(a==s.actor || !p || !p->active)return false;
    Swim local=s;WaterLsRuntime runtime=ls;
    s=(Swim){.actor=a,.actor_valid=true,.swimming=true,.area=u8(a+0x1054)};ls=p->runtime;
    water_ls_hit_hook(c);p->runtime=ls;s=local;ls=runtime;return true;
}
static void water_ls_net_destroy_hook(Cpu *c) {
    uint32_t a=c->r[0];WaterLsPeer *p=water_ls_peer(a,false);
    if(p && p->active) {
        Cpu *old=active_cpu;bool nested=in_call;active_cpu=c;in_call=false;
        water_ls_peer_release(p);active_cpu=old;in_call=nested;
    }
    water_ls_net_forget(a);original(c,MAIN+0x2b2928);
}
