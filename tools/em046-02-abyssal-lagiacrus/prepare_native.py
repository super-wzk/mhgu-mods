"""Prepare the existing ARM C controllers for the SDK content plugin."""
import argparse
import ceadeus_native
from pathlib import Path
import re
import shutil
import subprocess


def edit(source, old, new):
    if source.count(old) != 1:
        raise ValueError(f"002 source no longer contains one copy of {old[:120]!r}")
    return source.replace(old, new)


def omit_hooks(source, rvas):
    lines = []
    for line in source.splitlines(keepends=True):
        offset = re.match(r"\s*\{0x([0-9a-fA-F]+)u?,0,\"", line)
        if offset is not None and int(offset[1], 16) in rvas:
            continue
        lines.append(line)
    return "".join(lines)


def bind_water_audio(source):
    source = edit(source, "static Hook hooks[]={", '#include "water_audio_owner.h"\nstatic Hook hooks[]={')
    for name in ("update", "clock", "command"):
        source = edit(source, f",water_weapon_audio_{name}_hook}}", f",water_audio_{name}_site}}")
    return source


def bind_water_weapons(source):
    # Two distinct GU entries per bowgun operation. Preserve their own fallback.
    sites = {
        0x1188b94: ("water_lbg_host_close_camera_hook", "water_hbg_close_site"),
        0x1195498: ("water_lbg_host_close_camera_hook", "water_lbg_close_site"),
        0x11891fc: ("water_lbg_muzzle_hook", "water_hbg_muzzle_site"),
        0x1195e38: ("water_lbg_muzzle_hook", "water_lbg_muzzle_site"),
        0x1189ee4: ("water_lbg_selection_gate_hook", "water_hbg_select_site"),
        0x1196cd8: ("water_lbg_selection_gate_hook", "water_lbg_select_site"),
        0x1720d4: ("water_room_hit_hook", "water_hit_owner_site"),
        0x288738: ("water_weapon_attachment_hook", "water_attachment_owner_site"),
        0x2a3018: ("water_hbg_host_ammo_flags_hook", "water_ammo_owner_site"),
    }
    source = edit(source, '#include "water_audio_owner.h"',
                  '#include "water_weapon_owner.h"\n#include "water_audio_owner.h"')
    for rva, (previous, current) in sites.items():
        row = re.search(rf'\{{0x{rva:x},0,"[^"]+",{previous}\}}', source)
        if not row:
            raise ValueError(f"Missing GU water hook {rva:#x} ({previous})")
        source = edit(source, row[0], row[0].replace("," + previous, "," + current))
    return source


def hunter(source):
    source = edit(source, "enum { MAIN=0x200000, QUEST=11503, GROUP=16, SLOT=0x81e0 };",
                  """enum { MAIN=0x200000, QUEST=11503, GROUP=16, SLOT=0x81e0 };
typedef struct { uint32_t common[4],weapon[4]; uint16_t angle; int16_t strength; uint32_t auxiliary; } SwimInput;
static const SwimInput *swim_input;
extern void water_rt_on_quest_exit(void);
extern bool water_rt_quest_is_ruins(uint32_t);
extern bool water_rt_quest_is_tainted(uint32_t);
extern bool water_rt_quest_active(void);
extern uint8_t water_rt_quest_motion_bank(uint32_t);
extern bool water_rt_quest_giant_hurt(uint32_t);
extern bool water_rt_species_giant_camera(uint32_t);
extern bool abyssal_water_weapon_allowed(void);
extern uint32_t abyssal_equipped_weapon(void);""")
    source = edit(source, "id==11582u || id==11586u || id==11583u", "water_rt_quest_is_ruins(id)")
    source = edit(source, "return id==11503u || id==11584u;", "return water_rt_quest_is_tainted(id);")
    source = edit(source,
                  'const char *path=quest_is_m14()?"player\\\\mot\\\\water\\\\m_sw14":\n'
                  '            (swim_quest_id()==11582u?"player\\\\mot\\\\water\\\\m_sw07":"player\\\\mot\\\\water\\\\m_swce");',
                  'uint8_t mb=water_rt_quest_motion_bank(swim_quest_id());\n'
                  '        const char *path=mb==3?"player\\\\mot\\\\water\\\\m_sw14":\n'
                  '            (mb==1?"player\\\\mot\\\\water\\\\m_sw07":"player\\\\mot\\\\water\\\\m_swce");')
    source = edit(source, "return water_quest_id(id) && stage && (read32(stage+0x48)&255)==1;",
                  "return water_rt_quest_active();")
    source = edit(source, "static bool enter_water_state(bool idle) {\n    if(quest_is_m14() && !five_water_allowed(s.actor))return false;",
                  """static bool enter_water_clip(unsigned clip,float blend) {
    if(!abyssal_water_weapon_allowed())return false;""")
    source = edit(source, "if(!invoke(0x2ab670,a,GROUP,SLOT,0,&r) || !private_action(a))return false;",
                  """if(!private_action(a))return false;
    s.clip=~0u;
    if(!play(clip,blend))return false;""")
    source = edit(source, "s.swimming=true;s.pitch=0;s.stop_delay=0;s.clip=~0u;",
                  "s.swimming=true;s.pitch=0;s.stop_delay=0;")
    source = edit(source,
                  '    if(idle && !play(0,6)){water_set_fault(__FILE__,__LINE__);event("native playback failed; controller held");return false;}\n', "")
    source = edit(source, "static bool enter_water(void){return enter_water_state(true);}", """
enum ReturnKind { NONE, GS_RETURN, GL_RETURN, LANCE_RETURN, SNS_RETURN, HBG_RETURN,
                  COUNTER_RETURN, HURT_RETURN, ITEM_RETURN, CONTINUE_RETURN };
static void defer_swim(unsigned kind,unsigned value) {
    s.resume_kind=kind;s.resume_value=value;s.resume_actor=s.actor;s.resume_area=s.area;
    s.resume_pitch=s.pitch;s.resume_target=s.target_pitch;
}
""")
    source = edit(source, "bool swimming,dispatched,fault,actor_valid;", """bool swimming,dispatched,fault,actor_valid;
    unsigned resume_kind,resume_value,resume_actor,resume_area;
    float resume_pitch;int16_t resume_target;""")
    source = edit(source, '    bool initial=a==s.actor', """    if(a!=local_actor && quest_active()){
        Cpu *prev=active_cpu;active_cpu=c;
        if(quest_hunter(a))init_actor(a);
        active_cpu=prev;
    }
    bool initial=a==s.actor""")
    # GU placement can precede the first main update. Only restore Y after the
    # area, status and initial group agree. Never write from matches().
    source = edit(source, '    if(local){water_gl_heat_sync();', """    if(local){
        unsigned area=u8(a+0x1054);
        if(!s.swimming)s.area=area;
        if(s.camp_return_pending && area==0 && f32(a+0x44)>50 && eligible_group(u16(a+0x2506))){
            s.camp_return_pending=false;*(uint8_t*)(GB+a+0x2505)=0;
        }
        if(!s.camp_return_pending && !s.swimming)acquire_initial_water(a);
    }
    if(local){water_gl_heat_sync();""")
    source=source.replace("u16(a+0x140c)", "(swim_input?swim_input->angle:u16(a+0x140c))")
    start=source.index("static void dispatch_hook(Cpu *c) {")
    forced=source.index("        water_gs_cancel();",source.index("    if(forced(a))",start))
    cancels=source[forced:source.index("        if(s.swimming)",forced)]
    public=source.index("    bool alive=",forced)
    end=source.index("    /* Incoming damage,",public)
    retained=source[public:end].replace("if(dispatch_water_faint(c))return;", "")
    begin=source.index("    if(!s.native_carve && alive",end)
    end=source.index("    if(gs.native_guard_reaction",begin)
    retained+=source[begin:end]
    retained=retained.replace("original(c,MAIN+0x282da8);","c->r[0]=UINT32_MAX;")
    source=source[:start]+"""static void swim_cancel_live(void) {
"""+cancels+"""
}
static void retained_update(Cpu *c) {
    uint32_t a=c->r[0];unsigned area=u8(a+0x1054);
"""+retained+"""
    if(eligible_group(group))defer_swim(CONTINUE_RETURN,0);
    c->r[0]=s.resume_kind?0:UINT32_MAX;
}
"""+source[source.index("/* Source212A22C",end):]
    source = edit(source, "        if(dragon.manager || dragon.camera)dragon_reset();",
                  "        if(!s.actor_valid){original(c,MAIN+0x29b8e8);active_cpu=old;return;}\n"
                  "        water_rt_on_quest_exit();\n"
                  "        if(dragon.manager || dragon.camera)dragon_reset();")
    source = edit(source, '    const char registry_name[]="mhgu::WeaponRegistryV7";\n    memcpy((void*)(GB+scratch+1632),registry_name,sizeof registry_name);\n', '')
    source = edit(source,
                  "if(water_gs_tick(tick) || water_gl_tick(tick) || water_ls_tick(tick) || water_sns_tick(tick) || water_db_tick(tick) || water_lance_tick(tick) || water_hm_tick(tick) || water_hh_tick(tick) || water_sa_tick(tick) || water_bow_tick(tick) || water_lbg_tick(tick))return;",
                  "if(water_gs_tick(tick) || water_gl_tick(tick) || water_ls_tick(tick) || water_sns_tick(tick) || water_db_tick(tick) || water_lance_tick(tick) || water_hm_tick(tick) || water_hh_tick(tick) || water_sa_tick(tick) || water_bow_tick(tick) || water_lbg_tick(tick))return;\n"
                  "    if((int32_t)u32(a+0x2898)>=50 && s.area && !s.hurt_active){if(!water_weapon_request_stun())water_set_fault(__FILE__,__LINE__);return;}")
    source = bind_water_weapons(bind_water_audio(source))
    # HCM1 owns action dispatch; water_shared_sites owns 0x22350 and 0x29B8E8 (R3).
    # 0x29FEBC, 0x2E9720, 0x2E91FC are single-caller functions invoked only from
    # 0x29B8E8; hunter_bridge.c guards their call sites (0x29C014, 0x29C200,
    # 0x29C22C) plus 0x29BFEC (0x2806E0) to eliminate C02 interpreter bypasses
    # when combined with Jhen Mohran's +8 hooks.
    # Item projectile and pure diagnostic item-effect observation (0x2FAFC4) are omitted.
    # WR06-A2: Family-36 hammer/HH wave (0x46991C, 0x469A18) uses private instance vtable.
    # WR06-B1: Family-46 SA discharge shell (0x474A2C, 0x474D90) uses private instance vtable.
    # WR06-B2: Family-52 bow ordinary/arc-parent arrow (0x4784B8, 0x47957C) uses private instance vtable.
    # WR06-B3: Family-53 bow arc-child shell (0x47BBD0, 0x47BF88) uses private instance vtable.
    # Main SDK owns 2806E0. Only the quest caller needs the 29BFEC guard.
    # The other three calls belong to lobby companions, lobby players and preview.
    return omit_hooks(source, {
        0x2806E0,
        0x22350, 0x29B8E8,
        0x29FEBC, 0x2E9720, 0x2E91FC,
        0x46991C, 0x469A18,
        0x474A2C, 0x474D90,
        0x4784B8, 0x47957C,
        0x47BBD0, 0x47BF88,
        0x48C4F0, 0x29B7D4, 0x282DA8, 0x2B8178, 0x1FED90, 0x1FF308, 0x2B2928,
        0x2E846C, 0x2EE508, 0x94E2A4, 0x175FF4, 0x178B00, 0x2FAFC4,
        0x26E64, 0x255CC, 0x2A8A88, 0x282624, 0x32A104, 0x16DB68, 0x169548,
        0x53AAD8, 0x152960, 0x47C68C, 0x1F90,
        0x11BAD38, 0x11C11D0, 0x11C12EC, 0x6487CC, 0x11AA34C,
        0x11AA480, 0x119ED98, 0x308B3C, 0x11A75F8,
    })


