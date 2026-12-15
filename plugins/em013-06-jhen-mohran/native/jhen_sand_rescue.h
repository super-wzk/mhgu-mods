/* JP96 28A27B0 -> 28AF320/910/798 -> 28B3F6C(1).
 * Private GU hunter transport is the existing WaterSwim bank/action bridge.
 * Resource readiness, native state acceptance and clip acceptance are separate.
 */
#ifndef JHEN_SAND_RESCUE_H
#define JHEN_SAND_RESCUE_H
/* Native GU cModel owns the original bone255 root tracks. */

enum { JHEN_SAND_GROUP=16, JHEN_SAND_ACTION=0x86D1,
       JHEN_SAND_SINK=0, JHEN_SAND_RESCUE=1, JHEN_SAND_PULL=2, JHEN_SAND_CLIMB=3 };
typedef struct {
    uint32_t player, character;
    unsigned index, bank, phase, clip, climb_ticks;
    bool active, dispatched, restoring, climb_prompt_ready, cam_cut_done;
    float timer, vertical, offset[3], admission;
    float cam_release_blend, cam_last_eye[3], cam_last_tgt[3];
} JhenSandRescue;
static JhenSandRescue g_sand;
static uint32_t g_sand_resource, g_sand_scratch;

static bool jhen_sand_private(uint32_t p) {
    return read16(p+0x2506u)==JHEN_SAND_GROUP && read16(p+0x250Au)==JHEN_SAND_ACTION;
}

static bool jhen_sand_context(uint32_t p) {
    return p>=0x10000u && is_jhen_quest() && read8(p+0x1054u)==1u &&
        (int16_t)read16(p+0x13D6u)>0 && !(read8(p+0x2515u)&4u);
}

static bool jhen_sand_owned(uint32_t p) {
    return g_sand.active && g_sand.player==p &&
        g_sand.character==read32(p+0x13C4u) && jhen_sand_context(p) &&
        jhen_sand_private(p) &&
        read16(p+0x4B4u)==g_sand.bank*256u+g_sand.clip;
}

#include "jhen_rescue_rope.h"

static void jhen_sand_stop_velocity(uint32_t p) {
    for (unsigned i=0;i<3;i++) {
        writef32(p+0x1010u+4*i,0.f);
        writef32(p+0x1020u+4*i,0.f);
        writef32(p+0x1040u+4*i,0.f);
    }
}

static void jhen_sand_position(uint32_t p,const float xyz[3]) {
    for (unsigned i=0;i<3;i++) {
        writef32(p+0x40u+4*i,xyz[i]);
        writef32(p+0x1000u+4*i,xyz[i]);
    }
    write8(p+0x2ED0u,0u);
}

/* Source rec3C is set by 215C5D4 -> 2863BFC from the real player-list
 * index. GU276278 uses this same manager's array at +1C; never assume 0. */
static bool jhen_sand_player_index(Cpu *cpu,uint32_t p,unsigned *index) {
    uint32_t manager=read32(MAIN+0x1885B58u),local=0;
    if (!manager || !guest_invoke4(cpu,0x276278u,manager,0,0,0,&local) || local!=p) return false;
    for (unsigned i=0;i<4;i++) if (read32(manager+0x1Cu+4*i)==p) {
        *index=i; return true;
    }
    return false;
}

static bool jhen_sand_bind(Cpu *cpu,uint32_t p) {
    uint32_t result=0;
    if (!g_sand_scratch) {
            g_sand_scratch=alloc_guest(512u);
        if (!g_sand_scratch) return false;
        static const char key[]="player\\mot\\jhen\\m_sand";
        write_bytes(g_sand_scratch,key,sizeof(key));
    }
    if (!g_sand_resource) {
        uint32_t manager=read32(MAIN+0x2126A64u);
        if (!manager) return false;
        uint32_t load=read32(read32(manager)+0x30u);
        if (load<MAIN) return false;
        uint32_t args[]={manager,MAIN+0x2125210u,g_sand_scratch,1u};
        if (!guest_call(cpu,load-MAIN,args,4u,NULL,0u,&g_sand_resource) || !g_sand_resource) return false;
    }
    /* Keep the actual pending request: its loader is the readiness producer.
     * Releasing/re-requesting every update can starve asynchronous loading. */
    if (!(read32(g_sand_resource+0x50u)&1u)) return false;
    for (unsigned clip=0;clip<5;clip++) {
        if (!guest_invoke4(cpu,0xB49E54u,g_sand_resource,clip,0,0,&result) || !result) return false;
    }
    unsigned free_bank=0;
    for (unsigned bank=16;bank-->8;) {
        uint32_t value=read32(p+0xF04u+4*bank);
        if (value==g_sand_resource) {g_sand.bank=bank; return true;}
        if (!value && !free_bank) free_bank=bank;
    }
    if (!free_bank || !guest_invoke4(cpu,0x957400u,p,g_sand_resource,free_bank,0,&result) ||
        read32(p+0xF04u+4*free_bank)!=g_sand_resource) return false;
    g_sand.bank=free_bank;
    return true;
}

