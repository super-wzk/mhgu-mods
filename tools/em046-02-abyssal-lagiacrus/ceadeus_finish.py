"""Dev03. Keep the supplied 002 controllers and apply the source deltas."""
from ceadeus_progress import one


def apply(d):
    def edit(name, *steps):
        f=d/name
        s=f.read_text('utf8')
        for before,after in steps:
            if s.count(before)!=1:
                raise ValueError((name,before,s.count(before)))
            s=s.replace(before,after)
        f.write_text(s,'utf8')

    a=d/'ceadeus_actions.c'
    s=a.read_text('utf8')
    i=s.index('    if(!i || time==(float)keys[i].time)')
    j=s.index('    return 0;',i)
    body=s[i:j].replace('keys[i-1].','prev->').replace('keys[i].','key->')
    s=s[:i]+'''    const CeMovieKey *key=ce_movie_key(scene,keys,i);
    const CeMovieKey *prev=i?ce_movie_key(scene,keys,i-1):key;
'''+body+s[j:]
    a.write_text(s,'utf8')
    edit(a.name,('#include "ceadeus_scene50_data.h"',
                 '#include "ceadeus_scene50_data.h"\n#include "ce_scene62.inc"'),
         ('}else if(s->phase==2){\n            if(ENGINE(CE_SCENE_TIMER,125',
          '''}else if(s->phase==2){
            /* 248148C..148E0: apply pitch only inside motion207's window. */
            ENGINE(CE_SCENE_TILT,1,0,0,110.f,360.f);
            if(ENGINE(CE_SCENE_TIMER,125'''))
    edit('ceadeus_gu.c',('    case CE_SCENE_TILT:\n        write32', '''    case CE_SCENE_TILT:
        if(a){
            uint32_t rec=read32(g,g->actor+0x1428);
            args[1]=5;
            if(invoke(g,0xb0a24,args,3,fp,2)){
                float rate=readf(g,g->actor+0x50c);
                int32_t delta=(int32_t)(45.51200103759765625f*(rate+rate));
                write32(g,rec+0x50,read32(g,rec+0x50)-(uint32_t)delta);
            }
            return 1;
        }
        write32'''))
    edit('ceadeus_visual.h',('    put32(ce.actor+0x110,parts);','''    /* Source 102156B0. GU part-state stride is twelve bytes. */
    if(!ce_is_goldbeard() && ce.record){
        unsigned back=read8(ce.record+0x3bc+36)>=2;
        unsigned tail=read8(ce.record+0x3bc+60)>0;
        parts=(parts&~((3u<<7)|(3u<<10)))|(1u<<(7+back))|(1u<<(10+tail));
    }
    put32(ce.actor+0x110,parts);'''))
    edit('ceadeus_audio.h',
         (r'    bool attack=ce_audio_load(&ce_attack_audio_resource,"ceadeus\\snd\\attack");',
          r'''    /* 4 and 6 use the actor's full em020 SRQR. Keep the spatial
     * world pose and owner token, including the authored separate wave IDs. */
    const char *bank=ce_is_goldbeard()?
        "sound\\se\\em\\em058_05\\snd_em058_05":
        "sound\\se\\em\\em058_04\\snd_em058_04";
    bool attack=ce_audio_load(&ce_attack_audio_resource,bank);'''))
    edit('ceadeus_intro_native.h',
         ('if(ours && !ce.demo.playing && !ce.demo.waiting && !ce.demo.scene50_seen &&',
          '''if(ours && !ce.spawn_request && !ce.demo.playing &&
       !ce.demo.waiting && !ce.demo.scene50_seen &&
       (read8(ce.actor+0x73e0)<10 ||
        (read8(ce.actor+0x73e0)==13 && read8(ce.actor+0x73e1)==1)) &&'''))
    edit('CeadeusRuntime.c',
         ('bool break_effect;', 'uint8_t spawn_request;bool break_effect;'),
         ('identical camera/action to scene 50','same action, authored dcm062 camera'),
         ('''            if(!invoke(0x6bbf4,ce.actor,3,0,0,&r) ||
               !invoke(0xbc8b0,ce.actor,2,0,0,&r) ||
               !guest_call(NULL,0x76154,request,5,NULL,0,&r) ||
               read8(ce.actor+0x73e0)!=0 || read8(ce.actor+0x73e1)!=4)ce.gu.failed=1;
            if(!ce.gu.failed){c->r[0]=ce.actor;dispatch_hook(c);}''',
          '''            if(!invoke(0x6bbf4,ce.actor,3,0,0,&r) ||
               !invoke(0xbc8b0,ce.actor,2,0,0,&r))ce.spawn_pending=true;
            else if(!guest_call(NULL,0x76154,request,5,NULL,0,&r) ||
                    read8(ce.actor+0x73e0)!=0 || read8(ce.actor+0x73e1)!=4)ce.spawn_request=1;
            else {c->r[0]=ce.actor;dispatch_hook(c);}'''),
         ('''           !invoke(0xbc8b0,ce.actor,2,0,0,&r) ||
           !guest_call(NULL,0x76154,args,5,NULL,0,&r) ||
           read8(ce.actor+0x73e0)!=13 || read8(ce.actor+0x73e1)!=0)
            ce.gu.failed=1;''',
          '''           !invoke(0xbc8b0,ce.actor,2,0,0,&r))ce.spawn_pending=true;
        else if(!guest_call(NULL,0x76154,args,5,NULL,0,&r) ||
                read8(ce.actor+0x73e0)!=13 || read8(ce.actor+0x73e1)!=0)
            ce.spawn_request=2;'''),
         ('        if(!ce.gu.failed) {\n            c->r[0]=ce.actor;dispatch_hook(c);',
          '        if(!ce.spawn_pending && !ce.spawn_request) {\n            c->r[0]=ce.actor;dispatch_hook(c);'),
         ('    if(ce.gu.pending) {','''    if(ce.spawn_pending){
        finish_source_spawn(c);active_cpu=old;c->r[0]=0;return;
    }
    if(cat==11 || cat==12){ce.spawn_request=0;}
    if(cat!=10 && ce.spawn_request){
        uint32_t want=ce.spawn_request==1?0:13, sub=want?0:4, result=0;
        if(cat!=want || action!=sub){
            uint32_t args[]={a,want,sub,1,0};
            if(!guest_call(NULL,0x76154,args,5,NULL,0,&result) ||
               read8(a+0x73e0)!=want || read8(a+0x73e1)!=sub){
                active_cpu=old;c->r[0]=0;return;
            }
            cat=want;action=sub;
        }
        ce.spawn_request=0;ce.demo.waiting=want==13;
    }
    if(ce.gu.pending) {'''),
         ('static void target_command_hook(Cpu *c) {','static void ce_route_command(Cpu *c) {'),
         ('static Hook hooks[]=','''/* The synchronous 82510 think call may reenter an EMG command.
 * Its own bridge frame, not the outer frame, owns the guest spills. */
static void target_command_hook(Cpu *c){
    bool nested=in_call;
    in_call=false;
    ce_route_command(c);
    in_call=nested;
}
static Hook hooks[]='''))