def discharge_sequence(source):
    # Subtypes 4/5 don't consume the fixed 32-angle table. Share the
    # existing shell clock, motion check, transform and native collision.
    source = edit(source, "uint16_t owner_motion;", "uint16_t seed, owner_motion;")
    start = source.index("/* Source request 7/7")
    end = source.index("    s->generated = 0;", start)
    source = source[:start] + '''#include "abyssal_discharge.h"

static inline int ab_area208_init(ABArea208 *s, unsigned subtype,
        uint16_t serial, uint16_t decoded_motion, const float origin[3],
        int32_t cached_yaw) {
    unsigned i;
    unsigned max_generated = subtype == 4 ? 20 : subtype == 5 ? 60 : 30;
    s->used = 0; s->seed = s->serial = serial; s->owner_motion = decoded_motion;
''' + source[end:]
    start = source.index("static inline int ab_area208_position(")
    end = source.index("    e->source_row = 0;", start)
    source = source[:start] + '''static inline int ab_area208_position(ABArea208 *s, ABArea208Emission *e) {
    float p, y, radius, z;
    unsigned i;
    e->generated = s->generated + 1u;
    if (s->subtype >= 4) {
        e->slot = UINT32_MAX;
        radius = ab_discharge_scatter(s, e);
    } else {
        int slot = ab_area208_next_slot(s->serial, s->generated, s->used);
        if (slot < 0) return AB_AREA208_INVALID;
        s->used |= UINT32_C(1) << (unsigned)slot;
        e->slot = (unsigned)slot;
        e->pitch = ab_area208_angles[slot][0];
        e->yaw = (int32_t)((uint32_t)s->cached_yaw + (uint32_t)ab_area208_angles[slot][1]);
        e->interval = e->generated == 2u * (s->max_generated / 5u) ? 30.0f : 3.0f;
        radius = s->subtype == 1u ? 1000.0f : 500.0f;
    }
''' + source[end:]
    source = edit(source, "\n    radius = s->subtype == 1u ? 1000.0f : 500.0f;\n", "\n")
    source = edit(source, "    int slot;\n", "")
    start = source.index("\n    slot = ab_area208_next_slot")
    end = source.index("    ++s->generated;", start)
    return source[:start] + '''
    if (ab_area208_position(s, e) != AB_AREA208_EMIT) return AB_AREA208_INVALID;
''' + source[end:]


def discharge_controller(source):
    source = edit(source, "static struct { uint32_t object,owner,ref,vtable; ABArea208 sequence; } area208;",
                  """typedef struct { uint32_t object,owner,ref,vtable; ABArea208 sequence; } Area208Carrier;
static Area208Carrier discharges[2];""")
    # Each wave has its own GU object and lifetime. Only a quest/actor
    # cleanup may retire both, even if the two updates overlap.
    source = edit(source, "static bool area208_owned(void) {", "static bool area208_owned(const Area208Carrier *area) {")
    source = edit(source, "static void area208_stop(void) {", "static void area208_retire(Area208Carrier *area) {")
    source = edit(source, "static bool source_area208_shell(unsigned parameter) {", """static void area208_stop(void) {
    area208_retire(&discharges[0]);
    area208_retire(&discharges[1]);
}
static bool source_area208_shell(unsigned subtype) {
    Area208Carrier *area=&discharges[subtype==5];""")
    source = edit(source, "    if(object==area208.object && !area208_owned())",
                  """    Area208Carrier *area=&discharges[object==discharges[1].object];
    if(object==area208.object && !area208_owned())""")
    source = source.replace("area208_owned()", "area208_owned(area)")
    source = source.replace("memset(&area208,0,sizeof area208)", "memset(area,0,sizeof *area)")
    source = re.sub(r"\barea208\.", "area->", source)
    source = source.replace("area208_stop();return false;", "area208_retire(area);return false;")
    source = source.replace("area208_stop();active_cpu=old;", "area208_retire(area);active_cpu=old;")
    source = edit(source, "&area->sequence,parameter,serial", "&area->sequence,subtype,serial")
    source = edit(source, "origin,(int32_t)u32(ab.record+84),30)", "origin,(int32_t)u32(ab.record+84))")
    source = edit(source, r'single_object=1 max=30\n",object,serial);',
                  r'subtype=%u max=%u\n",object,serial,subtype,area->sequence.max_generated);')
    source = edit(source, "static void source_area208_attack(void) {", "static void source_area208_attack(int parameter) {")
    return edit(source, '''    if(!frame_crossed(220,&crossed) ||
       (crossed && !source_area208_shell(u8(a+0x73e1)==15?1:0)) ||
       !frame_crossed(230,&crossed) ||''', '''    /* JP 24252C4 skips emission for fatigue. 24257A4/24257D4
     * submit two waves in rage. All four variants continue to body and end. */
    if(parameter!=2) {
        if(!frame_crossed(220,&crossed)){block("source208 launch gate unavailable");return;}
        if(crossed && !source_area208_shell(parameter==3?4:1-parameter))block("source208 shell emission failed");
    }
    if(parameter==3) {
        if(!frame_crossed(330,&crossed)){block("source208 second gate unavailable");return;}
        if(crossed && !source_area208_shell(5))block("source208 second emission failed");
    }
    if(!frame_crossed(230,&crossed) ||''')


