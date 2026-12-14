/* WATER-A020. Native common handlers own item rules, skills and consumption.
 * Source JP v96: 28BF748(2/3), 28BFB28(1), 28BD608.
 * GU: 2F80F8 via actual actor vtable+5B8, 2831E0, 2D5A2C, 2D5F40.
 * No synthetic inventory, effect timer or second item-effect execution. */
#include "water_item_catalog.h"
static void stop_water_velocity(void) {
    for(unsigned i=0;i<3;i++) {
        putf(s.actor+0x1010+4*i,0);
        /* Preserve s.actor+0x1040..0x1048 (sHitPush 3D monster push displacement). */
    }
}
static unsigned water_item_clip(unsigned logical) {
    switch(logical) {
        case 2002:return 54; /* source 302 -> 354 at 28BECF4/28BEFEC */
        case 2006:return 53; /* 3U 306 -> 353, drinking start */
        case 2007:return 54; /* 3U 307 -> 354, drinking recovery */
        case 2008:return 55; /* 3U 308 -> 355, alternate recovery */
        case 2016:return 16; /* source water meat start also uses 316 */
        case 5255:return 56; /* 3U313 ->356, native sharpness handler retained */
        case 2001:return 61; /* 102B6334: land301 -> water361, release at26 */
        case 2017:return 62; /* same source table: land317 -> water362 */
        default:return ~0u;
    }
}
static void common_play_hook(Cpu *c) {
    if(owned(c->r[0]) && lbg.native_guard_reaction && c->r[1]==0 &&
       !forced(c->r[0]) && u8(c->r[0]+0x1054)==s.area && c->r[2]==lbg.guard_native_motion) {
        unsigned logical=lbg.guard_slot==3?1261:1262,clip=water_hbg_clip(logical);
        c->r[2]=lbg.bank*1000+clip;
        float zero=0;memcpy(c->simd,&zero,4);memcpy(c->simd+4,&zero,4);
        original(c,MAIN+0x53a06c);
        if(c->r[0] && u16(s.actor+0x4b4)==lbg.bank*256+clip) {
            lbg.logical=logical;lbg.clip=clip;lbg.previous=0;s.plays++;
        }
        return;
    }
    /* Only this source controller's synchronous paired pose is allowed.
     * This is the same channel ownership boundary as the checked GL path. */
    if(owned(c->r[0]) && water_lbg_active() && lbg.overlay_call && c->r[1]==1 &&
       c->r[2]==lbg.bank*1000+lbg.overlay_clip && !forced(c->r[0]) &&
       u8(c->r[0]+0x1054)==s.area) {
        original(c,MAIN+0x53a06c);return;
    }
    if(water_bow_net_remote(c->r[0])) {
        if(!water_bow_net_play(c->r[0],c->r[2])){c->r[0]=0;return;}
        original(c,MAIN+0x53a06c);return;
    }
    if(owned(c->r[0]) && water_bow_active() && bow_motion.overlay_call && c->r[1]==1 &&
       c->r[2]/1000==bow_motion.bank && !forced(c->r[0]) && u8(c->r[0]+0x1054)==s.area) {
        original(c,MAIN+0x53a06c);return;
    }
    if(water_lance_scope(c->r[0]) && lance.overlay_call && c->r[1]==1) {
        original(c,MAIN+0x53a06c);return;
    }
    if(water_lbg_net_remote(c->r[0]) && !water_lbg_net_play(c->r[0],c->r[2])){c->r[0]=0;return;}
    if(water_sa_net_remote(c->r[0]) && !water_sa_net_play(c->r[0],c->r[2])){c->r[0]=0;return;}
    if(water_lance_net_remote(c->r[0]) && !water_lance_net_play(c->r[0],c->r[2])){c->r[0]=0;return;}
    if(water_lance_scope(c->r[0]) && lance.native_guard_reaction && c->r[1]==0 &&
       c->r[2]==lance.guard_native_motion) {
        unsigned logical=lance.guard_slot==3?1261:1262,clip=water_lance_clip(logical);
        c->r[2]=lance.bank*1000+clip;
        float zero=0;memcpy(c->simd,&zero,4);memcpy(c->simd+4,&zero,4);
        original(c,MAIN+0x53a06c);
        if(c->r[0] && u16(s.actor+0x4b4)==lance.bank*256+clip) {
            lance.logical=logical;lance.clip=clip;lance.previous=0;s.plays++;
        }
        return;
    }
    if(water_net_remote(c->r[0]) && !water_net_remote_play(c->r[0],c->r[2])) {c->r[0]=0;return;}
    /* JP28B7634/28B77D8(mode1): water135/136, blend4/start0.
     * Native interaction accounting stays in2D2D80/2D2F54. */
    if(water_gl_public_interaction(c->r[0]) && c->r[1]==0 &&
       (c->r[2]==60 || c->r[2]==61)) {
        unsigned logical=c->r[2],clip=logical==60?59:60;
        c->r[2]=gl.bank*1000+clip;
        original(c,MAIN+0x53a06c);
        if(c->r[0] && u16(s.actor+0x4b4)==gl.bank*256+clip) {
            gl.public_motion=logical;gl.public_clip=clip;s.plays++;
        }
        return;
    }
    /* Only the GL controller's synchronous channel1 pose request is ours.
     * Unrelated land/style overlay requests still follow the ownership gate. */
    if(owned(c->r[0]) && water_gl_active() && gl.overlay_call && c->r[1]==1 &&
       c->r[2]==gl.bank*1000+gl.overlay_clip && !forced(c->r[0]) &&
       u8(c->r[0]+0x1054)==s.area) {
        original(c,MAIN+0x53a06c);return;
    }
    if(owned(c->r[0]) && sns.native_guard_reaction && c->r[1]==0 &&
       !forced(c->r[0]) && u8(c->r[0]+0x1054)==s.area && c->r[2]==sns.guard_native_motion) {
        unsigned logical=sns.guard_slot==3?1261:sns.guard_slot==4?1263:1262,clip=water_sns_clip(logical);
        c->r[2]=sns.bank*1000+clip;
        float zero=0;memcpy(c->simd,&zero,4);memcpy(c->simd+4,&zero,4);
        original(c,MAIN+0x53a06c);
        if(c->r[0] && u16(s.actor+0x4b4)==sns.bank*256+clip) {
            sns.logical=logical;sns.clip=clip;sns.previous=0;s.plays++;
        }
        return;
    }
    if(owned(c->r[0]) && gl.native_guard_reaction && c->r[1]==0 &&
       !forced(c->r[0]) && u8(c->r[0]+0x1054)==s.area && c->r[2]==gl.guard_native_motion) {
        unsigned logical=gl.guard_slot==3?1261:1262,clip=water_gl_clip(logical);
        c->r[2]=gl.bank*1000+clip;
        float zero=0;memcpy(c->simd,&zero,4);memcpy(c->simd+4,&zero,4);
        original(c,MAIN+0x53a06c);
        if(c->r[0] && u16(s.actor+0x4b4)==gl.bank*256+clip) {
            gl.logical=logical;gl.clip=clip;gl.previous=0;s.plays++;
        }
        return;
    }
    if(water_sns_net_remote(c->r[0]) && !water_sns_net_play(c->r[0],c->r[2])){c->r[0]=0;return;}
    if(water_hh_net_remote(c->r[0]) && !water_hh_net_play(c->r[0],c->r[2])){c->r[0]=0;return;}
    if(water_db_net_remote(c->r[0]) && !water_db_net_play(c->r[0],c->r[2])){c->r[0]=0;return;}
    if(water_hm_net_remote(c->r[0]) && !water_hm_net_play(c->r[0],c->r[2])){c->r[0]=0;return;}
    if(water_ls_net_remote(c->r[0]) && !water_ls_net_play(c->r[0],c->r[2])){c->r[0]=0;return;}
    /* Native guard entry does accounting once, but plays the original water
     * pose. Match the exact known request, not all land guard/air motions. */
    if(owned(c->r[0]) && gs.native_guard_reaction && c->r[1]==0 &&
       !forced(c->r[0]) && u8(c->r[0]+0x1054)==s.area &&
       c->r[2]==gs.guard_native_motion) {
        unsigned clip=gs.guard_slot==3?37:gs.guard_slot==4?39:38;
        c->r[2]=gs.bank*1000+clip;
        float zero=0;memcpy(c->simd,&zero,4);memcpy(c->simd+4,&zero,4);
        original(c,MAIN+0x53a06c);
        if(c->r[0] && u16(s.actor+0x4b4)==gs.bank*256+clip) {
            gs.logical=gs.guard_slot==3?1261:gs.guard_slot==4?1263:1262;gs.clip=clip;gs.previous=0;s.plays++;
        }
        return;
    }
    /* Hold private swimming/evade motions against land animation requests.
     * Native forced reactions and scene changes must still be allowed. */
    if(owned(c->r[0]) && (s.evading || s.hurt_active || private_action(c->r[0])) && !forced(c->r[0]) &&
       u8(c->r[0]+0x1054)==s.area &&
       (c->r[1]!=0 || (c->r[2]/1000!=s.bank &&
        !(water_gs_active() && c->r[2]/1000==gs.bank) &&
        !(water_gl_active() && c->r[2]/1000==gl.bank) &&
        !(water_hm_active() && c->r[2]/1000==hm.bank) &&
        !(water_bow_active() && c->r[2]/1000==bow_motion.bank) &&
        !(water_ls_active() && c->r[2]/1000==ls.bank) &&
        !(water_sns_active() && c->r[2]/1000==sns.bank) &&
        !(water_lance_active() && c->r[2]/1000==lance.bank) &&
        !(water_sa_active() && c->r[2]/1000==sa.bank) &&
        !(water_hh_active() && c->r[2]/1000==hh.bank) &&
        !(water_lbg_active() && c->r[2]/1000==lbg.bank) &&
        !(water_db_active() && c->r[2]/1000==db.bank)))) {c->r[0]=0;return;}
    bool remap=owned(c->r[0]) && s.native_item && c->r[1]==0;
    unsigned logical=c->r[2],clip=remap?water_item_clip(logical):~0u;
    /* JP96 28BC46C/28BC4E4: source water carving351/352.
     * Keep GU's logical identity for the native interaction/reward handler. */
    if(owned(c->r[0]) && s.native_carve && c->r[1]==0) {
        if(logical==2015 && u16(s.actor+0x250a)==81)clip=52; /* source water pickaxe352 */
        else if(logical==2019)clip=51;
        else if(logical==2022 || logical==2023)clip=52;
        if(clip!=~0u){float blend=4;memcpy(c->simd,&blend,4);}
    }
    if(clip!=~0u) {
        c->r[2]=s.bank*1000+clip;
        if(logical==2001 || logical==2017) {
            float blend=8;memcpy(c->simd,&blend,4); /* source water table */
        }
    }
    original(c,MAIN+0x53a06c);
    if(clip!=~0u && c->r[0] && u16(s.actor+0x4b4)==s.bank*256+clip) {
        s.mapped_motion=logical;s.mapped_clip=clip;s.clip=clip;s.plays++;
        if(log_line && event_count++<160)
            log_line("[WaterItem] motion GU=%u source=%u clip=%u\n",logical,300+clip,clip);
    }
}
static void common_motion_hook(Cpu *c) {
    if(owned(c->r[0]) && water_lbg_active() && !forced(c->r[0]) &&
       u8(c->r[0]+0x1054)==s.area && lbg.logical &&
       u16(c->r[0]+0x4b4)==lbg.bank*256+lbg.clip) {
        c->r[0]=lbg.native_guard_reaction?lbg.guard_native_motion:lbg.logical;return;
    }
    unsigned lbg_peer_motion=water_lbg_net_motion(c->r[0]);
    if(lbg_peer_motion){c->r[0]=lbg_peer_motion;return;}
    unsigned sa_peer_motion=water_sa_net_motion(c->r[0]);
    if(water_sa_net_remote(c->r[0]) && sa_peer_motion){c->r[0]=sa_peer_motion;return;}
    if(water_sa_scope(c->r[0]) && water_sa_active() && sa.logical &&
       u16(c->r[0]+0x4b4)==sa.bank*256+sa.clip){c->r[0]=sa.logical;return;}
    unsigned bow_motion=water_bow_logical(c->r[0]);
    if(bow_motion){c->r[0]=bow_motion;return;}
    if(water_gl_public_interaction(c->r[0]) && gl.public_motion &&
       u16(s.actor+0x4b4)==gl.bank*256+gl.public_clip) {
        c->r[0]=gl.public_motion;return;
    }
    unsigned sns_peer_motion=water_sns_net_motion(c->r[0]);
    if(water_sns_net_remote(c->r[0]) && sns_peer_motion){c->r[0]=sns_peer_motion;return;}
    if(owned(c->r[0]) && water_sns_active() && !forced(c->r[0]) &&
       u8(c->r[0]+0x1054)==s.area && sns.logical &&
       u16(s.actor+0x4b4)==sns.bank*256+sns.clip) {
        c->r[0]=sns.native_guard_reaction?sns.guard_native_motion:sns.logical;return;
    }
    unsigned hh_peer_motion=water_hh_net_motion(c->r[0]);
    if(water_hh_net_remote(c->r[0]) && hh_peer_motion){c->r[0]=hh_peer_motion;return;}
    if(owned(c->r[0]) && water_hh_active() && !forced(c->r[0]) &&
       u8(c->r[0]+0x1054)==s.area && hh.logical &&
       u16(s.actor+0x4b4)==hh.bank*256+hh.clip){c->r[0]=hh.logical;return;}
    unsigned db_peer_motion=water_db_net_motion(c->r[0]);
    if(water_db_net_remote(c->r[0]) && db_peer_motion){c->r[0]=db_peer_motion;return;}
    if(owned(c->r[0]) && water_db_active() && !forced(c->r[0]) &&
       u8(c->r[0]+0x1054)==s.area && db.logical &&
       u16(s.actor+0x4b4)==db.bank*256+db.clip){c->r[0]=db.logical;return;}
    unsigned lance_peer=water_lance_net_motion(c->r[0]);
    if(water_lance_net_remote(c->r[0]) && lance_peer){c->r[0]=lance_peer;return;}
    if(owned(c->r[0]) && water_lance_active() && !forced(c->r[0]) &&
       u8(c->r[0]+0x1054)==s.area && u16(c->r[0]+0x4b4)/256==lance.bank) {
        c->r[0]=lance.native_guard_reaction?lance.guard_native_motion:lance.logical;return;
    }
    unsigned hm_motion=water_hm_net_motion(c->r[0]);
    if(water_hm_net_remote(c->r[0]) && hm_motion){c->r[0]=hm_motion;return;}
    if(owned(c->r[0]) && water_hm_active() && !forced(c->r[0]) && u8(c->r[0]+0x1054)==s.area &&
       hm.logical && u16(s.actor+0x4b4)==hm.bank*256+hm.clip){c->r[0]=hm.logical;return;}
    unsigned peer_motion=water_ls_net_motion(c->r[0]);
    if(water_ls_net_remote(c->r[0]) && peer_motion){c->r[0]=peer_motion;return;}
    if(owned(c->r[0]) && water_ls_active() && !forced(c->r[0]) &&
       u8(c->r[0]+0x1054)==s.area && ls.logical &&
       u16(s.actor+0x4b4)==ls.bank*256+ls.clip) {c->r[0]=ls.logical;return;}
    if(owned(c->r[0]) && s.hurt_active && !forced(c->r[0]) &&
       u8(c->r[0]+0x1054)==s.area && u16(s.actor+0x4b4)==s.bank*256+s.clip) {
        c->r[0]=s.hurt_motion;return;
    }
    if(owned(c->r[0]) && water_gl_active() && !forced(c->r[0]) &&
       u8(c->r[0]+0x1054)==s.area && gl.logical &&
       u16(s.actor+0x4b4)==gl.bank*256+gl.clip) {
        c->r[0]=gl.native_guard_reaction?gl.guard_native_motion:gl.logical;return;
    }
    if(owned(c->r[0]) && water_gs_active() && !forced(c->r[0]) &&
       u8(c->r[0]+0x1054)==s.area && gs.logical &&
       u16(s.actor+0x4b4)==gs.bank*256+gs.clip) {
        c->r[0]=gs.native_guard_reaction?gs.guard_native_motion:gs.logical;return;
    }
    if(owned(c->r[0]) && (s.native_item || s.native_carve) && s.mapped_motion &&
       u16(s.actor+0x4b4)==s.bank*256+s.mapped_clip) {
        c->r[0]=s.mapped_motion;return;
    }
    original(c,MAIN+0x53a058);
}
static void item_effect_hook(Cpu *c) {
    bool local=owned(c->r[0]) && s.native_item;
    if(local)s.item_effect_calls++;
    original(c,MAIN+0x2fafc4);
    if(local && log_line && event_count++<160)
        log_line("[WaterItem] native-effect item=%u calls=%u phase=%u; inventory and effects GU-owned\n",
            s.item_id,s.item_effect_calls,u8(s.actor+5));
}
static bool water_item_action(uint32_t a) {
    unsigned slot=u16(a+0x250a);
    return u16(a+0x2506)==1 && (slot==85 || slot==86 || slot==87 || slot==90 || slot==15 || slot==16 || slot==17);
}
static bool water_carve_action(uint32_t a) {
    return u16(a+0x2506)==1 && (u16(a+0x250a)==81 || u16(a+0x250a)==83 || u16(a+0x250a)==84);
}
static bool begin_water_carve(void) {
    uint32_t a=s.actor,r=0,info=0;
    /* The same fresh A input used by GU's common interaction. Drawn water
     * weapons keep their attack input. The native query owns proximity,
     * exhausted carve counts and the selected body/tail object. */
    if((u8(a+0x2749)&1) || water_gs_active() || (water_gl_active() || water_ls_active() || water_sns_active() || water_db_active() || (water_lance_active() || water_hm_active() || water_sa_active())) || s.evading || !(u16(a+0x13f8)&0x100) ||
       !invoke(0x2fac84,a,0,0,0,&info) || !info ||
       !span(info,104) || u32(info+100)!=1)return false;
    uint32_t out=scratch+192,command=out+32;
    memset((void*)(GB+out),0,48);
    *(uint16_t*)(GB+out)=255;*(uint16_t*)(GB+out+2)=255;
    *(uint16_t*)(GB+out+4)=12;*(uint16_t*)(GB+out+6)=0xffff;
    *(uint16_t*)(GB+command+4)=12;
    put32(out+8,u32(a+0x14a0));
    /* Exact native2EB42C..2EB478 query and2ED1C4 resolver; its final
     * branch records +32AE/+32B0, which2E07C4 needs to award the item. */
    uint32_t args[]={a,command,info,out,out+2,out+4,out+8,out+12,out+6};
    if(!call(MAIN+0x2ed1c4,args,9,NULL,0,&r) || !r ||
       u16(out)!=1 || (u16(out+2)!=83 && u16(out+2)!=84))return false;
    if(!release_running())return false;
    s.native_carve=true;s.mapped_motion=0;s.pitch=0;
    stop_water_velocity();orientation(a,0);
    if(!invoke(0x2831e0,a,1,u16(out+2),u16(out+4),&r) || !water_carve_action(a)) {
        s.native_carve=false;water_set_fault(__FILE__,__LINE__);return true;
    }
    put32(a+0x14a0,u32(out+8));
    if(log_line)log_line("[WaterCarve] begin body=%u action=1:%u source=351/352 native-inventory=1\n",
        u16(a+0x32ae),u16(a+0x250a));
    return true;
}
static void dispatch_water_carve(Cpu *c) {
    uint32_t a=s.actor;
    if(!water_carve_action(a)) {
        s.native_carve=false;s.mapped_motion=0;
        if(!forced(a) && eligible_group(u16(a+0x2506))) {
            enter_water();
            if(sns_item_return_drawn){sns_item_return_drawn=false;if(!water_sns_bind() || !water_sns_equipment(true) || !water_sns_idle())water_set_fault(__FILE__,__LINE__);}
        }
        else s.swimming=false;
        c->r[0]=0;return;
    }
    if(!(f32(a+0x1c)>0)){c->r[0]=0;return;}
    stop_water_velocity();
    *(uint8_t*)(GB+a+0x2505)=0;
    /* Source water has no ground crouch/start-to-loop subdivision. Native
     * ordinary carving owns phase, interaction, count and item award once. */
    c->r[0]=a;c->r[1]=u16(a+0x250a)==81?1:3;c->r[2]=0;c->r[3]=0;
    original(c,MAIN+0x2d4544);
    if(!forced(a) && u8(a+0x1054)==s.area) {
        *(uint8_t*)(GB+a+0x2505)=2;stop_water_velocity();
    }
}
static bool begin_water_item_selected(bool source_sns) {
    uint32_t a=s.actor,r=0;
#ifndef MHGU_GUEST_NRO
    DWORD foreground=0;GetWindowThreadProcessId(GetForegroundWindow(),&foreground);
    if(foreground!=GetCurrentProcessId())return false;
#endif
    /* Original com_m0 plcmd_com_0x8001_238a: condition 0x8006,
     * token1. 2ECEFC masks the condition to6 and calls 285E2C (+1414).
     * 285E78 reads the separate weapon bank (+1424), not item input.
     * The common producer 27D004..090 emits token1 on a fresh item press. */
    if(!source_sns && (!invoke(0x285e2c,a,1,0,0,&r) || r!=1))return false;
    if(log_line && event_count++<160)
        log_line("[WaterItem] input common=%08x weapon=%08x selected-index=%u\n",
            u32(a+0x1414),u32(a+0x1424),u16(a+0x3298));
    /* +3298 is a pouch INDEX, not an item ID. Match 2EB414..24 and
     * 2EBA08..14: selected index -> native inventory record -> record ID.
     * 287FEC/19B670 only query the record; they do not consume anything. */
    uint32_t record=0;
    if(!invoke(0x287fec,a,u16(a+0x3298),2,0,&record) || !record || !span(record,2)) {
        s.item_rejections++;event("native selected item record unavailable");return false;
    }
    uint32_t id=u16(record),vt=u32(a),resolve=read32(vt+0x5b8);
    /* Borrow native eligibility in its supported sheathed mode only during
     * this synchronous call. Water ownership/collision remains active. */
    uint32_t out=scratch+192;
    memset((void*)(GB+out),0,32);
    *(uint16_t*)(GB+out)=255;*(uint16_t*)(GB+out+2)=255;
    *(uint16_t*)(GB+out+4)=12;*(uint16_t*)(GB+out+6)=0xffff;
    put32(out+8,u32(a+0x14a0));
    uint8_t mode=u8(a+0x2505);
    *(uint8_t*)(GB+a+0x2505)=0;
    uint32_t args[]={a,out,out+2,out+4,out+8,id,out+6,out+12};
    bool ok=resolve && call(resolve,args,8,NULL,0,&r) && r==1;
    *(uint8_t*)(GB+a+0x2505)=mode;
    unsigned group=u16(out),slot=u16(out+2),flags=u16(out+4);
    /* Audited catalog covers the entire selected family, including gathering
     * consumables and supply items. Native eligibility still decides whether
     * this hunter can use it now; unsupported families consume nothing. */
    bool supported=water_item_supported(slot,id);
    if(!ok || group!=1 || !supported) {
        s.item_rejections++;
        if(log_line && event_count++<160)
            log_line("[WaterItem] rejected item=%u native-ok=%u resolved=%u:%u; no consumption\n",id,ok,group,slot);
        return false;
    }
    if(!release_running())return false;
    if(source_sns){sns_item_return_drawn=true;water_sns_cancel();}
    uint32_t count=0;invoke(0x28813c,a,id,0,0,&count);
    s.item_id=id;s.item_before=count;s.native_item=true;s.item_effect_calls=0;
    s.item_posts=0;s.item_sharpness=u32(a+0x2774);
    s.mapped_motion=0;s.pitch=0;s.root_frame=0;stop_water_velocity();
    *(uint16_t*)(GB+a+0x2520)=(uint16_t)id;
    put32(a+0x2500,u32(a+0x2500)|0x10);
    uint32_t native_args[]={a};float timer[]={80};
    /* Same command-parser item setup at 2EA220..25C, then its native setter. */
    ok=call(MAIN+0x2a9a24,native_args,1,timer,1,&r) &&
       invoke(0x2831e0,a,group,slot,flags,&r) && water_item_action(a);
    if(!ok){s.native_item=false;s.mapped_motion=0;water_set_fault(__FILE__,__LINE__);event("native item request failed");return true;}
    put32(a+0x14a0,u32(out+8));
    s.item_requests++;
    if(log_line && event_count++<160)
        log_line("[WaterItem] begin item=%u count=%u action=%u:%u flags=%x\n",id,count,group,slot,flags);
    return true;
}
static bool begin_water_item(void){return begin_water_item_selected(false);}
static bool begin_water_sns_item(void){return water_sns_type(s.actor) && sns.drawn && begin_water_item_selected(true);}
/* JP128:252 is contextual tool selection, not GU opcode252 and not Y.
 * JP157..159 on node3/21 resolve0:99 ->352; GU57..59 resolve1:81.
 * Use native interaction and pouch preference/scanning (+5E0), then its +5B8
 * resolver. Never change selected pouch index or consume inventory here. */