static bool jhen_sand_play(Cpu *cpu,unsigned clip) {
    uint32_t p=g_sand.player,result=0;
    /* Clear channel 1 blend layer so prior upper-body/weapon clips never mask
     * m_sand rescue/climb animation clips. */
    uint32_t clear_args[]={p,1u,0xFFFFu,0u};
    float fp[]={0.f,0.f,1.f};
    guest_call(cpu,0x53A06Cu,clear_args,4u,fp,3u,&result);
    uint32_t args[]={p,0u,g_sand.bank*1000u+clip,0u};
    if (!guest_call(cpu,0x53A06Cu,args,4u,fp,3u,&result) || !result ||
        read16(p+0x4B4u)!=g_sand.bank*256u+clip) return false;
    writef32(p+0x4F8u,1.f);
    writef32(p+0x638u,0.f);
    g_sand.clip=clip;
    return true;
}

/* GU's real contact query supplies surface1 (sand) /35 (wood), not a
 * guessed world height. The build check establishes that only the source
 * area1 g00 sea groups with original1000 map to this surface1. */
static bool jhen_sand_probe(Cpu *cpu,const float xyz[3],bool exclude_sand,float *height,unsigned *surface) {
    uint32_t manager=read32(MAIN+0x21270E0u),result=0;
    if (!manager || !g_sand_scratch) return false;
    uint32_t point=g_sand_scratch+128u,out=g_sand_scratch+160u,contact=g_sand_scratch+176u;
    float pos[4]={xyz[0],xyz[1],xyz[2],0.f};
    write_bytes(point,pos,sizeof(pos));
    if (!guest_invoke4(cpu,0x181EF0u,manager,contact,0,0,&result)) return false;
    uint32_t args[]={manager,point,point,1u,out,contact,0u,0u,0u};
    if (!guest_call(cpu,0x1819B8u,args,9u,NULL,0u,&result) || result!=1u) return false;
    *height=readf32(out); *surface=read8(contact);
    /* Source -1006 excludes its special1000 sea; source -6 admits it.
     * The converted g00 encodes that distinction as surface1. Retain GU's
     * own floor collection/selection and apply the source admission filter. */
    return isfinite(*height) && !(exclude_sand && dahren_ship_sea(dh_live(),*surface));
}

static void jhen_sand_yaw(uint32_t p,uint16_t yaw) {
    write32(p+0xFECu,yaw); write32(p+0x14A0u,yaw);
    float half=yaw*(3.14159265358979323846f/65536.f);
    writef32(p+0x50u,0.f); writef32(p+0x54u,sinf(half));
    writef32(p+0x58u,0.f); writef32(p+0x5Cu,cosf(half));
}

static void jhen_sand_anchor(void) {
    /* Source028B22D8 static initialization and102B5FEC. */
    static const float xyz[4][3]={{-152.f,0.f,2048.f},{181.f,0.f,2051.f},
                                {-152.f,0.f,2048.f},{181.f,0.f,2051.f}};
    uint16_t yaw=read16(g_sand.player+0xFECu);
    float angle=yaw*(6.2831853071795864769f/65536.f),s=sinf(angle),c=cosf(angle);
    float point[3]={xyz[g_sand.index][0]+g_sand.offset[0]*c+g_sand.offset[2]*s,
                    xyz[g_sand.index][1]+g_sand.offset[1],
                    xyz[g_sand.index][2]-g_sand.offset[0]*s+g_sand.offset[2]*c};
    jhen_sand_position(g_sand.player,point);
}