def monster_progress(source):
    # Keep failed calls local to the executing step. The next update may
    # already be a reaction, a death request, or a new interpreter decision.
    source = edit(source, "AB_DEATH_WAIT,AB_BLOCKED,AB_TURN", "AB_DEATH_WAIT,AB_TURN")
    source = edit(source, "    bool fault;", """    const char *last_error;
    unsigned error_update, rejected_contacts;
    unsigned continuation;
    uint16_t finishing_pair, finishing_serial;""")
    start = source.index("    /* Always retain the first failure")
    end = source.index('log_line(\n', start)
    source = source[:start] + "    if(log_line && ab.events++<96)" + source[end:]
    start = source.index("static void block(const char *why) {")
    end = source.index("static void initial_visibility", start)
    source = source[:start] + '#include "abyssal_progress.h"\n' + source[end:]
    source = edit(source, "    if(ab.fault){c->r[0]=0;active_cpu=old;return;}\n", "")
    source = edit(source, "!ab.script_started || ab.fault ||", "!ab.script_started ||")
    source = edit(source, "        if(!ab.fault) {", "        {")
    source = source.replace("!ab.fault && ", "").replace(" && !ab.fault &&", " &&")
    if "ab.fault" in source:
        raise ValueError("Unhandled 002 persistent fault consumer")
    source = edit(source, "        if(!invoke(0xc46c8,a,0,0,0,&r) || !source_mouth_shell(clip==94?0x48:0x47)) {\n"
                  '            block("source mouth target refresh or native shell creation failed");return;\n'
                  "        }\n        ab.followup_armed=true;", '''        /* 2428EA8, 24292C8 and 242AB94 continue after emission. */
        ab.followup_armed=true;
        if(!invoke(0xc46c8,a,0,0,0,&r))block("mouth target refresh unavailable");
        else if(!source_mouth_shell(clip==94?0x48:0x47))block("mouth shell emission failed");''')
    source = edit(source, 'if(!source_close_shell(strong?8:3)){block("native close electrical shell creation failed");return;}',
                  'if(!source_close_shell(strong?8:3))block("native close electrical shell creation failed");')
    source = discharge_controller(source)
    source = edit(source, 'if(!created){block("source220 triple native submission unavailable; source900 retained");return;}',
                  'if(!created)block("source220 triple native submission unavailable; source900 retained");')
    source = edit(source, "    if(!arc && !boot.requested) {\n        boot.requested=true;\n"
                  "        if(!invoke(0x15334c,manager,species,0,0,&r))boot.failed=true;",
                  "    if(!arc && !boot.requested) {\n        boot.requested=invoke(0x15334c,manager,species,0,0,&r) && r;")
    source = edit(source, " || boot.failed)goto wait;", ")goto wait;")
    source = edit(source, "        boot.bound=true;", "        boot.bound=true;boot.failed=false;")
    source = edit(source, '    if(!source_natural_begin()){block("original natural root resource not ready");return false;}',
                  '    if(!source_natural_begin()){block("original natural root resource not ready");ab.state=AB_OFF;return false;}')
    source = edit(source, "    if(!invoke(0x7dc2c,ab.actor,slot,row,flags,&r) || !r)return false;", r'''    /* GU can decline an elapsed contact. 3U 25B5F90 callers advance
     * their action after submission, including the second slot of a pair. */
    if(!invoke(0x7dc2c,ab.actor,slot,row,flags,&r))return false;
    if(!r) {
        ab.rejected_contacts++;
        if(fault_host_log && ab.rejected_contacts<=12)
            fault_host_log("[WaterAbyssal] declined contact row=%u slot=%u clip=%u frame=%.2f\n",
                           row,slot,u16(ab.actor+0x4b4),f32(ab.actor+0x500));
        return true; /* Submission ran. Only accepted contacts count below. */
    }''')
    start = source.index("static bool source_complete(void) {")
    end = source.index("static bool source_script_begin(unsigned slot) {", start)
    source = source[:start] + '#include "abyssal_continuation.h"\n' + source[end:]
    source = edit(source, "    bool new_reaction=category==11 || (category==10 &&", '''    if(ab.continuation && resume_completion(a)) {
        observe_hp();c->r[0]=0;active_cpu=old;return;
    }
    bool new_reaction=category==11 || (category==10 &&''')
    return source


def flight_controller(source):
    source = edit(source, '#include "abyssal_progress.h"',
                  '#include "abyssal_progress.h"\n#include "abyssal_flight.h"')
    source = edit(source, '''    if(!call(0x4a2790,args,7,NULL,0,&ignored))return false;
    ab.electrical_shells++;
    if(log_line && ab.electrical_shells<=24)''', '''    if(!call(0x4a2790,args,7,NULL,0,&ignored))return false;
    flight_begin(object,args[2],1,serial);
    ab.electrical_shells++;
    if(log_line && ab.electrical_shells<=24)''')
    source = edit(source, '''        special_object_stop(s);return false;
    }
    ab.electrical_shells++;''', '''        special_object_stop(s);return false;
    }
    if(!stationary)flight_begin(object,row,2,serial);
    ab.electrical_shells++;''')
    source = edit(source, '    if(entry>=MAIN)invoke(entry-MAIN,object,1,0,0,&r);',
                  '    if(object)flight_end(object);\n    if(entry>=MAIN)invoke(entry-MAIN,object,1,0,0,&r);')
    begin = source.index('        /* Source27C3EC8 ->27AE840 ->212F568')
    end = source.index('        ab_special_shell_motion(', begin)
    source = source[:begin] + source[end:]
    begin = source.index('        /* Native class230 still owns owner lifetime')
    end = source.index('        source_mouth_motion(object);', begin)
    source = source[:begin] + source[end:]
    return source


def mouth_controller(source):
    source = edit(source,
                  'static bool source_mouth_owned(uint32_t object) {\n'
                  '    uint32_t ref=read32(object+4972),variant=ref?(read32(ref+8)&255u):UINT32_MAX;\n'
                  '    return read32(object)==MAIN+0x17cb9f0 && ref &&',
                  'static bool source_mouth_owned(uint32_t object) {\n'
                  '    uint32_t ref=read32(object+4972),variant=ref?(read32(ref+8)&255u):UINT32_MAX;\n'
                  '    return ab_shell230_vtable_is_private(read32(object)) && ref &&')
    source = edit(source, '    if(u8(object+4)!=1)return;',
                  '    if(u8(object+4)!=1)return;\n    flight_end(object);')
    source = edit(source, '        original(c,MAIN+0x3fa3a4);', '''        original(c,MAIN+0x3fa3a4);
        if(special) {
            if(special_object_owned(special) && u8(object+4)==1)flight_sweep(object);
            else flight_end(object);
        }''')
    source = edit(source, '    if(u8(object+4)!=1)goto finished;',
                  '    if(u8(object+4)!=1){flight_end(object);goto finished;}')
    source = edit(source, '        source_model200_end(object,false);',
                  '        flight_end(object);\n        source_model200_end(object,false);')
    source = edit(source, '    step_cost[1]=water_cost_now()-segment;', '''    if(!blast && flight_hit(object)) {
        source_mouth_end(object,NULL,2,false);
        goto finished;
    }
    step_cost[1]=water_cost_now()-segment;''')
    begin = source.index('            /* JP96 27C3EC8')
    end = source.index('            source_mouth_motion(object);', begin)
    source = source[:begin] + source[end:]
    source = edit(source, '''                mouth_contact.object=0;
            }
            step_cost[3]''', '''                mouth_contact.object=0;
            } else if(!blast && u8(object+4)==1)flight_sweep(object);
            step_cost[3]''')
    return source


