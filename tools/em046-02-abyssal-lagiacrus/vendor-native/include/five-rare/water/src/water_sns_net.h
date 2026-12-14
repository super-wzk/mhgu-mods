/* Native GU room consumer. Source action identities are independent of the
 * bank selected on each console. Position/status remain native record data. */
typedef struct {
    uint32_t actor;bool active;
    unsigned key,generation,common_bank,source_motion;
    WaterSnsRuntime runtime;
} WaterSnsPeer;
static WaterSnsPeer sns_peers[3];
static struct {unsigned key,meta,generation;float elapsed;} sns_net;
static WaterSnsPeer *water_sns_peer(uint32_t a,bool create) {
    WaterSnsPeer *free_peer=NULL;
    for(unsigned i=0;i<3;i++) {
        if(sns_peers[i].actor==a)return &sns_peers[i];
        if(!sns_peers[i].actor)free_peer=&sns_peers[i];
    }
    if(create && free_peer){free_peer->actor=a;return free_peer;}
    return NULL;
}
static void water_sns_net_reset(void){memset(sns_peers,0,sizeof sns_peers);memset(&sns_net,0,sizeof sns_net);}
static void water_sns_net_forget(uint32_t a){WaterSnsPeer *p=water_sns_peer(a,false);if(p)memset(p,0,sizeof *p);}
static bool water_sns_net_remote(uint32_t a) {
    WaterSnsPeer *p=water_sns_peer(a,false);
    return p && p->active && !forced(a) && u8(a+0x1054)>0 && u8(a+0x1054)<4;
}
static bool water_sns_net_play(uint32_t a,unsigned motion) {
    WaterSnsPeer *p=water_sns_peer(a,false);unsigned bank=motion/1000;
    return p && bank>=8 && bank<16 && (bank==p->common_bank || bank==p->runtime.bank);
}
static unsigned water_sns_net_motion(uint32_t a) {
    WaterSnsPeer *p=water_sns_peer(a,false);return p && p->active?p->source_motion:0;
}
/* Private common bank identities. These are source motion numbers, never
 * transmitted private clip numbers. Item and reaction variants share identity
 * and select their equipment event copy using the native logical draw bit. */