static bool jhen_sand_restore(Cpu *cpu) {
    uint32_t p=g_sand.player,result=0;
    g_sand.restoring=true;
    /* The proven native land chooser retains GU equipment/style selection.
     * Source28B3418 likewise chooses ordinary idle after real clip completion. */
    uint32_t args[]={p,0u,4u,0u,0u,0u,0u};
    if (!guest_call(cpu,0x2B6E94u,args,7u,NULL,0u,&result) || jhen_sand_private(p)) return false;
    jhen_rope_stop(cpu,false);
    jhen_sand_stop_velocity(p); g_sand.active=false; g_sand.restoring=false;
    g_sand.climb_prompt_ready=false; g_sand.climb_ticks=0u;
    g_sand.cam_cut_done=false; g_sand.cam_release_blend=0.f;
    g_sand.vertical=0.f;
    return true;
}

/* Match 3U 0x028AF3A0 -> 0x028A3620(p, 0, 0, 1) and GU 0x2BCBF0..0x2BCC20:
 * force-sheathe weapon on sand fall so climbing back onto the ship never stays weapon-drawn. */
static void jhen_sand_sheathe(Cpu *cpu, uint32_t p) {
    uint32_t result = 0u;
    if (!cpu || p < 0x10000u) return;
    uint32_t vt = read32(p);
    uint32_t fn = (vt >= MAIN) ? read32(vt + 0x46Cu) : 0u;
    if (fn >= MAIN) {
        guest_invoke4(cpu, fn - MAIN, p, 0u, 0u, 0u, &result);
    } else {
        guest_invoke4(cpu, 0x2A2560u, p, 0u, 0u, 0u, &result);
    }
     {
        guest_invoke4(cpu, 0x282FD8u, p, 0u, 0u, 1u, &result);
    }
}

static bool jhen_sand_enter_phase(Cpu *cpu,unsigned phase) {
    static const unsigned clip[4]={0u,1u,3u,4u};
    if (!jhen_sand_play(cpu,clip[phase])) return false;
    g_sand.phase=phase;
    g_sand.climb_prompt_ready=false;
    uint32_t p=g_sand.player;
    if (phase==JHEN_SAND_SINK) {
        jhen_sand_sheathe(cpu, p);
        g_sand.timer=0.f; g_sand.vertical=0.f;
        jhen_sand_yaw(p,0x8000u);
    } else if (phase==JHEN_SAND_RESCUE) {
        static const uint16_t yaw[4]={0x8000u,0x8000u,0x7000u,0x9000u};
        g_sand.vertical=0.f;
        g_sand.cam_cut_done=false;
        g_sand.cam_release_blend=0.f;
        g_sand.offset[0]=g_sand.offset[1]=0.f; g_sand.offset[2]=-1000.f;
        jhen_sand_yaw(p,yaw[g_sand.index]); jhen_sand_anchor();
    } else if (phase==JHEN_SAND_PULL) {
        g_sand.admission=30.f; jhen_sand_anchor();
    } else if (phase==JHEN_SAND_CLIMB) {
        g_sand.climb_ticks=0u;
    }
    jhen_sand_stop_velocity(p);
    return true;
}

static bool jhen_sand_climb_probe(Cpu *cpu,uint32_t p,float placed[3]) {
    float yaw=read16(p+0xFECu)*(6.2831853071795864769f/65536.f);
    float y=readf32(p+0x44u),height=0.f;
    float point[3]={readf32(p+0x40u)+55.f*sinf(yaw),y+210.f,
                    readf32(p+0x48u)+55.f*cosf(yaw)};
    unsigned surface=0;
    /* Source02899508: conditions5=[Y+60,Y+180],6=[Y+180,Y+210].
     * Check both actual ray origins; no synthesized deck height. */
    for (unsigned row=0;row<2;row++) {
        point[1]=y+(row?210.f:180.f);
        if (jhen_sand_probe(cpu,point,true,&height,&surface) &&
            height>=y+(row?180.f:60.f) && height<=point[1]) {
            /* Admission uses -1006; the actual source6/36 placement makes
             * a second query from Y+180 with -6, not the admission height. */
            point[1]=y+180.f;
            if (!jhen_sand_probe(cpu,point,false,&height,&surface)) return false;
            if (placed) {placed[0]=point[0]; placed[1]=height; placed[2]=point[2];}
            return true;
        }
    }
    return false;
}