def action_routes(source):
    start = source.index("static bool source_pair(uint32_t a) {")
    end = source.index("static bool clear_attack(void)", start)
    source = source[:start] + source[end:]
    source = edit(source, "static void dispatch_hook_inner(Cpu *c) {",
                  '#include "abyssal_actions.h"\nstatic void dispatch_hook_inner(Cpu *c) {')
    start = source.index("    if(!source_pair(a)) {")
    end = source.index("    bool changed=ab.state!=requested", start)
    source = source[:start] + '''    uint32_t parameter=0;
    enum WaterRoute route=water_route(category,action,&parameter);
    if(route==WATER_UNKNOWN) {
        block("unmapped water action");
        c->r[0]=0;active_cpu=old;return;
    }
#if WATER_ABYSSAL_TURN_DEVELOPMENT
    unsigned requested=route==WATER_REST?AB_SOURCE_REST:
        (category==7 || action==3)?AB_MELEE:route==WATER_TURN?AB_TURN:
        route==WATER_APPROACH?AB_APPROACH:AB_IDLE;
''' + source[end:]
    start = source.index("#if WATER_ABYSSAL_ATTACK_EXPANSION", source.index("    if(changed) {", start))
    end = source.index("    if(ab.phase==0) {", start)
    source = source[:start] + '''    if(route!=WATER_IDLE && route!=WATER_MELEE) {
        water_execute(route,parameter);
        observe_hp();c->r[0]=0;active_cpu=old;return;
    }
#endif
''' + source[end:]
    # JP 2423E20/2423E2C set the second approach parameter (motion 48).
    source = edit(source, "if(action==10 || action==31 || action==32)offset=0;",
                  "if(action==10 || action==14 || action==31 || action==32)offset=0;")
    source = edit(source, "play(action==32?48:55,1,20)",
                  "play((action==13 || action==14 || action==32)?48:55,1,20)")
    source = edit(source, "if(action==10 || ((action==31 || action==32)",
                  "if(action==10 || action==14 || ((action==31 || action==32)")
    # 2428E30, 2429258, 242AB5C: dry attacks still aim and complete.
    source = edit(source, "unsigned clip=action==67?93:action==73?221:94;",
                  "unsigned clip=action<=67?93:action>=72?221:94;")
    source = edit(source, "if(crossed && !ab.followup_armed) {",
                  "if(crossed && (action&1u) && !ab.followup_armed) {")
    source = edit(source, "if(action==69) {", "if(action==68 || action==69) {")
    # 2424DC0 parameter 1 bypasses the row 5 body contact.
    source = edit(source, "ab.phase=1;bool first=(ab.action_seen&(1u<<17))==0;",
                  "ab.phase=u8(a+0x73e1)==23?3:1;bool first=(ab.action_seen&(1u<<17))==0;")
    source = edit(source, '        if(log_line && (first || ab.events<96))log_line(\n            "[WaterAbyssal] electrical entered=7/6',
                  '        if(ab.phase==3)return;\n        if(log_line && (first || ab.events<96))log_line(\n            "[WaterAbyssal] electrical entered=7/6')
    source = edit(source, "if(valid && clip==206 && f32(a+0x1c)>0 &&",
                  "if(valid && clip==206 && u8(a+0x73e1)!=23 && f32(a+0x1c)>0 &&")
    source = edit(source, "bool source_body=clip==67 || clip==206;",
                  "bool source_body=clip==67 || (clip==206 && u8(a+0x73e1)!=23);")
    start = source.index("static void ab_nando_hook(Cpu *c) {")
    end = source.index("static void ab_tally_hook", start)
    source = source[:start] + '#include "abyssal_variants.h"\n' + source[end:]
    return edit(source, '    {0x68310,0,"mg001_abyssal_nando_141",ab_nando_hook},',
                '''    {0x58a60,0,"abyssal_difficulty_load",ab_difficulty_load},
    {0x68310,0,"abyssal_difficulty_select",ab_nando_hook},''')


def monster(source):
    source = monster_progress(source)
    source = flight_controller(source)
    begin = source.index("static bool private_actor(uint32_t a) {")
    end = source.index("/* Same synchronous game-thread ABI bridge", begin)
    source = source[:begin] + """#include "abyssal_cl_helpers.h"
#include "abyssal_shell_vtable.h"
static bool private_actor(uint32_t a) {
    if(!read32(a) || (read32(a+0xb5f4)&65535)!=0x022eu || !abyssal_vtable_bound(a))return false;
    uint32_t live=read32(MAIN+0x188ad90),desc=live?read32(live+164):0;
    if(!desc)return false;
    uint32_t quest=u32(desc+8);
    return (quest==10011582u && u8(desc+16)==52) ||
           (quest==11503u && u8(desc+16)==1);
}
""" + source[end:]
    # Store Lagiacrus-tail timers in plugin state instead of out-of-bounds uFestaEnemy offsets.
    source = edit(source, "    int32_t hp;\n} Abyssal;",
                  "    float special220_timer, discovery_age;\n    int32_t hp;\n} Abyssal;")
    source = source.replace("span(a,0xcb30)", "span(a,0xcac0)")
    source = edit(source, "float value=900;memcpy((void*)(GB+a+AB220_GU_FIELD),&value,4);",
                  "ab.special220_timer=900.0f;")
    source = edit(source, "float age=f32(a+0xcad0);", "float age=ab.discovery_age;")
    source = edit(source, "memcpy((void*)(GB+a+0xcad0),&age,4);", "ab.discovery_age=age;")
    source = edit(source, "float value=ab_special220_source_decay(f32(a+AB220_GU_FIELD),f32(a+28),true,inhibited!=0);\n"
                          "        memcpy((void*)(GB+a+AB220_GU_FIELD),&value,4);",
                  "ab.special220_timer=ab_special220_source_decay(ab.special220_timer,f32(a+28),true,inhibited!=0);")
    source = edit(source, "u8(a+0x73e0),u8(a+0x73e1),u8(ab.record+0x1ba),u8(ab.record+0x518),f32(a+0xcacc));",
                  "u8(a+0x73e0),u8(a+0x73e1),u8(ab.record+0x1ba),u8(ab.record+0x518),ab.special220_timer);")
    # CommonLarge slot 6 is 0xC9EB0 (b #0xAD59C); slot 116 is 0xA3E98; corpse cat 12 is 0xCA10C;
    # no-motion reactions reach 0x76144 directly without Lagiacrus 0xEAA9EC.
    source = edit(source, "if(!private_actor(a)){original(c,MAIN+0xea253c);return;}",
                  "if(!private_actor(a)){original(c,MAIN+0xc9eb0);return;}")
    source = edit(source, "boot_playback=true;original(c,MAIN+0xea253c);boot_playback=false;",
                  "boot_playback=true;original(c,MAIN+0xc9eb0);boot_playback=false;")
    source = edit(source, "invoke(0xeaa9ec,ab.actor,0,0,0,&r);",
                  "invoke(0x76144,ab.actor,0,0,0,&r);")
    source = edit(source, "        original(c,MAIN+0xeabc48);active_cpu=old;return;",
                  "        {uint32_t r=0;invoke(0xca10c,a,0,0,0,&r);}c->r[0]=0;active_cpu=old;return;")
    source = edit(source, "    original(c,MAIN+0xeacc98);\n}",
                  "    if(c->r[1]<1000u)original(c,MAIN+0xa3e98);else c->r[0]=0;\n}")
    source = edit(source, "    if(u8(a+0x7652))*(uint8_t*)(GB+a+0xb5f5)=0;\n", "")
    source = action_routes(source)
    # A033's first natural 0/4 uses 40 (JP96 241F628). Retain the GU
    # request/initialization sequence but don't seed its blend with 50.
    source = edit(source, "static void bootstrap_motion_hook(Cpu *c) {",
                  "static bool mixed_is_a033(void);\nstatic void bootstrap_motion_hook(Cpu *c) {")
    source = edit(source, "        c->r[1]=50;", "        c->r[1]=mixed_is_a033()?40:50;")
    source = edit(source, '        if(!play(attack?77:50,attack?1:3,attack?20:40))block("native motion install failed");',
                  """        bool opening=!attack && ab.updates==1 && mixed_is_a033();
        unsigned clip=attack?77:opening?40:50;
        if(!(opening && u16(a+0x4b4)==clip) && !play(clip,attack?1:3,attack?20:40))
            block("native motion install failed");""")
    source = edit(source, 'event("source5,0: motion50 installed once");',
                  'event(opening?"A033 opening: retain rest40":"source5,0: motion50 installed once");')
    # End the deferred reaction dispatch like resume_completion(). Don't
    # insert rest40/54 into the current blend before A5B9C runs think.
    marker = '            if(!source_script_recover())block("supported water reaction script continuation unavailable");\n        }'
    source = edit(source, marker, marker + """
        observe_hp();c->r[0]=0;active_cpu=old;return;""")
    # JP96 24215F8 -> 25BC54C: snapshot once, then turn using the original
    # 1003C840 window. Keep authored offsets for swim turns and retreats.
    source = edit(source, "static bool turn_begin(uint32_t table,unsigned flags,int offset) {",
                  """static uint32_t ab_live_hunter(uint32_t actor,uint32_t rec);
static bool turn_begin(uint32_t table,unsigned flags,int offset) {""")
    source = edit(source, """    float dx=f32(ab.record+0x1d0)-f32(ab.record+64);
    float dz=f32(ab.record+0x1d8)-f32(ab.record+72);""",
                  """    uint32_t point=ab.record+0x1d0;
    if(u8(ab.actor+0x73e0)==5 && u8(ab.actor+0x73e1)==4) {
        uint32_t hunter=ab_live_hunter(ab.actor,ab.record);
        if(hunter)point=hunter+0x40;
    }
    float dx=f32(point)-f32(ab.record+64);
    float dz=f32(point+8)-f32(ab.record+72);""")
    source = edit(source, """static void source_approach(void) {
    /* Source24210BC:5/2=(0,0),5/10=(1,0),5/31=(4,0),5/32=(4,1).""",
                  """#if WATER_ABYSSAL_NATURAL_ACTIONS
static float source_approach_water_plane(void);
#endif
static void source_approach(void) {
    /* Source 24210BC: 5/2=(0,0), 5/10=(1,0), 5/13=(0,1), 5/14=(1,1), 5/24=(3,0), 5/31=(4,0), 5/32=(4,1).""")
    source = edit(source, """        /* Source24211D4 parameter1 replaces the distance budget with700.""",
                  """        if(action==24) {
            ab.source_timer=ab.source_timer_previous=200.0f;
            ab.source_snapshot[1]=source_approach_water_plane();
        }
        /* Source24211D4 parameter1 replaces the distance budget with700.""")
    source = edit(source, '        ab.phase=1;event("source5,2/10/31/32: native approach budget initialized once");',
                  '''        ab.phase=1;event("source5,2/10/13/14/24/31/32: native approach initialized");''')
    source = edit(source, """        if(!r)return;
        /* Source25B9780 ->22775B0 waits while blend>0, even after arrival.""",
                  """#if WATER_ABYSSAL_NATURAL_ACTIONS
        if(action==24) {
            /* 242132C advances progress, then ascends toward the water plane.
             * 242137C/24213AC end the ascent on timer or scaled clearance. */
            const float clock=f32(a+0x1c);
            const float plane=ab.source_snapshot[1];
            const float y=ab_source_height(f32(ab.record+68),plane,3.0f,clock);
            memcpy((void*)(GB+ab.record+68),&y,4);
            ab.source_timer_previous=ab.source_timer;
            ab.source_timer-=clock*AB_SOURCE_TIME_FACTOR;
            const float scale=f32(ab.record+0x1ac)*f32(ab.record+0x1b0)/1.5f;
            if((int32_t)ab.source_timer>0 && y<fmaf(-160.0f,scale,plane))return;
        } else
#endif
        if(!r)return;
        /* Source25B9780 ->22775B0 waits while blend>0, even after arrival.""")
    source = edit(source, '#include "mixed_entry_runtime.h"', """#include "mixed_entry_runtime.h"
#if WATER_ABYSSAL_NATURAL_ACTIONS
static float source_approach_water_plane(void) {
    if(mixed_is_a033())return 0.0f; /* m52d surface mesh has Y=0. */
    TaintedGround ground=tainted_ground(f32(ab.record+64),f32(ab.record+68),f32(ab.record+72));
    return isfinite(ground.water)?ground.water:TAINTED_SURFACE_Y;
}
#endif""")
    # WR05-A: Private EMC VM for Abyssal Lagiacrus natural selection inside ai_hook_inner.
    # Retires the 4 M03 natural-query global hooks (0x71164, 0x71190, 0x816F0, 0x81744)
    # with zero new global hooks, keeping shared 0x82DDC scheduling and exact RNG/stack semantics.
    source = edit(source,
                  '#include "water_abyssal_natural_root.h"',
                  '#include "water_abyssal_natural_root.h"\n#include "abyssal_script_vm.h"')
    source = edit(source,
                  '        Cpu *old=active_cpu;active_cpu=c;natural_ai_running=true;\n        original(c,MAIN+0x82ddc);',
                  '        Cpu *old=active_cpu;active_cpu=c;natural_ai_running=true;\n        c->r[0]=abyssal_script_vm_run(c,a);')
    # WR05-B: Bind private class230 vtable (slots 84/88) immediately after 0x48C4F0
    # on Abyssal mouth orbs (47/48) and moving vortices (49/4F/4E/family-50).
    # Blast 53 and all class231 objects keep their native vtables untouched.
    source = edit(source,
                  '    if(!invoke(0x48c4f0,manager,request,0,0,&object) || !span(object,5744))return false;\n'
                  '    *s=(SpecialObject){.object=object,.owner=ab.actor,.ref=read32(object+4972),',
                  '    if(!invoke(0x48c4f0,manager,request,0,0,&object) || !span(object,5744))return false;\n'
                  '    if(!stationary && !ab_shell230_bind(object)){uint32_t e=read32(read32(object)+328);if(e>=MAIN)invoke(e-MAIN,object,1,0,0,&r);return false;}\n'
                  '    *s=(SpecialObject){.object=object,.owner=ab.actor,.ref=read32(object+4972),')
    source = edit(source,
                  '    if(!invoke(0x48c4f0,manager,request,0,0,&object) || !span(object,5744))return false;\n'
                  '    /* Source27CEE30',
                  '    if(!invoke(0x48c4f0,manager,request,0,0,&object) || !span(object,5744))return false;\n'
                  '    if(!ab_shell230_bind(object)){uint32_t e=read32(read32(object)+328);if(e>=MAIN)invoke(e-MAIN,object,1,0,0,&ignored);return false;}\n'
                  '    /* Source27CEE30')
    source = edit(source,
                  '    if(read32(object)==MAIN+0x17cb9f0 && private_actor(owner) &&\n'
                  '       (kind==AB_SHELL005_47 || kind==AB_SHELL005_48) && span(object,5744)) {',
                  '    if(ab_shell230_vtable_is_private(read32(object)) && private_actor(owner) &&\n'
                  '       (kind==AB_SHELL005_47 || kind==AB_SHELL005_48) && span(object,5744)) {')
    # SDK owns construction, the starting-area field and species statistics.
    # On CommonLarge, all 10 Lagiacrus vtable hooks + 0xEA2F84 are retired.
    # In WR01, the 8 shared hooks (75224, 82DDC, 97DDC, AFDA4, BE010, C46C8,
    # 3FBCB4, 4D74F8) are owned by mhgu-water-runtime.
    # In WR05-A, the 4 natural-query hooks (71164, 71190, 816F0, 81744) are retired
    # by abyssal_script_vm.h.
    # In WR05-B, the 2 class230 shell hooks (3FA560, EAD998) are retired via
    # ab_shell230_vtable_buf (slots 84 & 88); WaterAbyssal installs only 3 active
    # (3FA3A4, 58A60, 68310) + 6 conditional five-wave hooks.
    return omit_hooks(source, {
        0x75224, 0x82DDC, 0x97DDC, 0xAFDA4, 0xBE010, 0xC46C8, 0x3FBCB4, 0x4D74F8,
        0x71164, 0x71190, 0x816F0, 0x81744,
        0x3FA560, 0xEAD998,
        0x3AD988, 0x5D628, 0xEA24C0, 0xEA35B0, 0xBF340, 0x3A75C8,
        0xEA253C, 0x76154, 0x9A828, 0x1838FC, 0x4A1C84,
        0xEA26E8, 0xEABC48, 0xEABDE4, 0xEAC3F4, 0xEACDF8, 0xEAD1D0,
        0xEACB84, 0xEAC840, 0xEACC98, 0xEA28DC, 0xEA2F84,
    })


