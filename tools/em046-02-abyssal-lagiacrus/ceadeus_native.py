"""Adapt the supplied 002 sea-dragon controller. Keep engine code in its original C units."""
from pathlib import Path
import shutil
import re

def replace_block(s, start, stop, code):
    at = s.index(start)
    return s[:at] + code + s[s.index(stop, at):]

def prepare(source, output):
    for name in ('water_quest_ids.h','water_hurt_recovery.h','water_giant_camera.h'):
        path=output/'swim'/name
        data=re.sub(r'(?<![0-9])1158([236])u',r'1001158\g<1>u',path.read_text('utf8'))
        data=data.replace('if((read32(e+0xb5f4)&65535u)!=58u)continue;',
                          'uint32_t species=read32(e+0xb5f4)&65535u; if(species!=0x43a && species!=0x53a)continue;')
        path.write_text(data,'utf8')
    d = output/'ceadeus'
    shutil.copytree(source/'ceadeus', d, ignore=shutil.ignore_patterns("test_*","*.dll","*.pdb","*.lib"))
    def edit(name, f):
        path = d / name
        path.write_text(f(path.read_text('utf8')), 'utf8')
    s = (d/'CeadeusRuntime.c').read_text('utf8')
    s = s.replace('CE_QUEST_PRIMARY=11586, CE_QUEST_STORY=12515, CE_QUEST_GOLDBEARD=11583',
                  'CE_QUEST_PRIMARY=10011586, CE_QUEST_GOLDBEARD=10011583')
    s = s.replace(' || id==CE_QUEST_STORY','').replace(' || q==CE_QUEST_STORY','')
    s = s.replace('ce_quest_id()==11582u','ce_quest_id()==10011582u').replace('read8(world+0x48)==1u','read8(world+0x48)==2u')
    s = replace_block(s,'    if(read32(a)!=MAIN+0x17d3094','/* Verbatim','''    if(!a || !read32(a) || read32(a)==MAIN+0x17d3094)return false;
    uint32_t kind=read32(a+0xb5f4)&65535u;
    return kind==0x43au || kind==0x53au;
}
''')
    s=s.replace('return ce_quest_id()==CE_QUEST_GOLDBEARD;', '''return ce.actor ? (read32(ce.actor+0xb5f4)&65535u)==0x53au :
                    ce_quest_id()==CE_QUEST_GOLDBEARD;''')
    s=s.replace('static Cpu *active_cpu;', '''static Cpu *active_cpu;
static uint32_t ce_model_methods[2+0x13c/4];
#define CE_MODEL_VT ((uint32_t)&ce_model_methods[2])
''')
    s=s.replace('    init_progress(1);','    uint32_t kind=read32(a+0xb5f4)&65535u;\n    init_progress(1);')
    s=s.replace('manager,48,58,0,&arc','manager,48,kind,0,&arc').replace('manager,58,0,0,&r))ce.requested','manager,kind,0,0,&r) && r)ce.requested')
    s=s.replace('50,51,52,55,56','50,51,52,53,55,56').replace('111,112,200,202','111,112,200,201,202')
    s=replace_block(s,'        /* Explicit opt-in acceptance aid.','        ce.pursuit_hp_threshold=.75f;', '')
    s=replace_block(s,'    /* The opt-in stationary target','    GuestFn fn=lookup','')
    s=replace_block(s,'    if(ce.test.active && cat==0)','    if(cat==5 &&','')
    s=s.replace('    original(c,MAIN+CE_HOST_DESTROY);','')
    s=s.replace('shell16_registered=false;', '''if(ce_root)invoke(0x887660,ce_root,0,0,0,&r);
        ce_root=0;ce_local=false;''')
    s=s.replace('if(ce.actor!=a)reset_actor(a);','''if(ce.actor!=a){
        if(ce.actor){Cpu last=*c;last.r[0]=ce.actor;destroy_hook(&last);}
        reset_actor(a);
    }''').replace('static void init_hook(Cpu *c) {','static void destroy_hook(Cpu *c);\nstatic void init_hook(Cpu *c) {')
    s=s.replace('if(ce.actor){Cpu last=*c;last.r[0]=ce.actor;destroy_hook(&last);}', 'if(ce.actor){init_log("[Ceadeus] previous actor still bound\\n");pending_init(a);return;}')
    s=s.replace('b==2 || b==3','b==2 || b==3 || b==10')
    s=s.replace('if(!shell16_begin_sub(b,y)){ce.gu.failed=1;return 0;}','if(!shell16_begin_sub(b,y)){init_log("[Ceadeus] declined beam %u\\n",b);return 0;}')
    s=s.replace('if(!shell13_begin_kind(b)){ce.gu.failed=1;return 0;}','if(!shell13_begin_kind(b))return 0;')
    s=s.replace('if(!ce_attack_fx(b,c,x,y)){ce.gu.failed=1;return 0;}','if(!ce_attack_fx(b,c,x,y))return 0;')
    s=s.replace('if(completion_previous){c->pc=completion_previous;runtime_dispatch(c);}', 'if(completion_previous)((GuestFn)completion_previous)(c);')

    s=s.replace('    ce.ready=true;', '''    ce.ready=true;
    init_log("[Ceadeus] ready %x kind=%x bank=%x\\n",a,kind,ce.bank);''',1)
    s=s.replace('if(!ce.unsupported && logger)logger(', 'if(!ce.unsupported)init_log(')
    s=s.replace('ce.category=category;ce.action=action;ce.action_valid=true;', '''ce.category=category;ce.action=action;ce.action_valid=true;
        if(ce.demo.waiting && (category!=13 || action!=(ce.demo.scene==50?2u:0u)))
            ce.demo.waiting=false;
        init_log("[Ceadeus] accepted %u/%u seq=%u script=%u/%u pc=%x\\n",
            category,action,read8(a+0x73e8),read8(a+0x72fc),read8(a+0x72fd),read32(a+0x72f8));''')
    # Use the C callbacks directly instead of performance wrappers.
    names=dict(re.findall(r'ceperf_call\(c,(\d+),(\w+),',s))
    assert len(names)==44
    s=replace_block(s,'typedef struct {unsigned long long calls','static Hook hooks[]=', '')
    s=s[:s.index('static void ceperf_report(void) {')]
    s=re.sub(r'ceperf_(\d+)',lambda m:names[m[1]],s)
    s+='#define COUNT (sizeof hooks/sizeof hooks[0])\n_Static_assert(COUNT==44,"002 hook order");\n#include "ce_bind.inc"\n'
    (d/'CeadeusRuntime.c').write_text(s,'utf8')
    edit('ceadeus_music.h',lambda h:h.replace(' || id==CE_QUEST_STORY','').replace('read8(world+0x48)==1','read8(world+0x48)==2'))
    edit('ceadeus_intro_native.h',lambda h:h.replace('forward_shared(c,CE_HOST_INTRO_CAMERA,intro_camera_previous);','/* already called at 21AFC */').replace('forward_shared(c,CE_HOST_INTRO_RESET,intro_reset_previous);','/* continue at 1E964 */').replace('if(ce.demo.scene==50 && (ce.demo.playing || ce.demo.waiting) &&','''if(ce.demo.scene!=50 && (ce.demo.playing || ce.demo.waiting) &&
       (read8(ce.actor+0x73e0)!=13 || read8(ce.actor+0x73e1)!=0))ce_demo_release(false);
    if(ce.demo.scene==50 && (ce.demo.playing || ce.demo.waiting) &&'''))
    edit('ceadeus_wall_debris.h',lambda h:h.replace('float integral,part=modff(t,&integral);int i=(int)integral%4;',
            'int integral=(int)t;float part=t-(float)integral;int i=integral%4;'))
    edit('ceadeus_walls.h',lambda h:h.replace('    forward_shared(c,CE_HOST_COLLISION_PROCESS,collision_previous);','    /* 16B164 resumes in ce_wall_pass. */').replace('if(previous){c->pc=previous;runtime_dispatch(c);}', 'if(previous)((GuestFn)previous)(c);'))
    edit('ceadeus_actions.c',lambda h:h.replace('CE_EVENT_SHELL13,2,3,0,1.299','CE_EVENT_SHELL13,10,3,0,1.299'))
    edit('ceadeus_shell13_native.h',lambda h:h.replace('shell13.subtype==4?880:470','shell13.subtype==4?880:shell13.subtype==10?444:470'))
    def beam(h):
        h=h.replace('static void shell16_stop(void) {','''#include "ce_beam.inc"
static void shell16_stop(void) {
    ce_cancel_beam();memset(&beam,0,sizeof beam);''')
        h=replace_block(h,'    /* Registration queries','    return root &&',r'''    if(!ce_root) {
        const char path[]="ceadeus\\s016\\root04";
        memcpy((void*)(GB+shell16_scratch+256),path,sizeof path);
        if(ce_is_goldbeard()){
            const char gold[]="ceadeus\\s016\\root05";
            memcpy((void*)(GB+shell16_scratch+256),gold,sizeof gold);
        }
        if(!shell16_virtual(manager,48,MAIN+0x1892468,shell16_scratch+256,1,&r)||!r)return false;
        ce_root=r;
    }
    uint32_t root=ce_shell_root(ce.actor);
''')
        h=h.replace('    *created=model;', '''    if(read32(model)!=MAIN+0x176bbe0)return false;
    put32(model,CE_MODEL_VT);
    *created=model;''')
        h=replace_block(h,'    /* Source212F098','    return true;', '''    /* Consume the real native registration once. Deactivate it BEFORE SDK
     * submission to avoid a second contact and automatic GU rearming. */
    if(!shell16_owned() || !read8(object+0x15a1) || read32(object+4996)!=ce_root) {
        shell16_stop();return false;
    }
    beam.owner=ce.actor;beam.slot=subtype==1;beam.live=true;
    beam.targets=read8(object+5040);
    beam.sweep=(CeSweep){.power=read32(object+5088)&65535,.amount=read32(object+5112)&65535,
        .status=read32(object+5104),.radius=500,.duration=100};
    if(!invoke(0x4a2a50,object,0,0,0,&r)){shell16_stop();return false;}
    put32(object+5592,UINT32_MAX);
''')
        h=replace_block(h,'    if(op==CE_S16_CLEAR)','    if(op!=CE_S16_POSE)', '''    if(op==CE_S16_CLEAR){beam.live=false;ce_cancel_beam();return;}
    if(op==CE_S16_REFRESH)return;
''')
        h=h.replace('    if(shell16.object) {\n        float lifetime', '    if(shell16.object) {\n        ce_sweep_beam();\n        float lifetime')
        return h
    edit('ceadeus_shell16_native.h',beam)
    for file in ['ceadeus_shell16_native.h','ceadeus_shell13_native.h','ceadeus_wall_debris_native.h','ceadeus_horn_native.h']:
        edit(file,lambda h:h.replace('==MAIN+0x176bbe0','==CE_MODEL_VT').replace('read32(shell16_movie.model)!=MAIN+0x176bbe0','read32(shell16_movie.model)!=CE_MODEL_VT'))
    # Presentation calls have no authority over the monster state machine.
    for file in ['ceadeus_shell16_native.h','ceadeus_shell13_native.h','ceadeus_attack_fx.h']:
        edit(file,lambda h:h.replace('ce.gu.failed=1;', 'init_log("[Ceadeus] presentation declined %s:%d\\n",__FILE__,__LINE__);'))


    edit('ceadeus_horn_native.h',lambda h:h.replace('const char name[]="enemy', 'char name[]="enemy').replace('memcpy((void *)(GB+shell16_scratch+256),name,sizeof name);',"""for(unsigned j=0;j+8<sizeof name;j++)
            if(!memcmp(name+j,"em058_00",8))name[j+7]=ce_is_goldbeard()?'5':'4';
        memcpy((void *)(GB+shell16_scratch+256),name,sizeof name);"""))

    import ceadeus_progress
    ceadeus_progress.build(d)
    import ceadeus_finish
    ceadeus_finish.apply(d)
    import ceadeus_lifecycle
    ceadeus_lifecycle.apply(d)
