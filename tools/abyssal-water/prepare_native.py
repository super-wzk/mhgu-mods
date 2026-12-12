"""Prepare the existing ARM C controllers for the SDK content plugin."""
import argparse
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
extern bool abyssal_handoff_begin(uint32_t);
extern bool abyssal_handoff_commit(uint32_t);
extern void abyssal_handoff_release(uint32_t);
extern void abyssal_music_release(void);
extern bool abyssal_water_weapon_allowed(void);
extern uint32_t abyssal_equipped_weapon(void);""")
    source = edit(source, "id==11582u || id==11586u || id==11583u", "id==10011582u")
    source = edit(source, "swim_quest_id()==11582u", "swim_quest_id()==10011582u")
    source = edit(source, "return water_quest_id(id) && stage && (read32(stage+0x48)&255)==1;",
                  """uint32_t live=read32(MAIN+0x188ad90);
    uint32_t desc=live?read32(live+164):0;
    if(id==10011582u)
        return desc && u32(desc+8)==id && u8(desc+16)==62 &&
               stage && (read32(stage+0x48)&255)==2;
    return id==11503u && stage && (read32(stage+0x48)&255)==1;""")
    source = edit(source, "static bool enter_water_state(bool idle) {\n    if(quest_is_m14() && !five_water_allowed(s.actor))return false;",
                  """static bool enter_water_clip(unsigned clip,float blend) {
    if(!abyssal_water_weapon_allowed())return false;""")
    source = edit(source, "if(!invoke(0x2ab670,a,GROUP,SLOT,0,&r) || !private_action(a))return false;",
                  """unsigned previous_group=u16(a+0x2506),previous_slot=u16(a+0x250a);
    if(!abyssal_handoff_begin(a))return false;
    if(!invoke(0x2ab670,a,GROUP,SLOT,0,&r) || !private_action(a)){
        abyssal_handoff_release(a);
        return false;
    }
    s.clip=~0u;
    if(!play(clip,blend) || !abyssal_handoff_commit(a)){
        abyssal_handoff_release(a);
        if(previous_group==GROUP && previous_slot==SLOT) {previous_group=1;previous_slot=0;}
        invoke(0x2ab670,a,previous_group,previous_slot,0,&r);
        s.clip=~0u;
        return false;
    }""")
    source = edit(source, "s.swimming=true;s.pitch=0;s.stop_delay=0;s.clip=~0u;",
                  "s.swimming=true;s.pitch=0;s.stop_delay=0;")
    source = edit(source,
                  '    if(idle && !play(0,6)){water_set_fault(__FILE__,__LINE__);event("native playback failed; controller held");return false;}\n', "")
    source = edit(source, "static bool enter_water(void){return enter_water_state(true);}",
                  """static bool enter_water_state(bool idle) {
    if(idle)return enter_water_clip(0,6);
    /* During native recovery the matching weapon handler starts its own clip.
     * Keep the existing claim and let that handler finish the transition. */
    uint32_t r=0;
    if(!abyssal_water_weapon_allowed() || !invoke(0x2ab670,s.actor,GROUP,SLOT,0,&r) ||
       !private_action(s.actor))return false;
    s.clip=~0u;
    return true;
}
static bool enter_water(void){return enter_water_state(true);}""")
    source = edit(source, "if(enter_water_state(false)){", "if(enter_water_clip(clip,clip==13?2:4)){")
    source = edit(source, "            if(!play(clip,clip==13?2:4))water_set_fault(__FILE__,__LINE__);\n", "")
    source = edit(source, "    water_common_release();\n    /* No guest access",
                  "    if(s.actor)abyssal_handoff_release(s.actor);\n    water_common_release();\n    /* No guest access")
    source = edit(source, "        if(dragon.manager || dragon.camera)dragon_reset();",
                  "        if(!s.actor_valid){original(c,MAIN+0x29b8e8);active_cpu=old;return;}\n"
                  "        abyssal_music_release();\n"
                  "        if(dragon.manager || dragon.camera)dragon_reset();")
    source = edit(source, '    const char registry_name[]="mhgu::WeaponRegistryV7";\n    memcpy((void*)(GB+scratch+1632),registry_name,sizeof registry_name);\n', '')
    source = edit(source, "        s.area=area;s.swimming=false;", "        abyssal_handoff_release(a);\n        s.area=area;s.swimming=false;")
    # Shared dispatch and packets belong to the SDK handoff. Per-hunter
    # height, incoming damage and model parts need their own scoped routes.
    return omit_hooks(source, {
        0x29B7D4, 0x282DA8, 0x2B8178, 0x1FED90, 0x1FF308, 0x2B2928,
        0x2E846C, 0x2EE508, 0x94E2A4, 0x175FF4, 0x178B00,
        0x26E64, 0x255CC, 0x2A8A88, 0x282624, 0x32A104, 0x16DB68, 0x169548,
        0x53AAD8, 0x152960, 0x47C68C, 0x1F90,
        0x11BAD38, 0x11C11D0, 0x11C12EC, 0x6487CC, 0x11AA34C,
        0x11AA480, 0x119ED98, 0x308B3C, 0x11A75F8,
    })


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
    source = edit(source, '''    if(!frame_crossed(220,&crossed) ||
       (crossed && !source_area208_shell(u8(a+0x73e1)==15?1:0)) ||
       !frame_crossed(230,&crossed) ||''', '''    if(!frame_crossed(220,&crossed)){block("source208 launch gate unavailable");return;}
    if(crossed && !source_area208_shell(u8(a+0x73e1)==15?1:0))block("source208 shell emission failed");
    if(!frame_crossed(230,&crossed) ||''')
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
    source = edit(source, "static bool source_pair(uint32_t a) {", """#if WATER_ABYSSAL_TURN_DEVELOPMENT
static bool source_approach_action(unsigned action) {
#if WATER_ABYSSAL_NATURAL_ACTIONS
    if(action==10 || action==24 || action==31 || action==32)return true;
#endif
    return action==2;
}
#endif
static bool source_pair(uint32_t a) {""")
    source = edit(source, " || (na>=30 && na<=32)", " || na==30")
    source = edit(source, "(na>=5 && na<=10)", "(na>=5 && na<=9)")
    source = edit(source, "u8(a+0x73e1)==1 || u8(a+0x73e1)==2 ||",
                  "u8(a+0x73e1)==1 || source_approach_action(u8(a+0x73e1)) ||")
    source = edit(source, """        (action==2
#if WATER_ABYSSAL_NATURAL_ACTIONS
        || action==10 || action==31 || action==32
#endif
        )?AB_APPROACH:AB_IDLE;""", """        source_approach_action(action)?AB_APPROACH:AB_IDLE;""")
    source = edit(source, """static void source_approach(void) {
    /* Source24210BC:5/2=(0,0),5/10=(1,0),5/31=(4,0),5/32=(4,1).""",
                  """#if WATER_ABYSSAL_NATURAL_ACTIONS
static float source_approach_water_plane(void);
#endif
static void source_approach(void) {
    /* Source 24210BC: 5/2=(0,0), 5/10=(1,0), 5/24=(3,0), 5/31=(4,0), 5/32=(4,1).""")
    source = edit(source, """        /* Source24211D4 parameter1 replaces the distance budget with700.""",
                  """        if(action==24) {
            ab.source_timer=ab.source_timer_previous=200.0f;
            ab.source_snapshot[1]=source_approach_water_plane();
        }
        /* Source24211D4 parameter1 replaces the distance budget with700.""")
    source = edit(source, '        ab.phase=1;event("source5,2/10/31/32: native approach budget initialized once");',
                  '''        ab.phase=1;event("source5,2/10/24/31/32: native approach initialized");''')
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
    text = text.replace("qid==11582u || qid==11586u || qid==11583u", "qid==A033_QUEST")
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
    access.write_text(text, encoding="utf-8")
    entry = output / "abyssal/mixed_entry_runtime.h"
    text = entry.read_text(encoding="utf-8")
    if text.count("ab_current_qid()==11582u") != 2:
        raise ValueError("Unexpected single-monster branches in 002 mixed controller")
    text = text.replace("ab_current_qid()==11582u", "ab_current_qid()==10011582u")
    text = edit(text, "    *(uint8_t*)(GB+a+0xb5f5)=0;\n", "")
    entry.write_text(mixed_progress(text), encoding="utf-8")


def compile_controllers(legacy, output, zig, include):
    bridge = Path(__file__).resolve().parents[2] / "plugins/abyssal-water/native"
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
    common = [
        str(zig), "cc", "-target", "arm-freestanding-eabi", "-mcpu=cortex_a57",
        "-marm", "-mfpu=neon-fp-armv8", "-mfloat-abi=softfp", "-fPIC",
        "-ftls-model=initial-exec", "-mtp=soft", "-O2", "-ffreestanding",
        "-fno-builtin", "-fno-unwind-tables", "-fno-asynchronous-unwind-tables",
        "-DMHGU_GUEST_NRO=1", "-DMHGU_MONSTERS_NRO=1", "-Wno-macro-redefined",
        "-Wno-pointer-to-int-cast", "-Wno-int-to-pointer-cast",
    ]
    for path in (bridge, legacy / "nro_port/include", legacy / "nro_port/build", legacy / "nro_port",
                 legacy / "core", output / "swim", output / "abyssal", output / "quest_access",
                 output / "stage_alias", *include):
        common.extend(("-I", str(path)))
    jobs = (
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