def mixed_progress(text):
    # Resume exactly where land -> water stopped. Repeating a completed
    # resource setter would release the old reference twice and convert an
    # already converted pose. Keep the conversion once per actor.
    text = edit(text, "MX_APPROACH,MX_PREPARE,MX_AIR,MX_IMPACT,MX_FOLLOW,MX_HANDOFF,MX_WATER,MX_FAILED",
                "MX_APPROACH,MX_BIND,MX_ENTRY,MX_PREPARE,MX_TAKEOFF,MX_AIR,MX_CONTACT,MX_IMPACT,MX_FOLLOW,MX_HANDOFF,MX_WATER")
    text = edit(text, "    unsigned route_step;", """    unsigned route_step,bind_index;
    bool pose_saved;
    float water_pose[37][12];""")
    text = edit(text, 'static void mixed_failed(const char *why){mx.phase=MX_FAILED;mixed_log(why);}\n', '')
    begin = text.index('    float land_pose[37][12],source_pose[37][12];')
    end = text.index('        if(!mixed_resources[i].setter)continue;', begin)
    text = text[:begin] + '''    uint32_t bones=read32(a+0x494);
    if(!mx.pose_saved) {
        if(!bones || in_call)return false;
        float land_pose[37][12];
        for(unsigned i=0;i<37;i++)memcpy(land_pose[i],(void*)(GB+bones+i*0xa0+0x60),48);
        mixed_entry_convert_pose(mx.water_pose,land_pose);
        persistent_electric_stop();black_fx_stop();
        if(!clear_attack() || !invoke(0x7bdd4,a,0,0,0,&r))return false;
        mx.pose_saved=true;
    }
    for(;mx.bind_index<MIXED_RESOURCE_COUNT;mx.bind_index++) {
        unsigned i=mx.bind_index;
''' + text[end:]
    text = edit(text, "    uint32_t oldbase=read32(a+0x75e8),oldtune=read32(a+0x75ec);",
                "    if(!read32(a+0x494))return false;\n    uint32_t oldbase=read32(a+0x75e8),oldtune=read32(a+0x75ec);")
    text = edit(text, ",source_pose[i],48);", ",mx.water_pose[i],48);")
    begin = text.index('static void mixed_shell_bind(Cpu *c) {')
    end = text.index('static bool mixed_land_point', begin)
    text = text[:begin] + text[end:]
    begin = text.index('                mx.phase=MX_PREPARE;')
    end = text.index('        float rate=f32(a+0x50c);', begin)
    text = text[:begin] + '''                mx.phase=MX_BIND;
            }
        }
        if(mx.phase==MX_APPROACH)return;
    }
    c->r[0]=0;
    if(mx.phase==MX_BIND) {
        if(!mixed_rebind())return;
        mx.phase=MX_ENTRY;
    }
    if(mx.phase==MX_ENTRY) {
        if((u8(a+0x73e0)!=5 || u8(a+0x73e1)!=16) && !mixed_request(5,16))return;
        if(!invoke(0xbc8b0,a,0,0,0,&r) || !mixed_entry_play(62,1,10))return;
        mx.phase=MX_PREPARE;mixed_log("3U normal entry62 starts");return;
    }
    if(mx.phase==MX_PREPARE && mixed_complete()) {
        if(!invoke(0xbc8b0,a,1,0,0,&r))return;
        float y=f32(rec+68)+290.f*f32(rec+428)*f32(rec+432);
        memcpy((void*)(GB+rec+68),&y,4);
        mx.phase=MX_TAKEOFF;
    }
    if(mx.phase==MX_TAKEOFF) {
        if(!invoke(0x7bdd4,a,0,0,0,&r) || !mixed_entry_play(65,0,0))return;
''' + text[end:]
    text = edit(text, '''            invoke(0x7bdd4,a,0,0,0,&r);mixed_request(5,26);
            mixed_entry_play(63,1,4);mx.phase=MX_IMPACT;mixed_splash();mixed_log("surface contact; impact63");
        }
    } else if(mx.phase==MX_IMPACT && mixed_complete()) {
        invoke(0xbc8b0,a,2,0,0,&r);mixed_entry_play(66,0,0);''', '''            mx.phase=MX_CONTACT;
        }
    }
    if(mx.phase==MX_CONTACT) {
        if(!invoke(0x7bdd4,a,0,0,0,&r))return;
        if((u8(a+0x73e0)!=5 || u8(a+0x73e1)!=26) && !mixed_request(5,26))return;
        if(!mixed_entry_play(63,1,4))return;
        mx.phase=MX_IMPACT;mixed_splash();mixed_log("surface contact; impact63");
    } else if(mx.phase==MX_IMPACT && mixed_complete()) {
        if(!invoke(0xbc8b0,a,2,0,0,&r) || !mixed_entry_play(66,0,0))return;''')
    text = edit(text, '        mx.phase=MX_HANDOFF;\n', '        mx.phase=MX_HANDOFF;\n    }\n    if(mx.phase==MX_HANDOFF) {\n')
    text = edit(text, '        else mixed_failed("water executor handoff failed; protection released");\n', '')
    text = edit(text, '    if(mx.phase==MX_FAILED)c->r[0]=0;\n    else if(mx.phase>=MX_PENDING)mixed_transition(c);',
                '    if(mx.phase>=MX_PENDING)mixed_transition(c);')
    text = edit(text, 'mx.owned_request=false;\n    return ok;',
                'mx.owned_request=false;\n    return ok && u8(mx.actor+0x73e0)==category && u8(mx.actor+0x73e1)==action;')
    text = edit(text, 'MX_ROUTE(init_hook,0xea253c)', 'MX_ROUTE(init_hook,0xc9eb0)')
    text = edit(text, 'MX_ROUTE(spawn_hook,0xea26e8)', 'MX_ROUTE(spawn_hook,0x6d6ec)')
    text = edit(text, 'MX_ROUTE(species_hook,0xea35b0)', 'MX_ROUTE(species_hook,0x6d6f0)')
    text = edit(text, 'MX_ROUTE(native_presentation_hook,0xeacc98)', 'MX_ROUTE(native_presentation_hook,0xa3e98)')
    text = edit(text, 'if(mixed_water())natural_query_hook(c);else original(c,MAIN+0xeac840);',
                'if(mixed_water())natural_query_hook(c);else c->r[0]=0;')
    return text


