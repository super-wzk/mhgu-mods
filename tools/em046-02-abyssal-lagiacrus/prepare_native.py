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


def hunter(source):
    source = edit(source, "enum { MAIN=0x200000, QUEST=11503, GROUP=16, SLOT=0x81e0 };",
                  """enum { MAIN=0x200000, QUEST=11503, GROUP=16, SLOT=0x81e0 };
typedef struct { uint32_t common[4],weapon[4]; uint16_t angle; int16_t strength; uint32_t auxiliary; } SwimInput;
static const SwimInput *swim_input;
extern void abyssal_music_release(void);
extern bool abyssal_water_weapon_allowed(void);
extern uint32_t abyssal_equipped_weapon(void);""")
    source = edit(source, "id==11582u || id==11586u || id==11583u", "id==10011582u || id==10011586u || id==10011583u")
    source = edit(source, "swim_quest_id()==11582u", "swim_quest_id()==10011582u")
    source = edit(source, "return water_quest_id(id) && stage && (read32(stage+0x48)&255)==1;",
                  """uint32_t live=read32(MAIN+0x188ad90);
    uint32_t desc=live?read32(live+164):0;
    if(id==10011582u || id==10011586u || id==10011583u)
        return desc && u32(desc+8)==id && u8(desc+16)==62 &&
               stage && (read32(stage+0x48)&255)==2;
    return false;""")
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
                  "        abyssal_music_release();\n"
                  "        if(dragon.manager || dragon.camera)dragon_reset();")
    source = edit(source, '    const char registry_name[]="mhgu::WeaponRegistryV7";\n    memcpy((void*)(GB+scratch+1632),registry_name,sizeof registry_name);\n', '')
    # HCM1 owns action dispatch. Item projectile observation is unnecessary.
    return omit_hooks(source, {
        0x48C4F0, 0x29B7D4, 0x282DA8, 0x2B8178, 0x1FED90, 0x1FF308, 0x2B2928,
        0x2E846C, 0x2EE508, 0x94E2A4, 0x175FF4, 0x178B00,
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
    source = edit(source, "        ab.combat_cycles++;\n        if(log_line && ab.combat_cycles<=80)",
                  "        ab.combat_cycles++;\n        report_decision(a);\n        if(log_line && ab.combat_cycles<=80)")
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
                '''    {0xea28dc,0,"abyssal_fatigue_variant",ab_variant_hook},
    {0x58a60,0,"abyssal_difficulty_load",ab_difficulty_load},
    {0x68310,0,"abyssal_difficulty_select",ab_nando_hook},''')


def monster(source):
    source = monster_progress(source)
    source = flight_controller(source)
    begin = source.index("static bool private_actor(uint32_t a) {")
    end = source.index("/* Same synchronous game-thread ABI bridge", begin)
    source = source[:begin] + """static bool private_actor(uint32_t a) {
    if(!read32(a) || (read32(a+0xb5f4)&65535)!=0x022eu)return false;
    uint32_t live=read32(MAIN+0x188ad90),desc=live?read32(live+164):0;
    if(!desc)return false;
    uint32_t quest=u32(desc+8);
    return (quest==10011582u && u8(desc+16)==62) ||
           (quest==11503u && u8(desc+16)==1);
}
""" + source[end:]
    source = edit(source, "    if(u8(a+0x7652))*(uint8_t*)(GB+a+0xb5f5)=0;\n", "")
    source = action_routes(source)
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
    if(mixed_is_a033())return 0.0f; /* m62d surface mesh has Y=0. */
    TaintedGround ground=tainted_ground(f32(ab.record+64),f32(ab.record+68),f32(ab.record+72));
    return isfinite(ground.water)?ground.water:TAINTED_SURFACE_Y;
}
#endif""")
    # SDK owns construction, the starting-area field and species statistics.
    # The private destructor must use the registered actor's copied vtable.
    return omit_hooks(source, {
        0x3AD988, 0x5D628, 0xEA24C0, 0xEA35B0, 0xBF340, 0x3A75C8,
        0xEA253C, 0x76154, 0x9A828, 0x1838FC, 0x4A1C84,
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
    text = text.replace("A033_QUEST=11582u", "A033_QUEST=10011582u")
    text = text.replace("qid==11582u || qid==11586u || qid==11583u", "qid==A033_QUEST || qid==10011586u || qid==10011583u")
    begin = text.index("static bool supported_equipment(")
    end = text.index("static void quest_entry(", begin)
    text = text[:begin] + "extern bool abyssal_water_weapon_allowed(void);\n" + text[end:]
    text = edit(text, "    uint32_t equipment=word(actor+0x13c4);\n    if(!equipment){c->r[0]=0;return;}\n    uint32_t type=word(equipment+0x1c)&31;\n    c->r[0]=supported_equipment(type);", "    c->r[0]=abyssal_water_weapon_allowed();")
    # Name localization belongs to the SDK species service.
    text = text.replace("detour[3], prev_owner[3]", "detour[2], prev_owner[2]")
    text = text.replace("hook_rvas[3] = { ENTRY_RVA, OTOMO_RVA, 0x55bc4cu }", "hook_rvas[2] = { ENTRY_RVA, OTOMO_RVA }")
    text = text.replace("handlers[3] = { quest_entry, quest_otomo, monster_msg_fallback }", "handlers[2] = { quest_entry, quest_otomo }")
    text = text.replace('names[3] = { "mg004_water_quest_entry", "mg004_water_quest_otomo", "mg004_monster_msg_fallback" }', 'names[2] = { "abyssal_water_quest_entry", "abyssal_water_quest_otomo" }')
    text = text.replace("i<3", "i<2")
    text = edit(text, "static void quest_entry(Cpu *c)", "extern bool water_ready(uint32_t);\nstatic void quest_entry(Cpu *c)")
    text = edit(text, "c->r[0]=abyssal_water_weapon_allowed();","c->r[0]=water_ready(qid) && abyssal_water_weapon_allowed();")
    access.write_text(text, encoding="utf-8")
    entry = output / "abyssal/mixed_entry_runtime.h"
    text = entry.read_text(encoding="utf-8")
    if text.count("ab_current_qid()==11582u") != 2:
        raise ValueError("Unexpected single-monster branches in 002 mixed controller")
    text = text.replace("ab_current_qid()==11582u", "ab_current_qid()==10011582u")
    text = edit(text, "    *(uint8_t*)(GB+a+0xb5f5)=0;\n", "")
    entry.write_text(mixed_progress(text), encoding="utf-8")


def compile_controllers(legacy, output, zig, include):
    bridge = Path(__file__).resolve().parents[2] / "plugins/em046-02-abyssal-lagiacrus/native"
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
    (output / "abyssal" / root_name).write_text(root, encoding="utf-8")
    mouth_name = "water_abyssal_mouth_impact.h"
    mouth_path = next(path / mouth_name for path in (output / "abyssal", *include)
                      if (path / mouth_name).is_file())
    (output / "abyssal" / mouth_name).write_text(
        mouth_controller(mouth_path.read_text(encoding="utf-8")), encoding="utf-8")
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
    for path in (bridge, legacy / "nro_port/include", legacy / "nro_port/build", legacy / "nro_port",
                 legacy / "core", output / "swim", output / "ceadeus", output / "abyssal", output / "quest_access",
                 output / "stage_alias", *include):
        common.extend(("-I", str(path)))
    jobs = (
        *((output / "ceadeus" / (name+".c"), name, []) for name in ("CeadeusRuntime","ceadeus_actions","ceadeus_gu","ceadeus_ai")),
        (bridge / "quest_access_bridge.c", "WaterQuestAccess", []),
        (bridge / "hunter_bridge.c", "WaterSwim", ["-DWATER_GS_ENABLED=1", "-DWATER_NIGHT_HUNT=1"]),
        (bridge / "monster_bridge.c", "WaterAbyssal", [
            "-DWATER_ABYSSAL_TURN_DEVELOPMENT=1", "-DWATER_ABYSSAL_ATTACK_EXPANSION=1",
            "-DWATER_ABYSSAL_NATURAL_ACTIONS=1", "-DWATER_ABYSSAL_NATURAL_ROOT=1",
            "-DMIXED_TEST_START_HP_PERCENT=100",
        ]),
    )
    runtime = (legacy / "nro_port/guest_runtime.c").read_text(encoding="utf-8")
    libc = runtime[runtime.index("/* Small freestanding libc surface"):]
    runtime = '''#include "engine_module_api.h"
#include "mhgu_guest_compat.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
''' + (bridge / "guest_runtime.inc").read_text(encoding="utf-8") + libc
    runtime_path = output / "guest_runtime.c"
    runtime_path.write_text(runtime, encoding="utf-8")
    assembly = (legacy / "nro_port/arm_cpu_bridge.S").read_text(encoding="utf-8")
    # The old table was linked at a fixed NRO address. Keep the existing
    # 16-byte stubs and store relative offsets for the relocatable content NRO.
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
    jobs += ((runtime_path, "guest_runtime", []), (assembly_path, "arm_cpu_bridge", []))
    for source, name, features in jobs:
        subprocess.run([
            *common, *features, f"-Dmhgu_engine_module_entry={name}_entry",
            f"-Dmhgu_engine_module_api={name}_api", "-c", str(source),
            "-o", str(output / f"{name}.o"),
        ], check=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--legacy", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--zig", type=Path)
    parser.add_argument("--include", type=Path, action="append", default=[])
    args = parser.parse_args()
    prepare(args.legacy, args.output)
    if args.zig:
        compile_controllers(args.legacy, args.output, args.zig, args.include)
