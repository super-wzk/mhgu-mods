"""Split the 002 recovery branches at their slot request, keeping original tails."""
from pathlib import Path
from prepare_native import edit

def prepare(swim, include):
    def read(name):
        return next((root/name).read_text("utf8") for root in (swim,*include) if (root/name).is_file())
    def save(name,x):
        (swim/name).write_text(x,"utf8")
    save('water_quest_ids.h',read('water_quest_ids.h').replace(' || id == 11503u','').replace(' || id == 11584u',''))
    cases=[]
    for name,kinds in [('guard_recovery',('GS','GL')), ('lance_guard',('LANCE',)),
                       ('sns_guard',('SNS',)), ('hbg_guard',('HBG',))]:
        name='water_'+name+'.h'
        x=read(name)
        if kinds==('LANCE',):
            begin=x.index('            if(!release_running() || !water_lance_guard_clear() || !enter_water_state')
            end=x.index('            c->r[0]=0;return true;',begin)
            request=x[x.index('water_lance_request(',begin)+len('water_lance_request('):x.index('))s.fault',begin)]
            x=x[:begin]+"""            if(!release_running() || !water_lance_guard_clear())s.fault=true;
            else defer_swim(COUNTER_RETURN,"""+request+");\n"+x[end:]
        for k in kinds:
            mark='        if(!s.fault && !enter_water_state(false))s.fault=true;'
            begin=x.index(mark)
            end=x.index('\n    }',begin)
            tail=x[begin+len(mark):end]
            after=x.index('    c->r[0]=0;return true;',end)
            cases.append('case '+k+'_RETURN: {'+tail+'\n    }\n'+x[end+6:after]+'    break;\n')
            x=x[:begin]+'        if(!s.fault)defer_swim('+k+'_RETURN,slot);\n        c->r[0]=0;return true;'+x[end:]
        save(name,x)
    save('swim_guard_resume.inc','\n'.join(cases))
    x=read('water_hurt_recovery.h')
    x=edit(x,'case 6:return 12;case 7:return 13;',
             'case 6:case 117:case 141:return 12;case 7:case 118:case 142:return 13;')
    x=edit(x,'        case 13:case 14:return 75;\n'
             '        /* Ceadeus body row35 has source type5. Actual JP2898434 water\n'
             '         * request is6:37,28AB378(mode5):263 x3,264,then3:12.\n'
             '         * GU\'s type5 admission requests64:16. Other monsters\' GU wind\n'
             '         * type5 is not this source reaction, so do not map it globally. */\n'
             '        case 16:\n'
             '            if(water_rt_quest_giant_hurt(swim_quest_id()))return 37;\n'
             '            return ~0u;',
             '        /* Tremor / heat-shock (dt=37/40/44 -> 64:12/13/14/15/80/86..90) and\n'
             '         * climbing/special-state stagger (64:31) across Dire Miralis & Abyssal. */\n'
             '        case 12:case 13:case 14:case 15:case 80:\n'
             '        case 86:case 87:case 88:case 89:case 90:return 75;\n'
             '        case 31:return 10;\n'
             '        /* Wind pressure (dt=5/6 -> 64:16/17/18/97/101) while swimming:\n'
             '         * map to 3U underwater current/shock recovery (source 37). */\n'
             '        case 16:case 17:case 18:case 97:case 101:return 37;\n'
             '        /* Abyssal body/shell knockdowns (dt=12 -> 64:38, dt=49 -> 64:67). */\n'
             '        case 38:return 8;\n'
             '        case 67:return 12;')
    x=edit(x,'    stop_water_velocity();\n    if(ok){memcpy(s.hurt_position,(void*)(GB+a+0x40),12);s.hurt_position_ready=true;}\n    else {water_set_fault(__FILE__,__LINE__);event("water stun native operation unavailable");}',
             '    if(s.hurt_active)*(uint8_t*)(GB+a+0x2505)=2;\n    stop_water_velocity();\n    if(ok){memcpy(s.hurt_position,(void*)(GB+a+0x40),12);s.hurt_position_ready=true;}\n    else {water_set_fault(__FILE__,__LINE__);event("water stun native operation unavailable");}')
    x=edit(x,'            } else if((source==12 || source==13) && s.hurt_phase==1) {\n                s.hurt_phase=2;*(uint8_t*)(GB+a+5)=2;\n                ok=water_hurt_play(258,4);\n            } else {',
             '            } else if((source==12 || source==13) && s.hurt_phase==1) {\n                s.hurt_phase=2;*(uint8_t*)(GB+a+5)=2;\n                ok=water_hurt_play(258,4);\n            } else if((int32_t)u32(a+0x2898)>=50) {\n                if(!roar && !shock && source!=10 && source!=11)ok=water_hurt_timer(6);\n                s.hurt_active=false;s.hurt_finishes++;\n                ok=ok && water_weapon_request_stun();\n                event("source water injury finished with stun; entering underwater stun");\n            } else {')
    x=edit(x,'    /* Include the recovery/handoff update: native animation sampling still\n     * follows it even though hurt_active was just cleared. */\n    if(ok){memcpy(s.hurt_position,(void*)(GB+a+0x40),12);s.hurt_position_ready=true;}',
             '    /* Include the recovery/handoff update: native animation sampling still\n     * follows it even though hurt_active was just cleared. */\n    if(s.hurt_active)*(uint8_t*)(GB+a+0x2505)=2;\n    if(ok){memcpy(s.hurt_position,(void*)(GB+a+0x40),12);s.hurt_position_ready=true;}')
    for arg in ('6','(roar || shock)?12:4'):
        begin=x.index('                ok=ok && enter_water_state(false);')
        end=x.index('\n',x.index('else ok=ok && play(0,'+arg+');',begin))
        x=x[:begin]+'                if(ok)defer_swim(HURT_RETURN,(u8(a+0x2749)&1)?0:'+arg+');'+x[end:]
    save('water_hurt_recovery.h',x)
    # Tainted Sea motion handoff must cover all 5 underwater shield weapons and faint,
    # matching water_motion_handoff.h (Underwater Ruin).
    mwm=read('mixed_water_motion.h')
    mwm_old_1=('    bool hurt=group==64 && (slot==26 || water_hurt_source(slot)!=~0u);\n'
               '    bool guard=group==32 && gs.native_guard_reaction;\n'
               '    return (s.swimming && (private_action(a) ||\n'
               '        (s.native_item && water_item_action(a)) || s.native_carve || hurt || guard)) ||\n'
               '        (s.reaction_pending && hurt);')
    mwm_old_5=('    bool hurt=group==64 && (slot==26 || water_hurt_source(slot)!=~0u);\n'
               '    bool guard=group==32 && (gs.native_guard_reaction || gl.native_guard_reaction || sns.native_guard_reaction || lance.native_guard_reaction || lbg.native_guard_reaction);\n'
               '    return (s.swimming && (private_action(a) ||\n'
               '        (s.native_item && water_item_action(a)) || s.native_carve || hurt || guard)) ||\n'
               '        (s.reaction_pending && hurt);')
    mwm=edit(mwm, mwm_old_5 if mwm_old_5 in mwm else mwm_old_1,
                 '    bool hurt=group==64 && (slot==26 || water_hurt_source(slot)!=~0u);\n'
                 '    bool faint=group==256 && (slot<=4 || slot==10) && s.area>=1 && s.area<=3;\n'
                 '    bool guard=group==32 && (gs.native_guard_reaction || gl.native_guard_reaction ||\n'
                 '        sns.native_guard_reaction || lance.native_guard_reaction || lbg.native_guard_reaction);\n'
                 '    return (s.swimming && (private_action(a) ||\n'
                 '        (s.native_item && water_item_action(a)) || s.native_carve || hurt || faint || guard)) ||\n'
                 '        (s.reaction_pending && (hurt || faint)) || (s.faint_active && faint);')
    save('mixed_water_motion.h',mwm)
    x=read('water_common.h')
    x=x[:x.index('static void item_post_hook')]+x[x.index('static bool water_item_dispatching;'):]
    for _ in range(2):
        begin=x.index('enter_water();')
        end=x.index('\n',x.index('if(sns_item_return_drawn)',begin))
        x=x[:begin]+'defer_swim(ITEM_RETURN,sns_item_return_drawn);sns_item_return_drawn=false;'+x[end:]
    x=x.replace(' projectile-posts=%u','').replace('s.item_effect_calls,s.item_posts,','s.item_effect_calls,')
    save('water_common.h',x)
    # A miss must let the SDK continue. Calling the patched site would recurse.
    save('water_gs_runtime.h',edit(read('water_gs_runtime.h'),'original(c,MAIN+0x2a8a88);','c->r[0]=0;'))
    save('water_sa_attack.h',edit(read('water_sa_attack.h'),'original(c,MAIN+0x169548);','float miss=-1;memcpy(c->simd,&miss,4);'))
    for name in ('guard_recovery','lance_guard','sns_guard','hbg_guard','hurt_recovery','common'):
        assert 'enter_water' not in read('water_'+name+'.h')
