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
    for arg in ('6','(roar || shock)?12:4'):
        begin=x.index('                ok=ok && enter_water_state(false);')
        end=x.index('\n',x.index('else ok=ok && play(0,'+arg+');',begin))
        x=x[:begin]+'                if(ok)defer_swim(HURT_RETURN,(u8(a+0x2749)&1)?0:'+arg+');'+x[end:]
    save('water_hurt_recovery.h',x)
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
