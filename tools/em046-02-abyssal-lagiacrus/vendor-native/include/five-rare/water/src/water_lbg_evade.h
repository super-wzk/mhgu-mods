/* JP96 type6 -> common28C5880. Rows are LBG's own main/shot tables;
 * stamina and short hit-eligibility windows reuse the existing GU bridge. */
#include "../build/weapon-lightbowgun/motion-development/water_lbg_evade_data.h"
#include "../build/weapon-heavybowgun/motion-development/water_hbg_evade_data.h"
static unsigned water_lbg_evade_choose(unsigned table,float frame,bool moving,
    const uint32_t common[3],const uint32_t previous[3],float stamina,bool near_surface) {
    if(lbg.evade_table!=table) {
        lbg.evade_table=table;memset(lbg.evade_buffered,0,sizeof lbg.evade_buffered);
    }
    bool heavy=water_hbg_type(s.actor);
    const __typeof__(*water_lbg_evade_commands) *commands=heavy?water_hbg_evade_commands:water_lbg_evade_commands;
    unsigned count=heavy?sizeof water_hbg_evade_commands/sizeof *commands:sizeof water_lbg_evade_commands/sizeof *commands;
    for(unsigned n=0;n<count;n++) {
        const __typeof__(*water_lbg_evade_commands) *c=&commands[n];
        if(c->table!=table || (c->hi>0 && frame>c->hi) || frame<c->lo-c->buffer)continue;
        bool match=((common[c->token/32]|previous[c->token/32])&(1u<<(c->token%32)))!=0;
        if((c->condition&0x3fff)==23 && !moving)match=false;
        if(match)lbg.evade_buffered[n]=true;
        if(frame<c->lo)continue;
        if(!match && !(c->buffer>0 && lbg.evade_buffered[n]))continue;
        if(c->condition&0x8000) {
            if((c->extra==1 || c->extra==23) && stamina<150)continue;
            if((c->extra==22 || c->extra==23) && near_surface)continue;
        }
        return c->request;
    }
    return 0;
}
static void water_lbg_evade_input(uint16_t fresh,uint16_t held,bool restricted,float tick) {
    memcpy(lbg.evade_previous_common,lbg.evade_common,sizeof lbg.evade_common);
    memset(lbg.evade_common,0,sizeof lbg.evade_common);
    unsigned vertical=water_gl_b_step(&lbg.b_input,(fresh&0x80)!=0,(held&0x80)!=0,
        restricted,restricted?1:0,tick*.5f,lbg.stick);
    if(!restricted && (fresh&0x80)) {
        lbg.evade_common[0]|=1u<<4;
        WaterGlRequestAngles camera=water_weapon_camera_angles();
        bool projected=u32(s.actor+0x2540)==0;
        uint16_t direction=water_gl_relative_angle(lbg.stick.angle,projected,s.target_yaw,camera.yaw);
        if(lbg.stick.magnitude>=50) {
            unsigned request=water_gs_evade_choice(true,true,direction);
            unsigned token=request==25?68:request==26?69:request==100?64:65;
            if(token>=68 || projected || lbg.stick.magnitude>=12000)
                lbg.evade_common[token/32]|=1u<<(token%32);
        }
    }
    if(vertical&1)lbg.evade_common[1]|=1u;
    if(vertical&2)lbg.evade_common[1]|=2u;
    if(vertical&4)lbg.evade_common[2]|=1u<<(79-64);
}
static bool water_lbg_evade(unsigned request) {
    unsigned logical;
    switch(request) {
    case 23:logical=1064;break;case 24:logical=1066;break;
    case 25:logical=1061;break;case 26:logical=1060;break;
    case 27:logical=1062;break;case 100:logical=1068;break;
    case 101:logical=1069;break;default:return false;
    }
    /* GU's actual evade-distance consumers2C0FA4..FF0 include the
     * compound skills. Keep their effective lookup; use JP displacement. */
    static const unsigned skills[]={0xa6,0x10b,0x11d,0x13e};
    lbg.evade_distance=false;
    for(unsigned k=0;k<sizeof skills/sizeof *skills;k++) {
        uint32_t active=0;
        if(!invoke(0x2864c4,s.actor,skills[k],0,0,&active))return false;
        if(active){lbg.evade_distance=true;break;}
    }
    water_lbg_melee_clear();
    water_lbg_phase_cancel(&lbg.action);lbg.shot_owned=false;
    /* JP28B7D64/28B92F0 call28A2080 on all seven type6 entries.
     * A completed body dodge cannot retain E00's precision camera. */
    lbg.precision=(WaterLbgPrecision){0};
    lbg.mode=LBG_EVADE;lbg.evade_request=request;lbg.chord=(WaterAttackChord){0};
    lbg.aim_clock=0;lbg.evade_table=0;
    if(request!=27){s.target_yaw=u16(s.actor+0xfec);s.target_pitch=(int16_t)s.pitch;}
    return water_lbg_play(logical,request>=100?2:4,0,1) && water_evade_window_begin();
}
static void water_lbg_evade_extra(float frame,float tick,float local[3]) {
    /* Executed type6:28B8E64..9124/28B9820..992C. The source's
     * frame<20 branch adds8*source_tick*.5 only for25/26/27.
     * Vertical and100/101 keep their original root with no extra vector. */
    if(!lbg.evade_distance || frame>=20)return;
    float delta=4*tick;
    if(lbg.evade_request==25)local[0]-=delta;
    else if(lbg.evade_request==26)local[0]+=delta;
    else if(lbg.evade_request==27)local[2]+=delta;
}
static bool water_lbg_evade_select(bool moving,bool *taken) {
    unsigned table=0;
    if(lbg.mode==LBG_IDLE || lbg.mode==LBG_SWIM)table=water_hbg_type(s.actor)?0x102a801c:0x102a7dbc;
    else if(lbg.mode==LBG_ACTION)table=lbg.action.cancel_table;
    unsigned request=water_lbg_evade_choose(table,f32(s.actor+0x500),moving,
        lbg.evade_common,lbg.evade_previous_common,f32(s.actor+0x13e0),water_gl_near_surface());
    *taken=request!=0;
    return !request || water_lbg_evade(request);
}