static bool jhen_sand_climb_ready(Cpu *cpu,float placed[3]) {
    uint32_t p=g_sand.player,result=0;
    /* Source102B8230: predicate8016/command6. GU's fresh B button writes
     * common input token4 (sheathed) or token8 (unsheathed) at 0x27DB18..50. */
    if (g_sand.admission>0.f) return false;
    bool can_climb=jhen_sand_climb_probe(cpu,p,placed);
    g_sand.climb_prompt_ready=can_climb;
    if (!can_climb) return false;
    bool pressed=(guest_invoke4(cpu,0x285E2Cu,p,4u,0u,0u,&result) && result) ||
                 (guest_invoke4(cpu,0x285E2Cu,p,8u,0u,0u,&result) && result);
    return pressed;
}

static void jhen_sand_tick(Cpu *cpu) {
    uint32_t p=g_sand.player;
    float tick=readf32(p+0x1Cu)*0.5f;
    if (!(tick>0.f) || !isfinite(tick)) return;
    bool complete=(read8(p+0x4B6u)&4u)!=0u;
    if (g_sand.restoring) {jhen_sand_restore(cpu); return;}
    /* 951168 -> 954A68 consumes the unchanged source root once. */
    jhen_sand_stop_velocity(p);
    if (g_sand.phase==JHEN_SAND_SINK) {
        /* 28AF320 deliberately increments90 twice on step1. */
        g_sand.timer+=tick; g_sand.timer+=tick;
        if ((int)g_sand.timer>149) {
            if (!jhen_sand_enter_phase(cpu,JHEN_SAND_RESCUE)) jhen_sand_restore(cpu);
            return;
        }
        float point[3]={readf32(p+0x40u),readf32(p+0x44u),readf32(p+0x48u)};
        if (g_sand.vertical < -250.f) g_sand.vertical=-250.f;
        else {g_sand.vertical-=4.f*tick; point[1]-=4.f*tick; point[2]+=10.f*tick;}
        jhen_sand_position(p,point);
    } else if (g_sand.phase==JHEN_SAND_RESCUE) {
        if (complete && !jhen_sand_enter_phase(cpu,JHEN_SAND_PULL)) jhen_sand_restore(cpu);
        else jhen_sand_anchor();
    } else if (g_sand.phase==JHEN_SAND_PULL) {
        if (g_sand.admission>0.f) g_sand.admission-=tick;
        g_sand.offset[2]+=4.f*tick;
        if (g_sand.offset[2]>30.f) {
            g_sand.offset[2]=30.f;
            if (g_sand.clip!=2u && !jhen_sand_play(cpu,2u)) {jhen_sand_restore(cpu); return;}
        }
        jhen_sand_anchor();
        float point[3];
        if (jhen_sand_climb_ready(cpu,point)) {
            if (jhen_sand_enter_phase(cpu,JHEN_SAND_CLIMB)) {
                jhen_sand_position(p,point);
                if (host_log) host_log("[JhenSand] climb start clip=0x%x pos=(%.1f,%.1f,%.1f)\n",
                                       (unsigned)read16(p+0x4B4u),point[0],point[1],point[2]);
            } else jhen_sand_restore(cpu);
        }
    } else if (g_sand.phase==JHEN_SAND_CLIMB) {
        if (complete && g_sand.climb_ticks>0u) {
            if (host_log) host_log("[JhenSand] climb done ticks=%u frame=%.1f pos=(%.1f,%.1f,%.1f)\n",
                                   g_sand.climb_ticks,readf32(p+0x500u),
                                   readf32(p+0x40u),readf32(p+0x44u),readf32(p+0x48u));
            jhen_sand_restore(cpu);
        } else {
            g_sand.climb_ticks++;
        }
    }
}

