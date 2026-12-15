/* MH4U v1.1. Events are prospective until accept_jhen_motion succeeds.
 * Distances are in source space, deltas in model ticks. No SDL clock writes. */
#pragma once
#include "dahren_deck_gu.h"
#include "dahren_deck_contact.h"
#include "dahren_loot.h"
#include "dahren_groups.h"
#include "dahren_rock_reference.h"
static unsigned dh_query_rock(bool broken);
#include "dahren_phase_reference.h"
#include "dahren_facility_reference.h"

static void dh_publish_groups(JhenState *s,uint32_t actor) {
    uint32_t visible[4]={0};
    for (unsigned i=0;i<sizeof dh_groups;++i) {
        unsigned g=dh_groups[i];
        visible[g/32]|=1u<<(g%32);
    }
    for (unsigned i=0;i<sizeof dh_rules/sizeof dh_rules[0];++i) {
        unsigned g=dh_rules[i].group;
        unsigned word=dh_rules[i].condition==1 ? s->vis_mask_976 :
                      dh_rules[i].condition==7 ? s->dah.state_word : 0;
        if (!!(word&dh_rules[i].mask)!=dh_rules[i].mode)
            visible[g/32]&=~(1u<<(g%32));
    }
    write_bytes(actor+0x110,visible,sizeof visible);
}
static void dh_part_change(JhenState *s,unsigned part,uint8_t rank) {
    /* 4U table 46. The arm rows use an explicit action, not a count. */
    if ((part<=2 && !s->part_breaks[part]) ||
        (part==6 && s->part_breaks[part]<2 && rank>=2))
        s->dah.break_sounds|=1u<<part;
    s->part_breaks[part]=rank;
    if (part==0) s->vis_mask_976|=0x2100;
    if (part==1) { s->vis_mask_976|=0x1000;s->dah.vent1=true; }
    if (part==2) s->vis_mask_976|=0x0800;
    /* 83366C -> 6B3910 compares the source quest number with F230.
     * m10707 uses group 38. Do not compare the GU replacement ID. */
    if (part==6 && rank>=2) s->vis_mask_976|=0x8010;
}

/* GU 97DDC consumes these independently of HP and part endurance.
 * 4U FE95C4 with m10707 row 73. Leave the native lock at +5D34 alone. */
static void dh_refill_stagger(JhenState *s,uint32_t rec) {
    static const uint16_t limit[]={280,490,700};
    write16(rec+0x5D30u,limit[s->dah.stagger_rank]);
    write16(rec+0x5D32u,limit[s->dah.stagger_rank]);
}

static void dh_arm_event(Cpu *cpu,uint32_t actor,uint32_t rec) {
    /* GU 9D458 owns both the 49964 notification and group bit. */
    if (!(read8(rec+0x5CBEu)&8))
        guest_invoke4(cpu,0x9D458u,actor,3,0,0,NULL);
    g_jhen.dah.arm_event=!(read8(rec+0x5CBEu)&8);
}
static void dh_accepted(Cpu *cpu,JhenState *s,uint32_t actor) {
    unsigned cat=s->action_cat,id=s->action_id;
    uint32_t rec=read32(actor+0x1428u);
    s->dah.commit_action=false;
    if (rec<0x10000u) return;
    /* 829964 / 82CEA4 / 7/6 (0204) assign a new launch origin, not a
     * continuous movement from the preceding script endpoint. A5198
     * captured that old endpoint before dispatch. Rebase only this
     * accepted relocation for A71AC -> 49A84, never airborne steps. */
    if (s->area==1 && ((cat==3 && (id==2 || id==4)) ||
                       (cat==7 && (id==6 || id==7 || id==27)))) {
        memcpy(s->prev_pos,s->pos,sizeof s->prev_pos);
        write_bytes(rec,s->pos,12);
    }
    /* 939C40 event 14 uses the special part index (+42B), not the
     * regular flinch (+42A). Commit only after accepting 114/116. */
    if (cat==10 && (id==114 || id==116)) {
        unsigned part=s->dah.arm_part;
        s->dah.arm_part=0;
        if (part==4 || part==5) {
            unsigned mask=part==4 ? 0x40u : 0x80u;
            if (!(s->vis_mask_976&mask)) s->dah.break_sounds|=1u<<part;
            s->vis_mask_976|=mask;
            /* 949E74: both sides report the same EMD objective. */
            dh_arm_event(cpu,actor,rec);
            jhen_back_qcache_invalidate();
            dh_publish_groups(s,actor);
        }
    }
    /* 834E1C raises the tier on a knockdown. 10/139 only shares the clip. */
    bool down=cat==10 && (id==175 || id==176);
    if (down && s->dah.stagger_rank<2) ++s->dah.stagger_rank;
    if (down || (cat==6 && id==35) || (cat==7 && id==21))
        dh_refill_stagger(s,rec);
    if (cat!=3 && !(cat==6 && id==7) && !(cat==7 && id==6)) return;
    /* 834938. Reset only a broken vent, preserving damage on its peer. */
    bool dirty=false;
    for (unsigned p=1;p<=2;++p) {
        uint32_t slot=rec+0x3BCu+12*p;
        if (!read8(slot)) continue;
        write8(slot,0);
        write16(slot+2,p==1 ? 1400 : 1680);
        s->part_breaks[p]=0;
        s->vis_mask_976&=~(p==1 ? 0x1000u : 0x800u);
        if (p==1) s->dah.vent1=false;
        dirty=true;
    }
    if (dirty) {
        jhen_back_qcache_invalidate();
        dh_publish_groups(s,actor);
    }
}

static struct {
    uint32_t object;
    uint8_t clip;
    bool running, holding;
    float remaining;
} dh_ship;

static void dh_reset_ship(void) { memset(&dh_ship,0,sizeof dh_ship); }

static bool dh_owned(void) {
    return g_jhen_active && g_jhen.is_dahren &&
        g_jhen.result==JHEN_RESULT_ACTIVE && is_dahren_quest() &&
        g_jhen.actor_va==jhen_instance && jhen_instance &&
        read16(jhen_instance+0xB5F0u)==DAHREN_SPECIES;
}

static bool dh_live(void) {
    return dh_owned() && g_jhen.area==1 && !g_jhen.phase2_loading;
}

static bool dh_view(DahrenDeckView *v) {
    return dahren_deck_resolve(dh_live(),v) && v->obj==dh_ship.object && v->id==dh_ship.clip;
}