static bool begin_water_sns_context(void) {
    uint32_t a=s.actor,info=0,r=0;
    if(!water_sns_type(a) || !sns.drawn || f32(a+0x24e0)>0 ||
       !invoke(0x2fac84,a,0,0,0,&info) || !info || !span(info,104) || u32(info+100)!=2)return false;
    uint32_t out=scratch+192,command=out+32;
    memset((void*)(GB+out),0,48);
    *(uint16_t*)(GB+out)=255;*(uint16_t*)(GB+out+2)=255;
    *(uint16_t*)(GB+out+4)=12;*(uint16_t*)(GB+out+6)=0xffff;
    *(uint16_t*)(GB+command+2)=252; /* any non240 opcode: single interaction */
    *(uint16_t*)(GB+command+4)=12;put32(out+8,u32(a+0x14a0));
    uint8_t mode=u8(a+0x2505);*(uint8_t*)(GB+a+0x2505)=0;
    uint32_t args[]={a,command,info,out,out+2,out+4,out+8,out+12,out+6};
    bool ok=call(MAIN+0x2ed1c4,args,9,NULL,0,&r) && r && u16(out)==1 && u16(out+2)==81;
    *(uint8_t*)(GB+a+0x2505)=mode;
    if(!ok)return false;
    unsigned item=u16(out+12);if(item<57 || item>59)return false;
    if(!release_running())return false;
    water_sns_cancel();sns_item_return_drawn=true;
    s.native_carve=true;s.mapped_motion=0;s.pitch=0;
    stop_water_velocity();orientation(a,0);
    *(uint16_t*)(GB+a+0x2520)=(uint16_t)item;put32(a+0x2500,u32(a+0x2500)|0x10);
    uint32_t timer_args[]={a};float timer[]={80};
    if(!call(MAIN+0x2a9a24,timer_args,1,timer,1,&r) ||
       !invoke(0x2831e0,a,1,81,u16(out+4),&r)) {s.native_carve=false;water_set_fault(__FILE__,__LINE__);return true;}
    put32(a+0x14a0,u32(out+8));return true;
}
/* Bypass a land-only recovery hook and own the source animation's completion.
 * Source 28BFB28(1) / 28BD608 plays the water recovery, applies the effect
 * once, then 2864FD4 reports the animation end. We retain the GU effect,
 * skill and inventory implementation, but never run land command scripts.
 * The private motion bank also isolates replacement land LMTs. */