def prepare(legacy, output):
    source = legacy / "modules_work/source"
    output.mkdir(parents=True, exist_ok=False)
    for folder in ("swim", "abyssal", "stage_alias", "quest_access"):
        shutil.copytree(source / folder, output / folder,
                        ignore=shutil.ignore_patterns("*.dll", "*.lib", "*.pdb", "test_*.c"))
    ceadeus_native.prepare(source, output)
    for file, transform in (("swim/WaterSwim.c", hunter), ("abyssal/WaterAbyssal.c", monster)):
        path = output / file
        path.write_text(transform(path.read_text(encoding="utf-8")), encoding="utf-8")
    coast = output / "swim/five_player_coast.h"
    text = coast.read_text(encoding="utf-8")
    start = text.index("    if(!five_player_coast.registry_checked)")
    end = text.index("    uint32_t vt=read32(a);", start)
    text = text[:start] + "    uint32_t identity=(read32(a+0x13cc)&4u)?~0u:abyssal_equipped_weapon();\n" + text[end:]
    text = text.replace("bool registry_checked,ready", "bool ready").replace("uint32_t equipped,actor", "uint32_t actor")
    start = text.index("/* This list describes")
    end = text.index("static void five_weapon_refresh", start)
    text = text[:start] + text[end:]
    text = text.replace("five_water_registered(identity)", "abyssal_water_weapon_allowed()")
    text = text.replace(" * WeaponRegistryV7 is optional; its ABI comes from mhgu-sdk/service.rs and\n * weapon/registry.rs. The equipment fallback is the SDK's native fallback. */", " * Use the same SDK equipment service as quest admission. */")
    coast.write_text(text, encoding="utf-8")
    access = output / "quest_access/WaterQuestAccess.c"
    text = access.read_text(encoding="utf-8")
    begin = text.index("static bool supported_equipment(")
    end = text.index("static void quest_entry(", begin)
    text = (
        text[:begin]
        + "extern bool water_rt_quest_is_registered(uint32_t);\n"
        + "extern bool water_rt_quest_no_palico(uint32_t);\n"
        + "extern bool water_rt_quest_allow_entry(uint32_t);\n"
        + text[end:]
    )
    text = edit(text, "bool ours=(qid==11582u || qid==11586u || qid==11583u);", "bool ours=water_rt_quest_is_registered(qid);")
    text = edit(
        text,
        "    uint32_t equipment=word(actor+0x13c4);\n    if(!equipment){c->r[0]=0;return;}\n    uint32_t type=word(equipment+0x1c)&31;\n    c->r[0]=supported_equipment(type);",
        "    c->r[0]=water_rt_quest_allow_entry(qid);",
    )
    text = edit(
        text,
        "if(qid==11582u || qid==11586u || qid==11583u) { c->r[0]=0; return; }",
        "if(water_rt_quest_no_palico(qid)) { c->r[0]=0; return; }",
    )
    # Name localization belongs to the SDK species service.
    text = text.replace("detour[3], prev_owner[3]", "detour[2], prev_owner[2]")
    text = text.replace("hook_rvas[3] = { ENTRY_RVA, OTOMO_RVA, 0x55bc4cu }", "hook_rvas[2] = { ENTRY_RVA, OTOMO_RVA }")
    text = text.replace("handlers[3] = { quest_entry, quest_otomo, monster_msg_fallback }", "handlers[2] = { quest_entry, quest_otomo }")
    text = text.replace('names[3] = { "mg004_water_quest_entry", "mg004_water_quest_otomo", "mg004_monster_msg_fallback" }', 'names[2] = { "abyssal_water_quest_entry", "abyssal_water_quest_otomo" }')
    text = text.replace("i<3", "i<2")
    access.write_text(text, encoding="utf-8")
    import dire_native
    dire_native.prepare(source,output)
    entry = output / "abyssal/mixed_entry_runtime.h"
    text = entry.read_text(encoding="utf-8")
    if text.count("ab_current_qid()==11582u") != 2:
        raise ValueError("Unexpected single-monster branches in 002 mixed controller")
    text = text.replace("ab_current_qid()==11582u", "ab_current_qid()==10011582u")
    text = edit(text, "    *(uint8_t*)(GB+a+0xb5f5)=0;\n", "")
    # Route mixed_damage (0x97DDC) through WR01 shared next instead of legacy mixed_damage_previous.
    text = edit(
        text,
        """static void mixed_damage(Cpu *c) {
    if(!mixed_is_f001()){ if(mixed_damage_previous && !mg001_is_interp_stub(mixed_damage_previous, MAIN+0x97ddcu)){c->pc=mixed_damage_previous;mixed_runtime_dispatch(c);} else original(c,MAIN+0x97ddcu); return; }
    uint32_t a=c->r[0];mixed_latch(a);
    if(mixed_protected(a)){mx.blocked_hits++;c->r[0]=0;return;}
    if(mixed_damage_previous && !mg001_is_interp_stub(mixed_damage_previous, MAIN+0x97ddcu)){c->pc=mixed_damage_previous;mixed_runtime_dispatch(c);}
    else original(c,MAIN+0x97ddc);
    mixed_latch(a);
}""",
        """extern void water_content_call_shared_next(uint32_t role, uint32_t layer, Cpu *c);
static void mixed_damage(Cpu *c) {
    if(!mixed_is_f001()){ water_content_call_shared_next(6u, 2u, c); return; }
    uint32_t a=c->r[0];mixed_latch(a);
    if(mixed_protected(a)){mx.blocked_hits++;c->r[0]=0;return;}
    water_content_call_shared_next(6u, 2u, c);
    mixed_latch(a);
}""",
    )
    entry.write_text(mixed_progress(text), encoding="utf-8")
    # Update mixed_install.h: install and roll back ONLY Abyssal's exclusive hooks,
    # gating the 6 five-wave-only hooks (979CC, 9A764, 9A7B8, 9CE9C, BC8B0, C2330)
    # on ab_five_wave_enabled (WR02-A). Five-wave code stays intact and restores all
    # 6 hooks automatically whenever quest 11503/10011503 is registered in content.
    minst = output / "abyssal/mixed_install.h"
    mtext = minst.read_text(encoding="utf-8")
    mtext = edit(
        mtext,
        "static uint32_t ab_prev_owner[sizeof hooks/sizeof hooks[0]];",
        """static uint32_t ab_prev_owner[sizeof hooks/sizeof hooks[0]];
static bool ab_five_wave_enabled;
static bool ab_is_five_wave_hook(uint32_t rva) {
    return rva==0x979ccu || rva==0x9a764u || rva==0x9a7b8u ||
           rva==0x9ce9cu || rva==0xbc8b0u || rva==0xc2330u;
}""",
    )
    mtext = edit(
        mtext,
        "    for(unsigned i=0;i<COUNT;i++) {\n        uint32_t pc=MAIN+hooks[i].rva, owner=get_hook(pc);",
        "    for(unsigned i=0;i<COUNT;i++) {\n        if(!ab_five_wave_enabled && ab_is_five_wave_hook(hooks[i].rva)) continue;\n        uint32_t pc=MAIN+hooks[i].rva, owner=get_hook(pc);",
    )
    mtext = edit(
        mtext,
        "if(owner && !is_interp && hooks[i].rva!=0x97ddcu) {",
        "if(owner && !is_interp) {",
    )
    mtext = edit(
        mtext,
        "    for(unsigned i=0;i<COUNT;i++) {\n        uint32_t pc=MAIN+hooks[i].rva;\n        hooks[i].hle=reg_hle(hooks[i].name,hooks[i].fn);",
        "    unsigned installed=0;\n    for(unsigned i=0;i<COUNT;i++) {\n        if(!ab_five_wave_enabled && ab_is_five_wave_hook(hooks[i].rva)) continue;\n        uint32_t pc=MAIN+hooks[i].rva;\n        hooks[i].hle=reg_hle(hooks[i].name,hooks[i].fn);",
    )
    mtext = edit(
        mtext,
        "        if(hooks[i].rva==0x97ddcu) mixed_damage_previous=owner;\n",
        "",
    )
    mtext = edit(
        mtext,
        "            uninstall(); return false;\n        }\n    }\n    if(log_line)log_line(\"[WaterAbyssal] MG001 unified installed hooks=%u (11582 + 11503 + nando141)\\n\",(unsigned)COUNT);",
        "            uninstall(); return false;\n        }\n        installed++;\n    }\n    if(log_line)log_line(\"[WaterAbyssal] MG001 unified installed hooks=%u five_wave=%u\\n\",installed,(unsigned)ab_five_wave_enabled);",
    )
    minst.write_text(mtext, encoding="utf-8")