static bool dh_tilt(const DahrenDeckView *v) {
    return (v->id==19 || v->id==20) && ((dh_ship.holding && v->state==2) ||
        (dahren_deck_running(v,v->id) && read8(v->obj+360)==5));
}

static bool dh_ship_play(Cpu *cpu,unsigned id,bool follow) {
    DahrenDeckView v;
    if (!dahren_deck_resolve(dh_live(),&v)) return false;
    DahrenDeckResult r=dahren_deck_submit(cpu,true,true,id,follow);
    if (r!=DAHREN_SUBMITTED) return r==DAHREN_SAME && v.obj==dh_ship.object && id==dh_ship.clip;
    dh_reset_ship();
    dh_ship.object=v.obj;
    dh_ship.clip=id;
    return true;
}

/* aMap02 slot 8, after the original. Observe the actual scheduler. */
static void dh_ship_poll(Cpu *cpu) {
    if (!dh_ship.object) return;
    DahrenDeckView v;
    if (!dh_view(&v)) { dh_reset_ship(); return; }
    if (dahren_deck_running(&v,v.id)) { dh_ship.running=true; return; }
    if (!dahren_deck_ended(&v,v.id,dh_ship.running)) return;
    unsigned id=v.id;
    if (id==19 || id==20) {
        if (!dh_ship.holding) {
            dh_ship.holding=true;
            dh_ship.remaining=1200.f;
            return;
        }
        float step=readf32(v.obj+28);
        if (!(step>0.f)) return;
        dh_ship.remaining=dahren_hold_remaining(dh_ship.remaining,step);
        if (dh_ship.remaining>0.f || g_jhen.dah.command) return;
        dh_ship_play(cpu,id+4,true);
    } else if (id==17 || id==18) dh_ship_play(cpu,id+10,true);
    else if (id==21 || id==22) dh_ship_play(cpu,id+4,true);
    else dh_reset_ship();
}

enum { DH_M10707_RANK=3 };
static uint32_t dh_query(void *ctx,uint32_t q) {
    JhenState *s=ctx;
    float h=s->breach_visual_height, x=s->pos[0];
    switch(q) {
    case 0:return s->dah.posture;
    case 1:return s->dah.leap_count!=0;
    case 7:return s->dah.siege_hit;
    case 5:return s->dah.announced;
    case 2:return h>=630.f ? 0 : h>0.f ? 1 : h>-1300.f ? 2 : 3;
    case 3:return x>6200.f ? 2 : x>5380.f ? 1 : 0;
    case 4:return 0; /* m10707, ordinary ship, no 0x800 scenario */
    case 6:return x < -2000.f;
    case 8:return s->dah.vent1;
    case 9:return dh_query_rock(s->part_breaks[2]!=0); /* 835428 */
    /* 835488..8354DC use event progress (+AD20), not rank.
     * m10707 never selects event script 0/6. Leave an unexpected
     * request unresolved instead of answering from quest difficulty. */
    case 14:return (uint16_t)(s->yaw_u16-0x71c8u)<0x1c71u;
    case 15: /* 835518: current target's rider attachment, not proximity. */
        return !(s->emc.target_is_hunter && g_hunter_on_back);
    default:s->dah.unresolved=true;return 0;
    }
}

/* 94FBF0 -> 9359A0, then 82A224. The normal m10707 encounter only
 * enters poses 0 and 4. The three land variants (0..2) share clip 32,
 * pose 0 and the very same slot 89 continuation. Keep the script operand
 * separate from the concrete request. No 4U work-area offsets in GU. */
