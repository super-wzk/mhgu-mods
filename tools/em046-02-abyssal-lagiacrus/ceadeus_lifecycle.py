"""Apply 3U action and scene lifecycles after the base 002 adaptation."""
from ceadeus_progress import one


def apply(d):
    def edit(name, fn):
        f=d/name
        orig=f.read_text('utf8')
        s=fn(orig)
        if s==orig or 'ce.gu.failed' in s or 'g->failed' in s:
            raise ValueError(name)
        f.write_text(s,'utf8')

    def runtime(s):
        s=one(s,'/* Verbatim WaterAbyssal synchronous bridge','static bool invoke(', '#include "ce_call.inc"\n')
        s=one(s,'static bool move_script(', 'static bool move_visible(', '')
        s=one(s,'    if(!manager || !active_cpu)return false;', '    float to[4];','    if(!manager)return false;\n    _Alignas(16) uint32_t buf[32]={0};uint32_t scratch=(uintptr_t)buf;\n')
        s=s.replace('ce.route_query=false;memcpy((void *)(GB+scratch),saved,128);','ce.route_query=false;')
        s=s.replace('unsigned first=move_word(node+4),index=0;', 'unsigned first=move_word(node+4),index=0;\n    ce.move_index=0;')
        s=one(s,'static bool move_target(', 'static void monster_name_hook(', '#include "ce_route.inc"\n')
        s=one(s,'/* The synchronous 82510 think call', 'static Hook hooks[]=', '')
        s=s.replace('uint32_t move_node,move_index;', 'uint32_t move_node,move_index,parent_next;\n    uint8_t parent_group,parent_slot;')
        s=s.replace('uint32_t scene_known,scene_values,scene_pending;', '')
        s=s.replace('#include "ceadeus_walls.h"', '#include "ce_scene.inc"\n#include "ceadeus_walls.h"')
        s=s.replace('ce.wall_bits[1]=7;ce.wall_bits[2]=7;', 'ce_restore_scenes();')
        s=s.replace('        ce.scene_known|=(1u<<9)|(1u<<10);\n','')
        s=one(s,'        uint32_t bit=1u<<(q-CE_AI_SCENE_BASE);','    CeQueryInput input=', '        c->r[0]=ce_scene_state(q-CE_AI_SCENE_BASE);return;\n    }\n')
        s=one(s,'    if(scene) {\n        uint32_t bit=1u<<scene;', '    c->r[0]=0;', '    if(scene)ce_scene_set(scene,true);\n')
        s=s.replace('The material and camera consumers acknowledge 9/10 on admission.', '9/10 are camp breakables, mapped by the stage scene table.')
        s=one(s,'    if(!ceadeus_source_point_species(', 'static void area_committed_hook(', '''    bool found=ceadeus_source_point_species((read32(a+0xb5f4)&65535u)==0x53a?70u:20u,area,c->r[1]&255,point);
    if(!found){
        /* GU B3E04: return the actor position on a missing map point. */
        memcpy(point,(void *)(GB+read32(a+0x1428)+64),12);point[3]=0;
    }
    memcpy((void *)(GB+c->r[2]),point,sizeof point);
    uint32_t radius=0x43960000u;
    put32(a+0xba30,radius);memcpy(c->simd,&radius,4);
    c->r[0]=found;
}
''')
        s=s.replace('if(op==CE_DEMO_FX){if(b==50)','if(op==CE_DEMO_FX){if(b==3)return ce_scene50_joint(3,x,0,0);if(b==50)')
        s=s.replace('    if(ce.gu.failed)return false;\n','')
        s=s.replace('ce.gu.failed=1;return false;', 'return false;')
        s=s.replace('    if(!ce.gu.failed) {','    {')
        s=s.replace(' failed=%u','').replace(',ce.gu.failed);',');')
        s=s.replace('    bool ok=invoke(0xa134c,','    uint32_t owner=read32(ce.actor+0x73e8)&65535u;\n    bool ok=invoke(0xa134c,')
        s=s.replace('    if(ce.reaction_finished)return','    if(owner!=(read32(ce.actor+0x73e8)&65535u) || category!=read8(ce.actor+0x73e0))return true;\n    if(ce.reaction_finished)return')
        s=s.replace('return !ce.gu.failed;', 'return true;')
        s=s.replace('    return category==10 && action>=224', '    if(category==11)return 10; /* 247F7B8 selects the terminal handler. */\n    return category==10 && action>=224')
        s=s.replace('category,action,read8(a+0x73e8),','category,action,read32(a+0x73e8)&65535u,')
        return s
    edit('CeadeusRuntime.c',runtime)

    def service(s):
        s=one(s,'    /* A failed entry','    g->completed=0;', '')
        s=s.replace('    if(g->failed)return 0;\n','')
        s=s.replace('n,fp,nf,&result))g->failed=1;', 'n,fp,nf,&result))return 0;')
        s=s.replace('g->failed=1;return 0;', 'return 0;')
        s=s.replace(' && !g->failed','').replace('!g->failed && ','').replace('return !g->failed;','return 1;')
        s=one(s,'        uint32_t area=read8(g,g->actor+0x1054);\n        float pt[4];','        for(unsigned i=0;i<4;i++)writef(g,record+0x1d0', '''        float pt[4];
        /* 247A7FC and 247AB34 address em070's area 3 point table. */
        if(!ceadeus_source_point_species(g->species,3,a,pt))return 0;
''')
        return s
    edit('ceadeus_gu.c',service)
    edit('ceadeus_gu.h',lambda s:s.replace('uint32_t failed, completed,','uint32_t completed,').replace('uint8_t source_seq,source_category,source_action;', 'uint16_t source_seq;uint8_t source_category,source_action;'))

    def actions(s):
        s=s.replace('}else if(s->phase==1 && ENGINE(CE_SCENE_TIMER,215,0,0,0,0)){','''}else if(s->phase==1){
            if(ENGINE(CE_CROSS_FRAME,0,0,0,178,0))ENGINE(CE_DEMO_FX,0,3,0,1.f,0);
            if(ENGINE(CE_CROSS_FRAME,0,0,0,282,0))ENGINE(CE_DEMO_FX,0,3,0,1.5f,0);
            if(!ENGINE(CE_SCENE_TIMER,215,0,0,0,0))return 1;''')
        s=s.replace('s->phase=4;ENGINE(CE_PLAY,41,1,0,40,0);\n        }','s->phase=4;ENGINE(CE_PLAY,41,1,0,40,0);\n        }else if(s->phase==4)ENGINE(CE_DEMO_SURFACE_HOLD,0,0,0,0,0);',1)
        i=s.index('uint32_t pt_a=')
        pre,s=s[:i],s[i:]
        for pt,phase in [('pt_a',1),('pt_b',4)]:
            s=s.replace('s->phase='+str(phase)+';','',1)
            call='ENGINE(CE_SET_TARGET_POINT,'+pt+',0,0,0,0)'
            s=s.replace(call+';', 'if(!'+call+')return 1;\n            s->phase='+str(phase)+';',1)
        return pre+s
    edit('ceadeus_actions.c',actions)

    def intro(s):
        s=s.replace('(ce_is_goldbeard() || (ce.scene_pending&(1u<<10)) || (ce.scene_values&(1u<<10)))','ce_scene_state(10)')
        s=s.replace('ce.scene_pending&=~(1u<<10);','')
        s=s.replace('if(ours && !ce.spawn_request', 'if(ours && !ce.spawn_pending && !ce.spawn_request')
        return s
    edit('ceadeus_intro_native.h',intro)
    edit('ceadeus_intro_fx.h',lambda s:s.replace('node->category=13;node->action=2;', 'node->category=13;node->action=action;').replace(
        '    CeFollowFx *node=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof *node);\n    if(!node)return false;\n    node->handle=ce_fx_post(1723,','''    unsigned action=read8(ce.actor+0x73e1);
    if(action==3){
        uint32_t stage=read32(MAIN+0x188ca48);
        if(!stage || read8(stage+0x49)!=read8(ce.actor+0x1054) || position[1]>0.f)return false;
    }
    CeFollowFx *node=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof *node);
    if(!node)return false;
    node->handle=ce_fx_post(1723,'''))
    edit('ceadeus_water.h',lambda s:s.replace(' && !ce.gu.failed',''))
    edit('ceadeus_visual.h',lambda s:one(s,'    if(!goldbeard && area==2 && (ce.scene_pending', 'if(goldbeard)ce_visual_lut_phase=2u;', '    '))
    def walls(s):
        s=s.replace('    ce.scene_known|=(1u<<6)|(1u<<7)|(1u<<8);\n','')
        s=one(s,'    ce.wall_bits[area]|=(uint8_t)bit;', 'static void collision_hook(', '''    unsigned scene=ce_wall_desc[i].scene;
    if(scene==255)ce.wall_bits[area]|=(uint8_t)bit;
    else ce_scene_set(scene,presentation);
    if(presentation) {
        ce.wall_pending[area]|=(uint8_t)bit;
        ce_wall_audio(i);
    }
}
''')
        return s.replace('ce.gu.failed=1;break;', 'continue;')
    edit('ceadeus_walls.h',walls)
    edit('ceadeus_wall_data.h',lambda s:s.replace('};\nstatic const unsigned char ce_wall_shapes','{0,0,9,0,{0}},\n{0,1,10,0,{0}},\n};\nstatic const unsigned char ce_wall_shapes'))
    edit('ceadeus_wall_debris_data.h',lambda s:s.replace('m01','m62'))
    def debris(s):
        s=s.replace('CE_WALL_COUNT','CE_VISUAL_COUNT')
        s=s.replace('#include "ceadeus_wall_fx_data.h"', '''#include "ceadeus_wall_fx_data.h"
#include "ce_camp.inc"
enum {CE_VISUAL_COUNT=CE_WALL_COUNT+2, CE_FX_BASE_COUNT=sizeof ce_wall_fx_events/sizeof *ce_wall_fx_events,
      CE_FX_ALL=CE_FX_BASE_COUNT+sizeof ce_camp_fx/sizeof *ce_camp_fx};
static const CeWallDebrisConfig *ce_debris_rule(unsigned w,unsigned i){
    return w<CE_WALL_COUNT?&ce_wall_debris_config[3*w+i]:&ce_camp_debris[3*(w-CE_WALL_COUNT)+i];
}
static __typeof__(ce_wall_fx_events[0]) *ce_wall_event(unsigned e){
    return e<CE_FX_BASE_COUNT?&ce_wall_fx_events[e]:&ce_camp_fx[e-CE_FX_BASE_COUNT];
}''')
        s=s.replace('ce_wall_model_names[w*3+i]', 'w<CE_WALL_COUNT?ce_wall_model_names[w*3+i]:ce_camp_names[(w-CE_WALL_COUNT)*3+i]')
        s=s.replace('ce_wall_debris_config[w*3+i]', '(*ce_debris_rule(w,i))')
        s=s.replace('sizeof ce_wall_fx_events/sizeof ce_wall_fx_events[0]', 'CE_FX_ALL')
        for e in ['e','event']:
            s=s.replace('ce_wall_fx_events['+e+'].','ce_wall_event('+e+')->')
        return s.replace('            unsigned scene=ce_wall_desc[w].scene;\n            if(scene<32)ce.scene_pending&=~(1u<<scene);\n','')
    edit('ceadeus_wall_debris_native.h',debris)