static void dispatch_water_recovery(Cpu *c) {
    uint32_t a=s.actor,r=0;
    if(u8(a+5)==0) {
        c->r[0]=a;c->r[1]=0;original(c,MAIN+0x2d5f40);
        if(forced(a) || u8(a+0x1054)!=s.area)return;
        /* A land patch may omit the recovery play entirely. Its effect still
         * runs once; restore the water ending instead of inheriting that skip. */
        unsigned logical=s.mapped_motion;
        if(logical!=2002 && logical!=2007 && logical!=2008) {
            uint32_t args[]={a,0,2007,0};float fp[]={4,0,1};
            if(!call(MAIN+0x53a06c,args,4,fp,3,&r) || !r){water_set_fault(__FILE__,__LINE__);return;}
        }
        if(!water_item_action(a) || u16(a+0x250a)!=87) {
            if(!invoke(0x2831e0,a,1,87,0,&r)){water_set_fault(__FILE__,__LINE__);return;}
        }
        *(uint8_t*)(GB+a+5)=1;
        return;
    }
    if(invoke(0x950bcc,a+0x4b0,0,0,0,&r) && r==1) {
        uint32_t args[]={a,0,4,0,0};
        if(!call(MAIN+0x2b6e94,args,5,NULL,0,&r))water_set_fault(__FILE__,__LINE__);
    }
    c->r[0]=0;
}
static void item_post_hook(Cpu *c) {
    uint32_t payload=c->r[1];
    bool local=s.native_item && owned(s.actor) && span(payload,16) && u32(payload+12)==s.actor;
    unsigned type=local?u32(payload+8):0;
    original(c,MAIN+0x48c4f0);
    if(local) {
        s.item_posts++;
        if(log_line && event_count++<160)
            log_line("[WaterItem] native-projectile-post item=%u type=%u frame=%.1f result=%08x\n",
                s.item_id,type,f32(s.actor+0x500),c->r[0]);
    }
}
static bool water_item_dispatching;
static bool water_animation_selecting;
static void animation_camera_scope_hook(Cpu *c) {
    /* GU281998 selects the hunter animation, then resets the local camera.
     * The recompiled host bridge does not synthesize guest LR. Scope the
     * actual call instead of trying to recognize its return address. */
    bool previous=water_animation_selecting;
    water_animation_selecting=previous || owned(c->r[0]);
    original(c,MAIN+0x281998);
    water_animation_selecting=previous;
}
static void item_camera_reset_hook(Cpu *c) {
    /* 13CC.bit0 identifies the local hunter throughout native item logic;
     * it must remain set. Suppress only the camera reset called by281998. */
    /* 281998 resets the camera whenever a local animation is selected,
     * including weapon motions outside the synchronous item handler.
     * Preserve manual/target camera calls and every dry-land animation. */
    if(water_item_dispatching || water_animation_selecting) {
        static unsigned suppressed;
        if(log_line && suppressed++<12)log_line(
            "[WaterCamera] suppress animation/item reset item=%u motion=%u caller=%08x\n",
            s.native_item,s.clip,c->r[14]);
        c->r[0]=0;return;
    }
    original(c,MAIN+0x19998);
}
static void dispatch_water_item(Cpu *c) {
    uint32_t a=s.actor;
    if(!(f32(a+0x1c)>0)){c->r[0]=0;return;}
    if(!water_item_action(a)) {
        s.native_item=false;s.mapped_motion=0;
        if(eligible_group(u16(a+0x2506)) && !forced(a)) {
            uint32_t count=0;invoke(0x28813c,a,s.item_id,0,0,&count);
            if(log_line && event_count++<160)
                log_line("[WaterItem] return item=%u count=%u->%u native-effect-calls=%u projectile-posts=%u sharpness=%u->%u\n",
                    s.item_id,s.item_before,count,s.item_effect_calls,s.item_posts,s.item_sharpness,u32(a+0x2774));
            s.item_returns++;enter_water();
            if(sns_item_return_drawn){sns_item_return_drawn=false;if(!water_sns_bind() || !water_sns_equipment(true) || !water_sns_idle())water_set_fault(__FILE__,__LINE__);}
        } else {s.swimming=false;sns_item_return_drawn=false;}
        c->r[0]=0;return;
    }
    stop_water_velocity();
    /* Keep the original GU handler, phase, skill checks, frame checks and
     * completion signal. Only its synchronous land-mode view is adapted.
     * Native forced state or an area change always wins over restoring mode. */
    *(uint8_t*)(GB+a+0x2505)=0;
    put32(a+0x2500,u32(a+0x2500)&~1u);
    /* Call the native family handler directly, bypassing land action-table or
     * handler hooks that skip recoveries. Land dispatch elsewhere is unchanged. */
    unsigned slot=u16(a+0x250a);
    c->r[0]=a;c->r[1]=slot==17?2:(slot==86 || slot==16)?1:0;
    water_item_dispatching=true;
    if(slot==87)dispatch_water_recovery(c);
    else original(c,MAIN+(slot==90?0x2d6634:(slot==15 || slot==16 || slot==17)?0x2d36cc:0x2d5a2c));
    water_item_dispatching=false;
    if(slot==17 && !water_item_action(a) && !forced(a) && u8(a+0x1054)==s.area) {
        /* GOT 1838C70 -> global 18977A0 -> native quest state; original
         * handler writes state+1A4 |=6 and starts fade 2A6760 at completion.
         * Observe the actual request, never synthesize a camp teleport. */
        uint32_t quest=read32(MAIN+0x18977a0);
        if(quest && (read32(quest+0x1a4)&6)==6) {
            s.native_item=false;s.mapped_motion=0;s.swimming=false;
            sns_item_return_drawn=false;s.camp_return_pending=true;s.pitch=0;orientation(a,0);
            s.item_returns++;stop_water_velocity();
            if(log_line && event_count++<160)
                log_line("[WaterItem] farcaster native-camp-handoff item=%u flags=%x; waiting for native area change\n",s.item_id,read32(quest+0x1a4));
            return;
        }
    }
    if(!forced(a) && u8(a+0x1054)==s.area) {
        *(uint8_t*)(GB+a+0x2505)=2;
        stop_water_velocity();
    }
}