static bool dh_begin(JhenState *s,unsigned cat,unsigned id) {
    if (cat==0 && id==255) {
        if (s->mode==4) id=7;
        else if (s->mode==0) id=0;
        else return false;
    }
    uint16_t clip=0;
    int blend=0;
    float h=s->breach_visual_height;
    if (cat==0 && (id<=2 || id==7)) {
        clip=id==7?1:0x32;
        if (id!=7) h=0.f;
    } else if (cat==6) {
        switch(id) {
        case 15:case 23: /* 8300DC, parameter 0/1, m10707 without scenario bit 0x800 */
            clip=1;blend=30;h=630.f;s->emc_action_timer=id==15?480.f:300.f;break;
        case 16:clip=1;blend=30;h=-2200.f;s->emc_action_timer=300.f;break;
        case 9:clip=1;h=-2200.f;s->emc_action_timer=1.f;break;
        case 6:case 25:clip=2;blend=30;h=630.f;break;
        case 12:clip=0x201;blend=60;h=630.f;break;
        case 13:clip=0x208;blend=40;h=630.f;break;
        case 33:clip=16;blend=60;h=630.f;s->dah.from_yaw=s->yaw_u16;break;
        case 11:
            s->dah.turn_to=s->emc.target_is_yaw ? s->emc.target_yaw_u16 :
                jhen_yaw_toward_xz(s->pos[0],s->pos[2],s->emc.target_pos[0],s->emc.target_pos[2],s->yaw_u16);
            clip=1;h=-2200.f;break;
        case 17:
            s->dah.left=hypotf(s->emc.target_pos[0]-s->pos[0],s->emc.target_pos[2]-s->pos[2]);
            clip=1;h=-2200.f;break;
        case 18:clip=3;blend=30;h=630.f;break;
        case 20:clip=1;blend=30;break;
        case 22:case 24:case 26:
            clip=1;h=-2200.f;
            s->emc_action_timer=id==22?60.f:id==24?300.f:120.f;
            if (id!=22 && !s->dah.announced) {
                s->showdown_notice_pending=true;
                s->dah.announced=true;
            }
            break;
        case 14:clip=0x206;blend=60;h=630.f;break;
        case 34:clip=17;h=630.f;blend=60;s->dah.from_yaw=s->yaw_u16;break;
        case 31:clip=14;h=630.f;blend=60;s->dah.from_yaw=s->yaw_u16;break;
        case 36:clip=s->pos[0]>0.f?0x21f:0x226;blend=60;h=630.f;break;
        case 40:case 41:clip=18;blend=200;h=630.f;s->emc_action_timer=480.f;break;
        case 42:clip=20;blend=30;break;
        case 35:case 7:clip=7;h=-1930.f;break;
        case 21:clip=1;blend=30;break;
        case 1:case 2:case 3:case 4:case 5:case 37:
        case 29:case 30:case 38:case 39:{
            float dx=s->emc.target_pos[0]-s->pos[0],dz=s->emc.target_pos[2]-s->pos[2];
            s->dah.left=hypotf(dx,dz);
            h=630.f;
            clip=(id==29 || id==38) ? (s->pos[0]>0.f ? 12 : 13) : 1;
            blend=(id==30 || id==39) ? 120 : 30;
            s->emc_action_timer=30.f;
            break;
        }
        default:return false;
        }
    } else if (cat==2 && (id==0 || id==2 || id==3)) {
        /* 82A590, 82AA5C, 82ACE0 -> 92DC88. The accepted native
         * record delta is projected once in hook_em013_dispatch. */
        clip=id==3?0x35:0x33;blend=100;h=0;
        s->s2_walk_remaining=hypotf(s->emc.target_pos[0]-s->pos[0],
                                    s->emc.target_pos[2]-s->pos[2]);
    } else if (cat==2 && id==4) {clip=0x36;blend=20;h=0;}
    else if (cat==1 && id==0) {clip=0x34;blend=30;h=0;}
    else if (cat==1 && id==4) {clip=0x36;blend=20;h=0;}
    else if (cat==1 && id==5) {clip=0x37;blend=20;h=0;}
    else if (cat==1 && id==6) {clip=0x238;blend=30;h=0;}
    else if (cat==1 && id==7) {
        /* 8320C4 -> 82BC74(1), rank 3 keeps the route arrival. */
        clip=0x32;h=0;s->emc_action_timer=60.f;
    } else if (cat==1 && (id==1 || id==2)) {
        clip=0x234;blend=30;h=0;
    } else if (cat==3 && (id==2 || id==4)) {
        /* 829964: same jump tracks, opposite lateral component. */
        clip=id==2?4:8;h=-2553.f;s->pos[0]=id==2?3295.f:-3295.f;s->pos[2]=5907.f;
    } else if (cat==7 && (id==2 || id==12)) {clip=0x233;blend=30;h=0;}
    else if (cat==7 && id==3) {clip=0x239;blend=30;h=0;}
    else if (cat==7 && (id==8 || id==11)) {clip=0x221;blend=60;h=0;}
    else if (cat==7 && (id==9 || id==13)) {clip=0x232;blend=30;h=0;}
    else if (cat==7 && (id==10 || id==14)) {clip=0x236;blend=30;h=0;}
    else if (cat==7 && id==21) {clip=0x237;blend=30;h=0;s->dah.siege_hit=true;}
    else if (cat==7 && id==6) {
        clip=0x204;h=-2200.f;s->pos[0]=-10200.f;s->pos[1]=0.f;s->pos[2]=-19200.f;
        s->yaw_u16=0x8000;s->yaw=3.14159265359f;
    } else if (cat==7 && id==15) {clip=0x20e;blend=100;h=630.f;}
    else if (cat==7 && id==16) {clip=0x20f;blend=100;h=630.f;}
    else if (cat==7 && (id==19 || id==20)) {clip=id==19?0x21a:0x21b;blend=60;h=630.f;}
    /* 8320EC, FE991C/FE992C/FE998C. The resolver supplies the id,
     * never infer a fall from damage alone. */
    else if (cat==10 && id==106) {clip=0x338;blend=10;h=0.f;}
    else if (cat==10 && (id==136 || id==138)) {clip=0x332;blend=20;h=0.f;}
    else if (cat==10 && (id==139 || id==175 || id==20)) {clip=0x333;blend=20;h=0.f;}
    else if (cat==10 && (id==114 || id==7)) {
        bool small=id==7 && s->dah.flinch_part<2; /* 832204 / 832240 */
        clip=small?0x337:0x33a;blend=small?10:20;h=0.f;
    }
    else if (cat==10 && id==176) {clip=0x305;blend=20;h=630.f;}
    else if (cat==10 && id==17) {
        clip=0x309;blend=20;h=630.f;s->emc_action_timer=60.f;
    }
    else if (cat==10 && (id==137 || id==141)) {clip=0x302;blend=30;}
    else if (cat==7 && id==1) {clip=0x209;blend=100;h=630.f;}
    else if (cat==7 && id==0) {clip=0x207;blend=100;h=630.f;}
    else if (cat==7 && id==4) { clip=0x20b;h=630.f; }
    else if (cat==7 && id==22) {clip=0x21c;blend=30;h=630.f;}
    else if (cat==7 && id==5) {clip=0x202;blend=60;h=630.f;}
    else if (cat==7 && (id==7 || id==27)) {
        if (id==7) ++s->dah.leap_count; /* 834D44, rolled back on rejection */
        clip=0x20a;h=630.f;
        s->pos[0]=id==7?-8000.f:8000.f;s->pos[1]=0.f;s->pos[2]=100.f;
        s->yaw_u16=id==7?0x4000:0xc000;s->yaw=id==7?1.57079632679f:4.71238898038f;
    }
    else if (cat==7 && (id==25 || id==30)) {clip=0x220;blend=60;}
    else if (cat==10 && (id==10 || id==107 || id==116 || id==140)) {
        clip=id==107?0x303:0x301;blend=id==107?10:20;h=630.f;
    }
    else if (cat==7 && (id==26 || id==29 || id==31)) {
        /* 82E6E8 vs 82EDA4. 29 is also directly requested on low rank. */
        clip=0x235;blend=30;h=0.f;
    }
    else if (cat==7 && id==24) {clip=0x221;blend=60;}
    else return false;
    /* 834E14. tick_jhen_with_motion rolls this back with the action
     * if the native channel rejects it. 10/138 shares 0332, not the cue. */
    if (cat==10 && id==136 && s->area==2) {
        s->hero_bgm_triggered=true;
        s->hero_bgm_delay=0.f;
    }
    s->dah.phase=0;
    s->dah.charged=false;
    s->dah.triggered=false;
    /* 830554/830864 parameter 1 uses the same movement and suppresses
     * the deck command. Do not synthesize a second scheduler event. */
    if (cat==6 && (id==38 || id==39)) s->dah.triggered=true;
    if (cat==6 && id==30) {
        DahrenDeckView v;
        s->dah.triggered=!(dh_view(&v) && dahren_reaction_active(v.state,
            dh_ship.holding ? 5 : read8(v.obj+360)));
    }
    /* Slot 47, 834B1C: W+1C9 bit 0 changes only on accepted dispatch. */
    s->dah.posture=(cat==1 && (id==0 || id==4 || id==7)) ||
                   (cat==2 && (id==1 || id==3)) || (cat==7 && id==2);
    s->dah.command=0;
    s->mode=(cat==0 ? id==7 : s->area==1) ? 4 : 0;
    if (cat==7 && (id==8 || id==11)) s->mode=4; /* 82D1D8 */
    s->action_cat=cat;s->action_id=id;
    if (cat==7) s->dah.rock_seed=jhen_rock_seed(s);
    s->dah.commit_action=true;
    s->emc_action_active=true;
    s->breach_visual_height=h;
    float start=cat==3?570.f:cat==7 && id==6?284.f:0.f;
    jhen_set_clip_start(s,clip,blend,start,1.f,true);
    if ((cat==1 || cat==2) && id==4) {
        jhen_request_attack(s,0,20);jhen_request_attack(s,1,21);
    }
    if (cat==7 && (id==2 || id==12)) jhen_request_attack_ex(s,0,33,8);
    if (cat==7 && (id==8 || id==11)) jhen_request_attack(s,0,25);
    if (cat==7 && (id==10 || id==14)) jhen_request_attack_ex(s,1,35,8);
    if (cat==7 && (id==9 || id==13)) {jhen_request_attack(s,0,60);jhen_request_attack(s,1,61);}
    if (cat==6 && (id==29 || id==30 || id==38 || id==39)) jhen_request_attack(s,1,41);
    if (cat==6 && id==13) jhen_request_attack(s,0,3);
    if (cat==6 && id==25) s->motion_rate=2.f;
    if (cat==7 && (id==19 || id==20)) jhen_request_attack(s,0,id==19?45:46);
    if (cat==7 && (id==26 || id==29 || id==31)) {
        jhen_request_attack(s,0,23);jhen_request_attack(s,1,31);
    }
    if (cat==6 && id==18) s->motion_rate=1.5f;
    if (cat==6 && (id==31 || id==33 || id==34)) s->motion_rate=.75f;
    if (cat==6 && id==14) s->motion_rate=.4f;
    if (cat==7 && id==5) {jhen_request_attack(s,0,4);jhen_request_attack(s,1,54);}
    if (cat==7 && id==22) jhen_request_attack(s,0,47);
    if (cat==7 && id==4) jhen_request_attack_ex(s,0,7,9); /* 82C738 */
    if (cat==7 && (id==7 || id==27)) jhen_request_attack_ex(s,0,9,9); /* 82CF7C */
    if (cat==7 && (id==25 || id==30)) jhen_request_attack(s,0,49);
    if (cat==7 && id==24) jhen_request_attack(s,0,48); /* 82D5D4 */
    return true;
}