def compile_controllers(legacy, output, zig, include):
    repo = Path(__file__).resolve().parents[2]
    content_bridge = repo / "plugins/em046-02-abyssal-lagiacrus/native"
    runtime_bridge = repo / "plugins/mhgu-water-runtime/native"
    import swim_recovery
    swim_recovery.prepare(output/"swim", include)
    root_name = "water_abyssal_natural_root.h"
    root_path = next(path / root_name for path in (output / "abyssal", *include)
                     if (path / root_name).is_file())
    root = edit(root_path.read_text(encoding="utf-8"),
                "const uint8_t dispatch[]={0x92,0,0x92,1,0,0x20,14};",
                "const uint8_t dispatch[]={0x92,0,0x92,1,u8(a+0xb5f5),0x20,14};")
    root = edit(root, """    /* FF reloads root0/0. Its PRIVATE type operand0 routes the host back
     * to source69's retained0/14 branch without changing actor identity. */""",
                "    /* FF reloads root 0/0. The private EMC selects 0/14 using the registered variant. */")
    root = edit(root, """static void natural_query_hook(Cpu *c) {
    if(natural_query_owner(c->r[0]) && c->r[1]==7) {
        /* Original24345D4: count(3)<3 AND electrical query !=0. */
        uint32_t count=0,state=0;
        bool ok=invoke(0x9d428,c->r[0],3,0,0,&count);
        if(ok && count<3)ok=source_electrical_state(c->r[0],&state);
        if(!ok)block("natural query7 service unavailable");
        c->r[0]=ok && count<3 && state!=0;return;
    }
    original(c,MAIN+0xeac840);
}""", """static void natural_query_hook(Cpu *c) {
    uint32_t a=c->r[0], q=c->r[1];
    if(!private_actor(a)) {c->r[0]=0;return;}
    switch(q) {
    case 0: {
        uint32_t rec=read32(a+RECORD);
        if(!rec){c->r[0]=0;return;}
        float dy=f32(rec+0x1d4)-f32(rec+0x44);
        c->r[0]=dy>=700.f?2u:dy>=200.f?1u:dy<=-700.f?4u:dy<=-200.f?3u:0u;
        return;
    }
    case 1: c->r[0]=ab_direct_electrical_state(a); return;
    case 2: c->r[0]=u8(a+0xb5f5)!=0?1u:0u; return;
    case 4: c->r[0]=(a==ab.actor && ab.discovery_age>=900.f)?1u:0u; return;
    case 7: c->r[0]=(ab_direct_part_breaks(a,3)<3u && ab_direct_electrical_state(a)!=0u)?1u:0u; return;
    case 8: c->r[0]=(a==ab.actor && ab.special220_timer>0.f)?1u:0u; return;
    case 10: c->r[0]=ab_direct_back_broken(a); return;
    case 11: c->r[0]=((uint32_t(*)(uint32_t))(uintptr_t)(MAIN+0x95c8cu))(a); return;
    default: c->r[0]=0; return;
    }
}""")
    (output / "abyssal" / root_name).write_text(root, encoding="utf-8")
    mouth_name = "water_abyssal_mouth_impact.h"
    mouth_path = next(path / mouth_name for path in (output / "abyssal", *include)
                      if (path / mouth_name).is_file())
    (output / "abyssal" / mouth_name).write_text(
        mouth_controller(mouth_path.read_text(encoding="utf-8")), encoding="utf-8")
    models_name = "water_abyssal_native_models.h"
    models_path = next(path / models_name for path in (output / "abyssal", *include)
                       if (path / models_name).is_file())
    (output / "abyssal" / models_name).write_text(
        edit(models_path.read_text(encoding="utf-8"),
             "if(read32(shell)!=MAIN+0x17cb9f0 || read32(shell+4972)!=model200[i].ref ||",
             "if(!ab_shell230_vtable_is_private(read32(shell)) || read32(shell+4972)!=model200[i].ref ||"),
        encoding="utf-8")
    area_name = "water_abyssal_area208.h"
    area_path = next(path / area_name for path in (output / "abyssal", *include)
                     if (path / area_name).is_file())
    (output / "abyssal" / area_name).write_text(
        discharge_sequence(area_path.read_text(encoding="utf-8")), encoding="utf-8")
    fx_name = "water_abyssal_natural_fx.h"
    fx_path = next(path / fx_name for path in (output / "abyssal", *include)
                   if (path / fx_name).is_file())
    # 24252C4 bypasses the subtype effects. The frame 20 common post
    # at 2425298 remains before the branch. 2424F5C skips live 206 pulses.
    fx = edit(fx_path.read_text(encoding="utf-8"), "    if(clip==208) {",
              "    if(clip==208 && u8(ab.actor+0x73e1)!=24) {")
    fx = edit(fx, "    if(clip==206) {", "    if(clip==206 && u8(ab.actor+0x73e1)!=23) {")
    (output / "abyssal" / fx_name).write_text(fx, encoding="utf-8")
    common = [
        str(zig), "cc", "-target", "arm-freestanding-eabi", "-mcpu=cortex_a57",
        "-marm", "-mfpu=neon-fp-armv8", "-mfloat-abi=softfp", "-fPIC",
        "-ftls-model=initial-exec", "-mtp=soft", "-O2", "-ffreestanding",
        "-fno-builtin", "-fno-unwind-tables", "-fno-asynchronous-unwind-tables",
        "-DMHGU_GUEST_NRO=1", "-DMHGU_MONSTERS_NRO=1", "-Wno-macro-redefined",
        "-Wno-pointer-to-int-cast", "-Wno-int-to-pointer-cast",
    ]
    shared_inc = [
        legacy / "nro_port/include", legacy / "nro_port/build", legacy / "nro_port",
        legacy / "core", output / "swim", output / "ceadeus", output / "abyssal",
        output / "quest_access", output / "stage_alias", *include,
    ]
    runtime_common = [*common, "-I", str(runtime_bridge)]
    content_common = [*common, "-I", str(content_bridge)]
    for path in shared_inc:
        runtime_common.extend(("-I", str(path)))
        content_common.extend(("-I", str(path)))

    rt_out = output / "runtime"
    ct_out = output / "content"
    rt_out.mkdir(parents=True, exist_ok=True)
    ct_out.mkdir(parents=True, exist_ok=True)

    runtime = (legacy / "nro_port/guest_runtime.c").read_text(encoding="utf-8")
    libc = runtime[runtime.index("/* Small freestanding libc surface"):]
    runtime = '''#include "engine_module_api.h"
#include "mhgu_guest_compat.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
''' + (runtime_bridge / "guest_runtime.inc").read_text(encoding="utf-8") + libc
    # Forge hook handles are permanent. Preflight the actual generated table,
    # including both displaced instructions, before the first write.
    import os, struct
    image = Path(os.environ["GU_MAIN"]).read_bytes()
    swim = output / "swim/WaterSwim.c"
    qa = output / "quest_access/WaterQuestAccess.c"
    for path in (swim, qa):
        source = path.read_text(encoding="utf-8")
        first = source.index("static void uninstall(void) {")
        last = source.index("\n}", first) + 2
        source = source[:first] + source[last:]
        source = source.replace("uninstall();", "")
        path.write_text(source, encoding="utf-8")
    # The facilities, particle colour and GL reaction use dedicated ARM sites.
    # These three handlers now have dedicated ARM callers in hunter_bridge.c.
    src = swim.read_text(encoding="utf-8")
    for rva in (0x503b88, 0x503bb0, 0x503c7c):
        src, count = re.subn(r"(?m)^\s*\{"+hex(rva)+r',0,"mg001_water_fac_[^\n]+', '', src)
        if count != 1: raise ValueError(hex(rva))
    for rva, label in [(0x327bac, "water_ls_trail_colour_consumer"), (0x2f147c, "water_gl_action_reaction_timer")]:
        src,count=re.subn(r"(?m)^\s*\{"+hex(rva)+',0,"'+label+'",[^\\n]+','',src)
        if count!=1: raise ValueError(label)
    swim.write_text(src, encoding="utf-8")
    table = swim.read_text().split("static Hook hooks[]={")[1].split("};")[0]
    shared = (runtime_bridge / "water_shared_sites.c").read_text()
    rvas = [int(x,16) for x in re.findall(r"\{\s*(0x\w+?),0,",table)]
    if len(rvas) != table.count("{") or 0x282624 in rvas:
        raise ValueError("WaterSwim private hook table")
    private_count = len(rvas)
    rvas += [int(x,16) for x in re.findall(r"(?:(?:ENTRY|OTOMO)_RVA=)(0x[0-9a-f]+)",qa.read_text())]
    rvas += [int(x,16) for x in re.findall(r'\{\s*(0x[0-9A-Fa-f]+)u, "water_shared_',shared)]
    if len(set(rvas)) != private_count+16 or len(rvas) != private_count+16:
        raise ValueError("water hook conflict or incomplete table")
    sigs = ",\n".join("{%#x,%#x,%#x}" % (pc,*struct.unpack_from("<II",image,pc)) for pc in rvas)
    runtime += "\nstatic const uint32_t water_expected[][3]={\n"+sigs+"\n};\n"
    runtime += """
bool water_guest_preflight(void) {
    const unsigned count=sizeof(water_expected)/sizeof(water_expected[0]);
    // Four private vtables each reserve drop, free, update and init stubs.
    if (hook_count+count+16>GUEST_HOOK_CAPACITY || lookup_count+count>GUEST_LOOKUP_CAPACITY) return false;
    for (unsigned i=0;i<count;i++) {
        const uint32_t *row=water_expected[i];
        uint32_t pc=0x200000u+row[0];
        if (g_rd32(pc)!=row[1] || g_rd32(pc+4)!=row[2]) {
            mhgu_guest_log("[WaterRuntime] original mismatch +%x",row[0]);return false;
        }
    }
    return true;
}
"""
    runtime_path = output / "guest_runtime.c"
    runtime_path.write_text(runtime, encoding="utf-8")
    assembly = (legacy / "nro_port/arm_cpu_bridge.S").read_text(encoding="utf-8")
    tables = []
    for kind, count in (("hook", 512), ("lookup", 1024)):
        tables.extend(f"DEFINE_{kind.upper()}_STUB {i}" for i in range(count))
    tables.extend((".align 2",))
    for kind, count in (("hook", 512), ("lookup", 1024)):
        table = f"mhgu_{kind}_stubs"
        tables.extend((f".global {table}", f"{table}:"))
        tables.extend(f".word mhgu_{kind}_stub_{i} - {table}" for i in range(count))
    assembly = assembly[:assembly.index('.include "hook_stubs.inc"')] + "\n".join(tables) + "\n"
    assembly_path = output / "arm_cpu_bridge.S"
    assembly_path.write_text(assembly, encoding="utf-8")

    runtime_jobs = (
        (runtime_bridge / "quest_access_bridge.c", "WaterQuestAccess", []),
        (runtime_bridge / "hunter_bridge.c", "WaterSwim", ["-DWATER_GS_ENABLED=1", "-DWATER_NIGHT_HUNT=1"]),
        (runtime_bridge / "water_shared_sites.c", "water_shared_sites", []),
        (runtime_path, "guest_runtime", []),
        (assembly_path, "arm_cpu_bridge", []),
    )
    content_jobs = (
        (output/"dire_tree/dire-miralis/src/DireMiralisRuntime.c", "DireMiralisRuntime", ["-I", str(output/"dire_tree/dire-miralis/src")]),
        *((output / "ceadeus" / (name + ".c"), name, []) for name in ("CeadeusRuntime", "ceadeus_actions", "ceadeus_gu", "ceadeus_ai")),
        (content_bridge / "monster_bridge.c", "WaterAbyssal", [
            "-DWATER_ABYSSAL_TURN_DEVELOPMENT=1", "-DWATER_ABYSSAL_ATTACK_EXPANSION=1",
            "-DWATER_ABYSSAL_NATURAL_ACTIONS=1", "-DWATER_ABYSSAL_NATURAL_ROOT=1",
            "-DMIXED_TEST_START_HP_PERCENT=100",
        ]),
        (content_bridge / "content_bridge.c", "content_bridge", []),
    )
    for source, name, features in runtime_jobs:
        subprocess.run([
            *runtime_common, *features, f"-Dmhgu_engine_module_entry={name}_entry",
            f"-Dmhgu_engine_module_api={name}_api", "-c", str(source),
            "-o", str(rt_out / f"{name}.o"),
        ], check=True)
    for source, name, features in content_jobs:
        subprocess.run([
            *content_common, *features, f"-Dmhgu_engine_module_entry={name}_entry",
            f"-Dmhgu_engine_module_api={name}_api", "-c", str(source),
            "-o", str(ct_out / f"{name}.o"),
        ], check=True)