static unsigned water_sns_common_source(unsigned clip) {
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
static unsigned water_sns_common_clip(unsigned source,bool draw) {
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
static bool water_sns_net_snapshot(unsigned *key,unsigned *meta) {
    if(!s.actor_valid || !water_sns_type(s.actor) || s.area<1 || s.area>3 ||
       forced(s.actor) || !(s.swimming || s.hurt_active || s.native_item || s.native_carve))return false;
    unsigned mode=sns.mode,identity=sns.request;
    if(mode==SNS_OFF) {
        identity=water_sns_common_source(s.clip);if(!identity)return false;
    } else if(mode==SNS_IDLE)identity=sns.logical;
    *key=0x8000|(mode<<12)|identity;
    *meta=
        ((u8(s.actor+0x2749)&1)<<9)|((sns.segment&3)<<10)|((sns.strike&15)<<12);
    return true;
}
static void water_sns_net_pack_hook(Cpu *c) {
    uint32_t record=c->r[0],a=c->r[1];original(c,MAIN+0x1fed90);
    unsigned key,meta;
    if(a!=local_actor || !span(record,0x98) || !water_sns_net_snapshot(&key,&meta))return;
    *(uint16_t*)(GB+record+0x36)=GROUP;*(uint16_t*)(GB+record+0x38)=(uint16_t)key;
    *(uint16_t*)(GB+record+0x3a)=(uint16_t)s.plays;*(uint16_t*)(GB+record+0x3c)=(uint16_t)meta;
    putf(record+0xc,f32(a+0x500));
}
static void water_sns_peer_release(WaterSnsPeer *p) {
    water_sns_fx_stop(p->actor);
    Swim local=s;WaterSnsRuntime runtime=sns;
    s=(Swim){.actor=p->actor,.actor_valid=true,.swimming=true};sns=p->runtime;
    water_sns_clear_contact();p->runtime=sns;p->active=false;
    s=local;sns=runtime;
}
static unsigned water_sns_peer_motion(unsigned mode,unsigned identity,unsigned segment) {
    if(mode==SNS_IDLE)return identity==1050 || identity==1053 || identity==1054 || identity==1055 || identity==1056?identity:0;
    if(mode==SNS_DRAW)return identity==2?1051:0;
    if(mode==SNS_SHEATHE)return identity==1046?1052:identity==1083?1057:0;
    if(mode==SNS_ACTION) {
        const WaterSnsRecipe *r=water_sns_recipe(identity);
        return r && segment<r->count?r->segment[segment].motion:0;
    }
    if(mode==SNS_GUARD)switch(identity){case 6:return 1054;case 7:case 19:return 1055;case 8:return 1056;case 12:return 1070;case 9:return 1261;case 10:return 1263;case 11:case 17:return 1262;default:return 0;}
    if(mode==SNS_EVADE_RECOVERY)return identity==23?1065:identity==24?1067:0;
    if(mode==SNS_EVADE)switch(identity) {
        case 23:return 1064;case 24:return 1066;case 25:return 1061;
        case 26:return 1060;case 27:return 1062;case 100:return 1068;case 101:return 1069;
    }
    return 0;
}
static bool water_sns_peer_apply(WaterSnsPeer *p,unsigned key,unsigned generation,unsigned meta,float frame) {
    unsigned mode=(key>>12)&7,identity=key&4095,segment=(meta>>10)&3;
    bool drawn=(meta&512)!=0;
    unsigned motion=mode?water_sns_peer_motion(mode,identity,segment):identity;
    unsigned common_clip=mode?~0u:water_sns_common_clip(motion,drawn);
    if(!motion || (!mode && common_clip==~0u))return false;
    Swim local=s;WaterSnsRuntime runtime=sns;
    s=(Swim){.actor=p->actor,.actor_valid=true,.swimming=true,.area=u8(p->actor+0x1054),.bank=p->common_bank,.clip=~0u};
    sns=p->runtime;
    bool new_pose=!p->active || p->key!=key || p->generation!=generation;
    bool new_request=new_pose || sns.segment!=segment;
    if(new_request){water_sns_clear_contact();sns.strike=0;}
    bool ok=mode?water_sns_bind():bind_bank();
    water_sns_audio_prewarm(p->actor);water_sns_fx_prewarm();
    p->runtime.bank=sns.bank;p->common_bank=s.bank;
    sns.mode=(WaterSnsMode)mode;
    if(ok)ok=water_sns_equipment(drawn);
    /* Native play/contact consumers query the current source identity and
     * spirit grade synchronously. Publish this record before either call. */

    p->source_motion=motion;p->active=ok;
    if(ok && new_pose) {
        if(mode)ok=water_sns_play(motion,2,frame);
        else ok=play_at(common_clip,2,frame);
    }
    sns.mode=(WaterSnsMode)mode;sns.request=identity;sns.segment=segment;
    sns.logical=mode?motion:0;
    if(ok && mode==SNS_ACTION) {
        const WaterSnsRecipe *r=water_sns_recipe(identity);unsigned cursor=(meta>>12)&15;
        /* The sender's actual event cursor decides which source attack exists.
         * Repeated records cannot reconstruct an already consumed contact. */
        while(sns.strike<cursor && sns.strike<r->strikes) {
            const WaterSnsStrike *e=&r->strike[sns.strike++];
            if(e->segment==segment)ok=water_sns_submit(e->row,e->variant) && ok;
        }
    }
    p->runtime=sns;p->common_bank=s.bank;p->source_motion=motion;
    p->key=key;p->generation=generation;p->active=ok;
    s=local;sns=runtime;return ok;
}
static void water_sns_net_receive_hook(Cpu *c) {
    uint32_t record=c->r[0],a=c->r[1];
    if(!quest_active() || a==local_actor || !span(record,0x98) || !span(a,0x3400) || !water_sns_type(a)) {
        original(c,MAIN+0x1ff308);return;
    }
    WaterSnsPeer *p=water_sns_peer(a,false);unsigned key=u16(record+0x38);
    Cpu *old=active_cpu;bool nested=in_call;active_cpu=c;in_call=false;
    if(u16(record+0x36)!=GROUP || !(key&0x8000)) {
        if(p && p->active)water_sns_peer_release(p);
        original(c,MAIN+0x1ff308);
    } else if(u8(a+0x1054)>0 && u8(a+0x1054)<4) {
        p=water_sns_peer(a,true);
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
                if(p->active)water_sns_peer_release(p);
            } else if(water_sns_peer_apply(p,key,generation,meta,frame))
                *(uint8_t*)(GB+a+0x2505)=2;
            else water_sns_peer_release(p);
        }
    } else original(c,MAIN+0x1ff308);
    active_cpu=old;in_call=nested;
}
static void water_sns_net_tick(void) {
    unsigned key,meta;if(!water_sns_net_snapshot(&key,&meta))return;
    sns_net.elapsed+=f32(s.actor+0x1c);
    if(key==sns_net.key && meta==sns_net.meta && (s.plays&65535)==sns_net.generation && sns_net.elapsed<6)return;
    uint32_t manager=read32(MAIN+0x18571e8),channel=0,flags=0,r=0;
    if(!manager || !invoke(0x2f722c,s.actor,0,0,0,&flags) ||
       (!(flags&4) && (int32_t)u32(s.actor+0x2940)<=0) ||
       !invoke(0x227b3c,manager,(flags&4)?2:1,0,0,&channel) || !channel)return;
    if(invoke((flags&4)?0x1ffd2c:0x1ffc7c,channel,s.actor,0,0,&r)) {
        sns_net.key=key;sns_net.meta=meta;sns_net.generation=s.plays&65535;sns_net.elapsed=0;
    }
}
static void water_sns_net_peer_tick(uint32_t a) {
    WaterSnsPeer *p=water_sns_peer(a,false);if(!p || !p->active)return;
    if(forced(a) || u8(a+0x1054)==0 || u8(a+0x1054)>3 || !private_action(a))water_sns_peer_release(p);
    else orientation(a,(int16_t)u16(a+0xfe8));
}
static void water_sns_net_destroy_hook(Cpu *c) {
    uint32_t a=c->r[0];WaterSnsPeer *p=water_sns_peer(a,false);
    if(p && p->active) {
        Cpu *old=active_cpu;bool nested=in_call;active_cpu=c;in_call=false;
        water_sns_peer_release(p);active_cpu=old;in_call=nested;
    }
    water_sns_net_forget(a);original(c,MAIN+0x2b2928);
}