static bool dh_select(JhenState *s) {
    JhenEmcEnv e={.stage_id=6,.area=s->area,.quest_rank=DH_M10707_RANK,.species_query=dh_query,.ctx=s,
        .hunter_in_sand_rescue=s->hunter_in_sand_rescue};
    memcpy(e.pos,s->pos,sizeof e.pos);
    memcpy(e.hunter_pos,s->hunter_pos_hint,sizeof e.hunter_pos);
    e.hp_percent=(uint8_t)((s->hp/s->max_hp)*100.f);
    JhenEmcVm previous=s->emc;
    s->dah.unresolved=false;
    JhenEmcAction action=jhen_emc_vm_next(&s->emc,&e);
    if (s->emc.group2_arrived && !s->dah.unresolved) {
        s->phase2_transfer_requested=true;
        return true;
    }
    if (!action.valid || s->dah.unresolved || !dh_begin(s,action.cat,action.id)) {
        s->emc=previous;
        return false;
    }
    return true;
}

/* FE97C4, FE97E4 through 922288 -> AAC930. */
static float dh_curve(const float (*p)[2],float frame) {
    while (p[0][0]>=0.f) {
        if (frame>=p[0][0] && frame<=p[1][0])
            return p[0][1]+(p[1][1]-p[0][1])*(frame-p[0][0])/(p[1][0]-p[0][0]);
        ++p;
    }
    return p[0][1];
}

static float dh_rise(uint16_t clip,float frame) {
    static const float first[][2]={{0,10},{100,10},{200,7},{-1,0}};
    static const float second[][2]={{0,8},{70,7},{170,4},{210,2.2f},{240,1},{520,0},{-1,0}};
    return dh_curve(clip==7 ? first : second,frame);
}

/* 918E80 applies actor delta once. The shared helper includes the 3U half step. */
static void dh_bank(JhenState *s,float lateral,float step,float delta) {
    s->dah.lean=dire_paired_approach(s->dah.lean,-.2f*lateral,2.f*step,delta);
    s->paired_motion=dire_paired_select(10,11,s->dah.lean,s->native_motion_frame);
    s->paired_motion_active=true;
    ++s->paired_motion_gen;
}
static void dh_move(JhenState *s,float delta) {
    unsigned id=s->action_id;
    if (id==38 || id==39) id-=9;
    if (s->dah.phase) {
        if (id==30) { if (s->native_motion_blend<=0) s->emc_action_active=false; return; }
        if (id!=29) dh_bank(s,0.f,.01f,delta);
        s->emc_action_timer-=delta;
        if (s->emc_action_timer<=0.f && (id==29 || s->native_motion_blend<=0.f))
            s->emc_action_active=false;
        return;
    }
    float speed=5.f;
    if (id!=29 && id!=30) {
        speed=id==3?2.f:id==2?.5f:id==37?3.25f:1.f;
        s->emc_action_timer-=delta;
        if (s->emc_action_timer>0) speed*=(30.f-s->emc_action_timer)/30.f;
    }
    float dx=s->emc.target_pos[0]-s->pos[0],dz=s->emc.target_pos[2]-s->pos[2];
    float angle=atan2f(dx,dz);
    float vx=sinf(angle)*speed,vz=cosf(angle)*speed;
    if (id!=29 && id!=30) dh_bank(s,vx,.5f,delta);
    s->pos[0]+=vx*delta;s->pos[2]+=vz*delta;
    if (!s->dah.triggered) {
        float x=s->pos[0];
        if (id==29) {
            if (vx<0.f && x<1800.f) s->dah.command=19;
            if (vx>=0.f && x>-1800.f) s->dah.command=20;
        } else if (id==30) {
            if (vx>0.f && x>1600.f) s->dah.command=23;
            if (vx<=0.f && x<-1600.f) s->dah.command=24;
        }
        if (s->dah.command) s->dah.triggered=true;
    }
    s->dah.left-=hypotf(vx,vz)*delta;
    if (s->dah.left<=0.f) {
        s->dah.phase=1;
        s->emc_action_timer=id==29?360.f:30.f;
    }
}