if __name__ == "__main__":
    import os
    vendor = Path(__file__).resolve().parent / "vendor-native"
    default_legacy = vendor / "legacy"
    default_includes = [vendor / "include/compat", vendor / "include/five-rare/water/src"]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--legacy",
        type=Path,
        default=default_legacy if default_legacy.is_dir() else None,
        help="Legacy C/H/S source root (defaults to repo-local vendor-native/legacy).",
    )
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument(
        "--zig",
        type=Path,
        default=Path(os.environ["ZIG"]) if os.environ.get("ZIG") else None,
        help="Path to zig 0.14.1 executable (or set ZIG env var).",
    )
    parser.add_argument(
        "--gu-main",
        type=Path,
        help="Path to extracted GU 1.4 flat main binary (or set GU_MAIN env var).",
    )
    parser.add_argument("--include", type=Path, action="append", default=[])
    args = parser.parse_args()
    if args.legacy is None:
        parser.error("--legacy is required when vendor-native/legacy is absent")
    if args.gu_main is not None:
        os.environ["GU_MAIN"] = str(args.gu_main)
    includes = args.include if args.include else [p for p in default_includes if p.is_dir()]
    prepare(args.legacy, args.output)
    if args.zig:
        compile_controllers(args.legacy, args.output, args.zig, includes)