static void jhen_sand_prepare(Cpu *cpu,uint32_t p) {
    unsigned index=0;
    if (g_sand.player==p) {
        g_sand.dispatched=false;
        if (g_sand.active && jhen_sand_owned(p)) {
            write8(p + 0x2ED0u, 0u);
        }
        if (g_sand.active && !jhen_sand_owned(p)) {
            /* Forced/native replacement already owns control. A surviving
             * private slot on area/quest departure uses the normal chooser. */
            if (g_sand.character==read32(p+0x13C4u) && jhen_sand_private(p) &&
                !(read8(p+0x2515u)&4u)) jhen_sand_restore(cpu);
            else {g_sand.active=false; g_sand.vertical=0.f; g_sand.restoring=false;}
        }
    }
    if (!is_jhen_quest() && g_sand_resource) {
        uint32_t result=0;
        if (guest_invoke4(cpu,0x887660u,g_sand_resource,0,0,0,&result)) g_sand_resource=0u;
    }
    if (!jhen_sand_context(p) || !jhen_sand_player_index(cpu,p,&index)) return;
    jhen_rope_prepare(cpu);
    if (g_sand.player!=p || g_sand.character!=read32(p+0x13C4u)) {
        memset(&g_sand,0,sizeof(g_sand)); g_sand.player=p;
        g_sand.character=read32(p+0x13C4u); g_sand.index=index;
    }
    if (!g_sand.active) {g_sand.bank=0u; jhen_sand_bind(cpu,p);}
}


/* SDK owns the group-16 dispatch and switch. Probe before selecting,
 * bind the clip only after GU accepts the private slot. */
static float jhen_sand_floor;
bool sand_matches(uint32_t p) {
    return p==g_sand.player && jhen_sand_context(p) && g_sand.character==read32(p+0x13C4u);
}
uint32_t sand_select(uint32_t p,uint16_t *value) {
    if (!sand_matches(p) || g_sand.active || !g_sand.bank || g_hunter_on_back ||
        read16(p+0x2506u)==JHEN_SAND_GROUP || readf32(p+0x44u)>80.f) return 0;
    Cpu c={0}; unsigned surface=0;
    float point[3]={readf32(p+0x40u),readf32(p+0x44u),readf32(p+0x48u)};
    if(!jhen_sand_probe(&c,point,false,&jhen_sand_floor,&surface) ||
       !dahren_ship_sea(dh_live(),surface) || point[1]-jhen_sand_floor>50.f)return 0;
    *value=0; return JHEN_SAND_ACTION;
}
bool sand_enter(uint32_t p,bool peer,uint16_t value) {
    Cpu c={0};
    if(peer || !sand_matches(p) || !jhen_sand_private(p) ||
       !jhen_sand_enter_phase(&c,JHEN_SAND_SINK))return false;
    float point[3]={readf32(p+0x40u),jhen_sand_floor,readf32(p+0x48u)};
    jhen_sand_position(p,point);
    g_sand.active=true; g_sand.dispatched=true;
    return true;
}
bool sand_update(uint32_t p) {
    Cpu c={0};
    if(!sand_matches(p) || !jhen_sand_private(p))return false;
    if(!jhen_sand_owned(p) || g_sand.restoring)return !jhen_sand_restore(&c);
    write32(p+0x2500u,read32(p+0x2500u)&~1u);
    if(!g_sand.dispatched){g_sand.dispatched=true;jhen_sand_tick(&c);}
    return jhen_sand_private(p);
}
void sand_release(uint32_t p) {
    if(g_sand.player!=p)return;
    Cpu c={0}; jhen_rope_stop(&c,false);
    g_sand.active=g_sand.restoring=g_sand.dispatched=g_sand.climb_prompt_ready=false;
    g_sand.vertical=0.f;
}
/* Exact 3U 0x0212321C + 0x02289824 L389-407 + 0x02287D48 sand-rescue camera:
 * - JHEN_SAND_SINK (6/0x34): normal 3U follow camera with 0x0227FAA8 floor+80 eye clamp
 *   (camera watches hunter sink and drift backward, never frozen!).
 * - JHEN_SAND_RESCUE (6/0x3e, f 0..116): instant cut behind hunter facing Dragonship stern
 *   (cam_yaw = player_yaw + 0x8000), tracking bone0 + rotate_y((0, 150, 60), player_yaw).
 * - JHEN_SAND_PULL (6/0x3d): smooth ease-out blend back to native follow camera (0x02287CF4). */