static void dh_impact(JhenState *s,unsigned index) {
    static const uint16_t damage[]={30,60,120,20}; /* FE9614, 831D48 */
    if (s->dah.charged) return;
    jhen_damage_ship(s,damage[index]);
    s->dah.charged=s->dah.impact_sound=true;
}

/* 940A9C -> 94A1C8 samples consecutive points of BE1DE0 Hermite tracks. */
static float dh_sample(const DhKey *k,unsigned count,float frame) {
    if (frame<=k->frame) return k->value;
    if (frame>=k[count-1].frame) return k[count-1].value;
    while (frame>k[1].frame) ++k;
    float dt=k[1].frame-k->frame,t=(frame-k->frame)/dt;
    float t2=t*t,t3=t2*t;
    return (2*t3-3*t2+1)*k->value + (3*t2-2*t3)*k[1].value +
        dt*((t3-2*t2+t)*k->outgoing+(t3-t2)*k[1].incoming);
}

static void dh_turn(JhenState *s,unsigned yaw) {
    s->yaw_u16=(uint16_t)yaw;
    s->yaw=(float)s->yaw_u16*(6.2831854820251465f/65536.f);
}

/* Foot contacts in 82A3A4 / 82A88C / 82AB0C. Motion 33 and 35
 * both loop between 126 and 1378. Consume the tail before the new head. */
static void dh_footfalls(JhenState *s,float prev,float frame) {
    static const struct { unsigned slow,fast,slot; int row; } hits[]={
        {70,70,0,15},{112,98,1,13},{178,172,0,-1},{170,172,1,-1},
        {600,590,0,14},{668,680,1,12},{780,780,0,-1},{804,806,1,-1},
        {1210,1200,0,15},{1316,1310,1,13}
    };
    bool rush=s->current_clip==0x35;
    for (unsigned i=0;i<sizeof hits/sizeof *hits;i++) {
        float at=rush?hits[i].fast:hits[i].slow;
        if (prev<at && frame>=at) {
            if (hits[i].row<0) jhen_clear_attack_slot(s,hits[i].slot);
            else jhen_request_attack_ex(s,hits[i].slot,hits[i].row+(rush?4:0),3);
        }
    }
}

/* MH4U 832888 -> 935AC8(6,9), then 8328A0 -> 927730(0) sets W+1DC.
 * 935954 reads that byte; 90E664/90E788 resume the script via 9394CC.
 * This is also the completion path for dives, turns and the cross-ship
 * jumps. A direct script request for 6/9 still waits in 82F9D4.
 * Keep the internal request and the wakeup in one motion transaction. */
static bool dh_submerge_and_resume(JhenState *s) {
    if (!dh_begin(s,6,9)) return false;
    s->emc_action_active=false;
    return true;
}

/* Airborne channels also bypass hull correction. 0204 only turns. */
static bool dh_air_motion(const JhenState *s) {
    if (!s->is_dahren || s->area!=1 || !s->emc_action_active ||
        s->phase2_loading || s->phase2_transfer_requested || s->action_cat!=7) return false;
    unsigned clip=s->current_clip;
    if (s->action_id==6) return clip==0x205 || (clip>=0x211 && clip<=0x215);
    return (s->action_id==7 || s->action_id==27) &&
        (clip==0x20a || clip==0x216 || clip==0x217);
}

/* 4U 90E440 -> B0762C -> 90E3F0 copies horizontal model travel back
 * into the record. Keep this independent of airborne wall handling. */
static bool dh_model_travel(const JhenState *s) {
    if (!s->is_dahren || !s->emc_action_active ||
        s->phase2_loading || s->phase2_transfer_requested) return false;
    unsigned id=s->action_id;
    switch (s->action_cat) {
    case 1: return id==1 || id==2 || id==4 || id==5 || id==6;
    case 2: return s->area==2;
    case 6: return (id==7 && (s->current_clip==7 || s->current_clip==9)) || id==36;
    case 7: return dh_air_motion(s) || id==2 || id==3 || id==4 ||
        (id>=9 && id<=10) || (id>=12 && id<=14) || (id>=19 && id<=22) ||
        ((id==29 || id==31) && s->current_clip==0x23b);
    case 10: return true; /* sequence playback uses the same model step */
    default: return false; /* includes 3/2 and 3/4, driven by FE9694/FE9704 */
    }
}

/* 9190C4 continues the same attack. Do not restart the serial with
 * each clip change. Interruptions and 6/9 use the ordinary full clear. */
static void dh_continue_attack(JhenState *s,unsigned clip,float rate) {
    uint8_t clear=s->atk_req.pending_clear;
    jhen_set_clip_ex(s,clip,4,rate,true);
    s->atk_req.pending_clear=(s->atk_req.pending_clear&~1u)|(clear&1u);
}

static bool dh_step(JhenState *s,float delta) {
    memcpy(s->prev_pos,s->pos,sizeof s->pos);
    if (s->phase2_loading || s->phase2_transfer_requested) return true;
    if (s->dah.gong_timer>0) s->dah.gong_timer-=delta;
    if (s->dah.reaction) {
        unsigned id=s->dah.reaction;
        s->dah.reaction=0;
        return dh_begin(s,10,id);
    }
    if (!s->emc_action_active) return dh_select(s);
    if (!s->native_motion_sample_ready || s->native_motion_clip!=s->current_clip) return false;
    float prev=s->anim_frame, frame=s->native_motion_frame;
    s->anim_frame=frame;
    /* 4U B05DF4 tests one cycle. GU can wrap to a nonzero loop
     * frame without leaving its end bit set. Only compare samples of
     * the same accepted clip; jhen_set_clip_start resets anim_frame. */
    bool wrapped=frame<prev;
    bool end=s->native_motion_ended || wrapped;
    /* 8334BC only for handler parameter 1. */
    if ((s->action_cat==1 && s->action_id==1) ||
        (s->action_cat==7 && (s->action_id==13 || s->action_id==14))) {
        if (s->yaw_u16>=0x4004) dh_turn(s,(unsigned)(s->yaw_u16-4.f*delta));
        else if (s->yaw_u16<=0x3ffc) dh_turn(s,(unsigned)(s->yaw_u16+4.f*delta));
        else dh_turn(s,0x4000);
        if (s->pos[2]>=49.3f) s->pos[2]-=.3f*delta;
        else if (s->pos[2]<=48.7f) s->pos[2]+=.3f*delta;
        else s->pos[2]=49.f;
    }
    if (s->action_cat==6) {
        switch(s->action_id) {
        case 6:case 25:case 35:
            if (s->current_clip==2) {
                static const float dive[][2]={{0,0},{300,1},{500,0},{645,-5},{720,-6},
                    {780,-16},{880,-4},{1045,0},{1200,4},{-1,0}};
                s->breach_visual_height+=dh_curve(dive,frame)*delta*s->motion_rate;
                if (end) return dh_submerge_and_resume(s);
                break;
            }
            if (s->current_clip==0x225) {
                if (end) jhen_set_clip_ex(s,2,30,1.f,true);
                break;
            }
            /* fall through */
        case 7:
            s->breach_visual_height+=dh_rise(s->current_clip,frame)*delta*s->motion_rate;
            if (s->breach_visual_height>630.f) s->breach_visual_height=630.f;
            if (end && s->current_clip==7) jhen_set_clip_ex(s,9,4,1.f,true);
            else if (end && s->action_id==35) {
                s->breach_visual_height=630.f;
                jhen_set_clip_ex(s,0x225,60,1.f,true);
            } else if (end) s->emc_action_active=false;
            break;
        case 11: {
            /* E0CBB8, flags 0x10. Both directions use clip 1. */
            const DireTurnTable turn={.begin=0,.end=180,.angle=32768};
            DireTurnState dir={.yaw=s->yaw_u16,.target=s->dah.turn_to};
            DireMotionClock clock={prev,frame,802,0,s->motion_rate,delta};
            dire_turn_apply(&dir,&clock,dire_turn_rate(&turn,&dir,&clock,true));
            dh_turn(s,dir.yaw);
            if ((unsigned)abs((int)(int16_t)(dir.target-dir.yaw))<=
                dire_turn_base(0,180,32768,s->motion_rate*.5f)) return dh_submerge_and_resume(s);
            break;
        }
        case 17: {
            float dx=s->emc.target_pos[0]-s->pos[0],dz=s->emc.target_pos[2]-s->pos[2];
            if (s->emc.route_1_to_2 && s->emc.area_commit_armed &&
                s->emc.area_transition_req==2 && s->area==1 && !s->emc.target_is_yaw &&
                !s->emc.target_is_hunter && s->emc.target_mappos_idx==0 &&
                hypotf(dx,dz)<=500.f && dh_live()) {
                s->phase2_transfer_requested=true;
                break;
            }
            float a=atan2f(dx,dz),dist=75.f*delta;
            s->pos[0]+=sinf(a)*dist;s->pos[2]+=cosf(a)*dist;
            s->dah.left-=dist;
            if (s->dah.left<=0.f) return dh_submerge_and_resume(s);
            break;
        }
        case 18:
            if (frame<=572.f) s->breach_visual_height-=7.f*s->motion_rate*delta;
            if (end) return dh_submerge_and_resume(s);
            break;
        case 20:
            s->breach_visual_height-=5.f*delta;
            if (s->breach_visual_height<=-2200.f) return dh_submerge_and_resume(s);
            break;
        case 22:case 24:case 26:
            s->emc_action_timer-=delta;
            if (end || s->emc_action_timer<=0) return dh_submerge_and_resume(s);
            break;
        case 14:{
            float dz=-1.25f*s->motion_rate*delta;
            s->pos[0]+=sinf(s->yaw)*dz;
            s->pos[2]+=cosf(s->yaw)*dz;
            if (end) s->emc_action_active=false;
            break;
        }
        case 31:case 33:case 34:{
            float step=delta*s->motion_rate;
            float f=frame>899.f?899.f:frame;
            bool a=s->action_id==31,b=s->action_id==33;
            const DhKey *x=a?dh31_x:b?dh33_x:dh34_x,*z=a?dh31_z:b?dh33_z:dh34_z;
            unsigned nx=a?19:b?35:34,nz=a?40:b?32:38,target=a?0xa800:0x8000;
            s->pos[0]+=step*(dh_sample(x,nx,f+1)-dh_sample(x,nx,f));
            s->pos[2]+=step*(dh_sample(z,nz,f+1)-dh_sample(z,nz,f));
            dh_turn(s,end?target:(unsigned)(s->dah.from_yaw+((float)target-s->dah.from_yaw)*frame/900.f));
            if (end) s->emc_action_active=false;
            break;
        }
        case 12:case 13:case 36:case 42:
            if (end) s->emc_action_active=false;
            break;
        case 40:case 41:
            if (s->current_clip==18) {
                s->emc_action_timer-=delta;
                if (s->emc_action_timer<=0) {
                    if (s->action_id==41) s->emc_action_active=false;
                    else jhen_set_clip_ex(s,19,30,1.f,true);
                }
            } else if (end) return dh_begin(s,6,42);
            break;
        case 15:case 23:
            s->emc_action_timer-=delta;
            if (s->emc_action_timer<=0) s->emc_action_active=false;
            break;
        case 16:
            s->emc_action_timer-=delta;
            if (s->emc_action_timer<=0) return dh_submerge_and_resume(s);
            break;
        case 9:
            if (end) s->emc_action_active=false;
            break;
        case 21:
            s->breach_visual_height+=4.f*delta;
            if (s->breach_visual_height>=630.f) {
                s->breach_visual_height=630.f;s->emc_action_active=false;
            }
            break;
        default:dh_move(s,delta);break;
        }
    } else if (s->action_cat==2 && s->action_id==4) {
        if (end && s->current_clip==0x36) jhen_set_clip_ex(s,0x37,20,1.f,true);
        else if (end) s->emc_action_active=false;
    } else if (s->action_cat==2) {
        if (frame<prev) {dh_footfalls(s,prev,1378);prev=126;}
        dh_footfalls(s,prev,frame);
        if (s->s2_walk_remaining<=0.f || (s->action_id!=0 && end)) {
            s->emc_action_active=false;
        } else {
            uint16_t goal=jhen_yaw_toward_xz(s->pos[0],s->pos[2],
                s->emc.target_pos[0],s->emc.target_pos[2],s->yaw_u16);
            jhen_showdown_steer(s,goal,(float)(unsigned)delta); /* 91AB28, rate 1 */
        }
    } else if (s->action_cat==1 && s->action_id==7) {
        s->emc_action_timer-=delta;
        if (s->emc_action_timer<=0) s->emc_action_active=false;
    } else if (s->action_cat==1 && (s->action_id==1 || s->action_id==2)) {
        if (prev<350 && frame>=350) {
            jhen_request_attack_ex(s,0,26,5);
            jhen_request_attack(s,1,62);
        }
        if (prev<550 && frame>=550) {
            jhen_request_attack(s,0,29);jhen_request_attack(s,1,32);
        }
        if (end) s->emc_action_active=false;
    } else if (s->action_cat==7 && (s->action_id==2 || s->action_id==12)) {
        if (prev<200 && frame>=200) {
            jhen_request_attack_ex(s,0,2,24);jhen_request_attack_ex(s,1,30,24);
        }
        if (prev<250 && frame>=250 && s->area==2 && s->pos[0]>5000.f) dh_impact(s,0);
        if (prev<266 && frame>=266) jhen_request_attack_ex(s,1,34,16);
        if (end) s->emc_action_active=false;
    } else if (s->action_cat==7 && s->action_id==3) {
        if (prev<305 && frame>=305) jhen_request_attack(s,0,63);
        if (end) s->emc_action_active=false;
    } else if (s->action_cat==7 && (s->action_id==10 || s->action_id==14)) {
        if (prev<290 && frame>=290) jhen_request_attack_ex(s,1,28,24);
        if (prev<310 && frame>=310) jhen_request_attack_ex(s,0,27,24);
        if (prev<324 && frame>=324) jhen_request_attack_ex(s,0,63,24);
        if (prev<326 && frame>=326 && s->pos[0]>5380.f) dh_impact(s,0);
        if (prev<334 && frame>=334) jhen_request_attack_ex(s,0,27,16);
        if (end) s->emc_action_active=false;
    } else if (s->action_cat==7 && (s->action_id==9 || s->action_id==13)) {
        if (dahren_4u_gong_refresh(7,s->action_id,1,s->current_clip,frame))
            s->dah.gong_timer=2.f;
        if (prev<560 && frame>=560) jhen_request_attack_ex(s,1,22,8);
        if (prev<620 && frame>=620) jhen_request_attack_ex(s,0,10,24);
        if (prev<650 && frame>=650) jhen_request_attack_ex(s,0,11,16);
        if (prev<680 && frame>=680 && s->area==2 && s->pos[0]>5200.f) {
            dh_impact(s,1);
            s->dah.siege_sound=true; /* 82DBF4 */
        }
        if (end) s->emc_action_active=false;
    } else if (s->action_cat==7 && s->action_id==21) {
        if (prev<1630 && frame>=1630 && s->area==2) dh_impact(s,2);
        if (end) s->emc_action_active=false;
    } else if (s->action_cat==7 && s->action_id==26) {
        if (prev<700.f && frame>=700.f) jhen_request_attack(s,0,24);
        if (end) s->emc_action_active=false;
    } else if (s->action_cat==7 && (s->action_id==29 || s->action_id==31)) {
        if (s->current_clip==0x235) {
            if (prev<558.f && frame>=558.f) jhen_set_clip_ex(s,0x23b,0,1.f,true);
        } else if (end) s->emc_action_active=false;
    } else if (s->action_cat==7 && s->action_id==25) {
        if (prev<470 && frame>=470) dh_impact(s,0);
        if (end) s->emc_action_active=false;
    } else if (s->action_cat==3 && (s->action_id==2 || s->action_id==4)) {
        /* 829964 starts in phase 2 at frame 570. 829C20, 829CEC and 829DE0 use +X. */
        float step=delta*s->motion_rate;
        /* 829884 phases 2-4 -> 91150C -> AAD5B0.
         * Mirror in local space, then rotate by the accepted heading.
         * Clips 4/8 have no horizontal bone-255 travel. */
        float local[3]={dh_curve(dh_jump_x,frame)*(s->action_id==4?-step:step),
                        0.f,dh_curve(dh_jump_z,frame)*step},world[3];
        jhen_rotate_root_delta_yaw(local,s->yaw_u16,world);
        s->pos[0]+=world[0];
        s->pos[2]+=world[2];
        float dy=dh_curve(dh_jump_y,frame)*step;
        if (s->dah.phase==1) {
            s->pos[1]+=dy;
            if (s->pos[1]<=0 && dy<0) {
                s->dah.phase=2;s->breach_visual_height=s->pos[1];s->pos[1]=0;
            }
        } else {
            s->breach_visual_height+=dy;
            if (!s->dah.phase && s->breach_visual_height>=0) {
                s->breach_visual_height=0;s->dah.phase=1;
            }
        }
        if (end) return dh_submerge_and_resume(s);
    } else if (s->action_cat==10) {
        /* FE98B4 / FE98DC, motion +18 == 6. 92AB74 -> 922288
         * evaluates +20 at the sampled frame; 915D7C adds speed * dt
         * to W+180 before 939114 tests completion. op22 still owns
         * the final submerged height, never the entire descent. */
        if (s->current_clip==0x302 || s->current_clip==0x306) {
            static const float recoil[][2]={{0,0},{420,0},{422,-26},{470,-26},{-1,0}};
            static const float dive[][2]={{0,-20},{130,-20},{132,0},{208,0},{-1,0}};
            s->breach_visual_height+=dh_curve(s->current_clip==0x302?recoil:dive,frame)*delta;
        }
        /* 833954, 834120 / 8341AC. Independent of the mouth and quake windows. */
        if (s->current_clip==0x333 && prev<10.f && frame>=10.f)
            jhen_request_attack(s,0,58);
        if (s->current_clip==0x334 && prev<230.f && frame>=230.f) {
            jhen_request_attack(s,0,36);
            jhen_request_attack(s,1,59);
        }
        if (s->current_clip==0x309) {
            /* FE988C: timer, then FE989C op 1 waits on the same channel. */
            if (!s->dah.phase) {
                s->emc_action_timer-=delta;
                if (s->emc_action_timer>0.f) return true;
                s->dah.phase=1;
            }
            if (end) {
                s->breach_visual_height=-2200.f;
                s->emc_action_active=false;
            }
        } else if (s->current_clip==0x336 || s->current_clip==0x33c) {
            /* Wait mask 4. Ignore loop wraps, including the first one. */
            s->emc_action_timer-=delta;
            if (s->emc_action_timer<=0.f)
                jhen_set_clip_ex(s,s->current_clip==0x336?0x334:0x33b,30,1.f,true);
        } else if (end && (s->current_clip==0x333 || s->current_clip==0x33a)) {
            bool mouth=s->current_clip==0x333;
            s->emc_action_timer=900.f;
            jhen_set_clip_ex(s,mouth?0x336:0x33c,mouth?10:0,1.f,true);
        } else if (end && s->current_clip==0x338) jhen_set_clip_ex(s,0x339,20,1.f,true);
        else if (end && s->current_clip==0x303) jhen_set_clip_ex(s,0x304,20,1.f,true);
        else if (end && s->current_clip==0x302) jhen_set_clip_ex(s,0x306,4,1.f,true);
        else if (end && s->current_clip==0x306) return dh_begin(s,6,22);
        else if (end) s->emc_action_active=false;
    } else if (s->action_cat==7 && s->action_id==6) {
        if (s->current_clip==0x204) {
            float left=500.f-frame+(s->dah.phase==0 ? 500.f : 0.f);
            if (left>0) {
                s->pos[0]+=(220.f-s->pos[0])*delta/left;
                if (s->pos[0]>220.f) s->pos[0]=220.f;
                unsigned v=(unsigned)(s->yaw_u16*delta/left);
                dh_turn(s,v>=s->yaw_u16?0:s->yaw_u16-v);
            }
            if (!end) {
                s->breach_visual_height+=7.861111164093018f*delta*s->motion_rate;
                if (s->breach_visual_height>630.f) s->breach_visual_height=630.f;
            }
            if (end && s->dah.phase==0) {
                ++s->dah.phase;jhen_set_clip_ex(s,0x204,0,1.f,true);
            } else if (end) {
                ++s->dah.phase;dh_turn(s,0);
                s->pos[0]=220.f;s->pos[1]=0.f;s->pos[2]=-19200.f;
                jhen_set_clip_ex(s,0x205,30,1.f,true);
                jhen_request_attack_ex(s,0,8,9); /* 82CB90..82CBCC */
            }
        } else {
            if (s->current_clip==0x212 && prev<2 && frame>=2) s->motion_rate=1.2f;
            if (s->current_clip==0x213 && prev<12 && frame>=12) s->motion_rate=1.5f;
            if (s->current_clip==0x214) {
                if (prev<42 && frame>=42 && !s->dah.triggered) {
                    s->dah.triggered=true;s->dah.command=18;
                }
                if (prev<90 && frame>=90) dh_impact(s,2);
            }
            s->breach_visual_height+=7.861111164093018f*delta*s->motion_rate;
            if (s->breach_visual_height>630.f) s->breach_visual_height=630.f;
            if (end) {
                if (s->current_clip==0x215) return dh_submerge_and_resume(s);
                unsigned next=s->current_clip==0x205 ? 0x211 : s->current_clip+1;
                dh_continue_attack(s,next,next==0x211?1.f:next<0x214?1.2f:1.5f);
            }
        }
    } else if (s->action_cat==7 && (s->action_id==19 || s->action_id==20)) {
        if (prev<414 && frame>=414 && !s->dah.triggered) {
            s->dah.triggered=true;s->dah.command=s->action_id==19?18:17;dh_impact(s,0);
        }
        if (end) s->emc_action_active=false;
    } else if (s->action_cat==7 && (s->action_id==7 || s->action_id==27)) {
        if (dahren_4u_gong_refresh(7,s->action_id,1,s->current_clip,frame)) s->dah.gong_timer=2.f;
        if (s->current_clip==0x216) {
            if (prev<346.f && frame>=346.f) dh_impact(s,1);
            if (!s->dah.triggered && prev<350.f && frame>=350.f) {
                s->dah.command=s->action_id==27?22:21;s->dah.triggered=true;
            }
        }
        if (end && s->current_clip==0x217) return dh_submerge_and_resume(s);
        if (end) dh_continue_attack(s,s->current_clip==0x20a?0x216:0x217,1.f);
    } else if (s->action_cat==7 && s->action_id==5) {
        if (prev<320.f && frame>=320.f) dh_impact(s,0);
        if (end) s->emc_action_active=false;
    } else if (s->action_cat==7 && s->action_id==22) {
        if (!s->dah.triggered && prev<380.f && frame>=380.f) {
            s->dah.command=18;s->dah.triggered=true;
            dh_impact(s,1);
        }
        if (end) s->emc_action_active=false;
    } else if (s->action_cat==7 && (s->action_id==1 || s->action_id==16)) {
        /* 82C0F8. The late contact replaces row 55 on the same slot. */
        if (prev<160.f && frame>=160.f) jhen_request_attack_ex(s,0,s->action_id==16?37:5,8);
        if (prev<180.f && frame>=180.f) jhen_request_attack(s,1,55);
        if (prev<196.f && frame>=196.f) jhen_request_attack_ex(s,1,s->action_id==16?38:6,16);
        if (prev<210.f && frame>=210.f) dh_impact(s,0);
        if (end) s->emc_action_active=false;
    } else if (s->action_cat==7 && (s->action_id==0 || s->action_id==15)) {
        if (prev<10.f && frame>=10.f) jhen_request_attack(s,1,55);
        if (prev<320.f && frame>=320.f) jhen_request_attack(s,1,s->action_id==15?57:56);
        if (prev<370.f && frame>=370.f) jhen_request_attack(s,0,s->action_id==15?44:1);
        if (!s->dah.triggered && prev<450.f && frame>=450.f) {
            s->dah.command=s->action_id==15?17:18;
            s->dah.triggered=true;
            dh_impact(s,0);
        }
        if (end) s->emc_action_active=false;
    } else if (s->action_cat==7 && s->action_id==4) {
        if (s->current_clip==0x219) {
            if (!s->dah.triggered && prev<100.f && frame>=100.f) {
                s->dah.command=s->yaw_u16<0x8000?17:18;
                s->dah.triggered=true;
            }
            if (prev<148.f && frame>=148.f) dh_impact(s,2);
            if (end) s->emc_action_active=false;
        } else if (end) dh_continue_attack(s,s->current_clip==0x20b?0x218:0x219,1.f);
    } else if (end) s->emc_action_active=false;
    return true;
}