static void jhen_sand_apply_camera(uint32_t camera, uint32_t player, float floor) {
    if (!jhen_sand_owned(player) || g_sand.restoring) return;
    if (g_sand.phase == JHEN_SAND_RESCUE) {
        float b0[3] = {readf32(player + 0x40u), readf32(player + 0x44u), readf32(player + 0x48u)};
        uint32_t joints = read32(player + 0x494u), map = read32(player + 0x498u);
        if (joints >= 0x10000u && map >= 0x10000u) {
            unsigned ord = read8(map);
            if (ord < read32(player + 0x490u)) {
                float bx = readf32(joints + 160u * ord + 64u);
                float by = readf32(joints + 160u * ord + 68u);
                float bz = readf32(joints + 160u * ord + 72u);
                if (isfinite(bx) && isfinite(by) && isfinite(bz)) {
                    b0[0] = bx; b0[1] = by; b0[2] = bz;
                }
            }
        }
        uint16_t pyaw = read16(player + 0xFECu);
        float rad = (float)pyaw * (6.2831853071795864769f / 65536.f);
        float s = sinf(rad), c = cosf(rad);
        /* Exact 3U DAT_10029f68 = 150.0, DAT_10029f6c = 60.0 rotated by player_yaw */
        float tgt[3] = {b0[0] + 60.f * s, b0[1] + 150.f, b0[2] + 60.f * c};
        /* Place eye behind hunter (cam_yaw = player_yaw + 0x8000 -> -forward = (-s, 0, -c)) */
        float eye[3] = {tgt[0] - 420.f * s, tgt[1] + 75.f, tgt[2] - 420.f * c};
        if (isfinite(floor) && eye[1] < floor + 80.f) eye[1] = floor + 80.f;
        write_bytes(camera + 0x40u, eye, 12u);
        write_bytes(camera + 0x60u, tgt, 12u);
        /* GU pitch convention (jhen_cabin_camera.h:31): eye.y = tgt.y - dist*sin(pitch).
         * Negative pitch (-10 deg = 0xF8E0) places eye +75u above tgt looking toward stern,
         * and cam_yaw = (pyaw + 0x8000) = 0x0000 places eye at +Z looking -Z toward stern! */
        uint16_t cam_yaw = (uint16_t)((pyaw + 0x8000u) & 0xFFFFu);
        uint16_t cam_pitch = 0xF8E0u;
        for (unsigned i = 0u; i < 3u; i++) {
            write32(camera + 0x9D8u + 8u * i, cam_pitch);
            write32(camera + 0x9DCu + 8u * i, cam_yaw);
        }
        g_sand.cam_cut_done = true;
        memcpy(g_sand.cam_last_eye, eye, 12u);
        memcpy(g_sand.cam_last_tgt, tgt, 12u);
        g_sand.cam_release_blend = 1.0f;
    } else if (g_sand.phase == JHEN_SAND_PULL && g_sand.cam_release_blend > 0.001f) {
        float step = readf32(camera + 0x1Cu);
        if (!(step >= 0.1f && step <= 6.0f)) step = 1.0f;
        g_sand.cam_release_blend -= step * (1.0f / 28.0f);
        if (g_sand.cam_release_blend < 0.0f) g_sand.cam_release_blend = 0.0f;
        float w = g_sand.cam_release_blend;
        float eye[3], tgt[3];
        for (unsigned i = 0u; i < 3u; i++) {
            eye[i] = readf32(camera + 0x40u + 4u * i) * (1.0f - w) + g_sand.cam_last_eye[i] * w;
            tgt[i] = readf32(camera + 0x60u + 4u * i) * (1.0f - w) + g_sand.cam_last_tgt[i] * w;
        }
        if (isfinite(floor) && eye[1] < floor + 80.f) eye[1] = floor + 80.f;
        write_bytes(camera + 0x40u, eye, 12u);
        write_bytes(camera + 0x60u, tgt, 12u);
    }
}

static float jhen_sand_visual(uint32_t p) {
    /* Source2890620 copies rec134 into modelD34. Source2277B00 adds it
     * after final blend, separately from the physical recE4 displacement. */
    return jhen_sand_owned(p) && !g_sand.restoring ? g_sand.vertical : 0.f;
}

/* Actual common quest-hunter destructor, reached from weapon subclasses.
 * Release the module request on its game thread; native model destruction
 * owns the separately retained bank reference. */
static void hook_jhen_sand_destroy(Cpu *cpu) {
    if (cpu->r[0]==g_sand.player) {
        jhen_rope_stop(cpu,true);
        uint32_t result=0;
        if (g_sand_resource && guest_invoke4(cpu,0x887660u,g_sand_resource,0,0,0,&result))
            g_sand_resource=0u;
        memset(&g_sand,0,sizeof(g_sand));
    }
    call_prev_or_orig(cpu,49u);
}

/* Suppress GU sStage area-exit portal trigger (0x50005C) while private sand rescue/climb
 * is active (3U 0x028B3F6C plays all 154 frames of clip 4 climbing onto the stern shelf
 * (-152, 107.7, 1963 -> 1863) BEFORE entering the stern cabin door (-110, 1870) -> Area 0). */
static void hook_jhen_area_exit_check(Cpu *cpu) {
    if (is_jhen_quest() && jhen_sand_owned(g_sand.player) && !g_sand.restoring) {
        cpu->r[0] = 0u;
        return;
    }
    call_prev_or_orig(cpu, 70u);
}

/* Native GU HUD action prompt hook (0x60EBC0, reusing water_dragonator.h:270).
 * Action ID 6 maps to icon=80, btn=1 (B button Climb) in 0x60EBC0's table. */
static void hook_jhen_sand_prompt(Cpu *cpu) {
    uint32_t p=g_sand.player;
    bool show=is_jhen_quest() && jhen_sand_owned(p) && !g_sand.restoring &&
              g_sand.phase==JHEN_SAND_PULL && g_sand.climb_prompt_ready;
    bool facility=false;
    /* DH uses GU's selected SIS interaction (300424), never synthesize
     * prompt 12 from proximity before the action is available. */
    if (!show && !g_jhen.is_dahren) facility=jhen_facility_prompt(cpu,&p);
    if (!show && g_jhen.is_dahren && dh_owned()) p=jhen_facility_local(cpu);
    bool inspect=g_jhen.is_dahren && p>=0x10000u && dh_owned();
    uint32_t saved=(show || facility || inspect) ? read32(p+0x32B4u) : 0u;
    bool hidden=!show && !facility && inspect && dh_hide_prompt(p,saved);
    if (show || facility || hidden) write32(p+0x32B4u,show?6u:facility?12u:0u);
    call_prev_or_orig(cpu,58u);
    if (show || facility || hidden) write32(p+0x32B4u,saved);
}

/* Same six accepted private-action correction boundaries as WaterSwim.
 * They are released immediately on actual native preemption. */
#define JHEN_SAND_NATIVE_GUARD(name,index) \
    static void name(Cpu *cpu) { \
        if (jhen_sand_owned(cpu->r[0])) {cpu->r[0]=0u; return;} \
        call_prev_or_orig(cpu,index); \
    }
JHEN_SAND_NATIVE_GUARD(hook_jhen_sand_weapon,42u)
JHEN_SAND_NATIVE_GUARD(hook_jhen_sand_timed,43u)
JHEN_SAND_NATIVE_GUARD(hook_jhen_sand_floor,44u)
static void hook_jhen_sand_terrain(Cpu *cpu) {
    uint32_t p=cpu->r[0];
    if (jhen_sand_owned(p)) {cpu->r[0]=0;return;}
    call_prev_or_orig(cpu,46u);
    if (!g_jhen.is_dahren || p!=g_sand.player || !sand_matches(p) || g_hunter_on_back ||
        (g_facility.firing && p==g_facility.local) || g_facility_camera.hunter==p) return;
    DahrenDeckView v;
    if (!dh_view(&v) || !dh_tilt(&v)) return;
    uint32_t q=read32(MAIN+0x188ad90),a,b;
    if (!q || !guest_invoke4(cpu,0x3a5ed0,q,3,1,0,&a) || a ||
        !guest_invoke4(cpu,0x2a05b8,p,0,0,0,&b) || b) return;
    DahrenSlideInput s={
        .live=true,.task_clear=true,.player_clear=true,
        .area=read8(p+4180),.deck_id=read8(p+4195),.floor_id=read8(p+4197),
        .contact_flags=read8(p+4202),.mode=read8(p+9477),.group=read16(p+9478),
        .action=read16(p+9482),.player_flags=read32(p+9488),.player_delta=readf32(p+28),
        .clip=v.id,.reaction=5,.direction=dh_ship.holding?(v.id==19?0xc000:0x4000):read16(v.obj+364)
    };
    float dx=dahren_slide_dx(&s);
    if (dx!=0.f) writef32(p+64,readf32(p+64)+dx);
}
JHEN_SAND_NATIVE_GUARD(hook_jhen_sand_yaw,47u)
JHEN_SAND_NATIVE_GUARD(hook_jhen_sand_slope,48u)
#undef JHEN_SAND_NATIVE_GUARD
#endif
