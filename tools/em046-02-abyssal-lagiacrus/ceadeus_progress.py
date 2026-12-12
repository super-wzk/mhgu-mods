"""Apply the two sea dragon adaptations to the supplied 002 source."""
import re


def one(s, start, end, body):
    i = s.index(start)
    j = s.index(end, i)
    return s[:i] + body + s[j:]


def build(d):
    def edit(name, transform):
        f = d / name
        s = f.read_text('utf8')
        out = transform(s)
        if s == out:
            raise ValueError(name)
        f.write_text(out, 'utf8')

    # If the caller's cell misses the classified surface, use the authored
    # area plane only where all water triangles define one ungated plane.
    h = (d/'ceadeus_water_data.h').read_text()
    def numbers(k):
        return list(map(int, re.findall(r'-?\d+', h.split('ce_water_'+k+'[]={')[1].split('};')[0])))
    kinds,ids,gates,cells = map(numbers, ('kinds','indices','gates','cells'))
    triangles = h.split('ce_water_triangles[][3][3]={')[1].strip().splitlines()
    planes = []
    for area in (1,2,3):
        faces = {i for a,x,z,o,n in zip(*[iter(cells)]*5) if a==area
                 for i in ids[o:o+n] if kinds[i]&4}
        ys = {float.fromhex(t[:-1]) for i in faces for t in
              re.findall(r'-?0x[0-9a-f.]+p[+-]\d+f', triangles[i])[1::3]}
        assert len(ys)==1 and not any(gates[i] for i in faces)
        planes.append(ys.pop().hex()+'f')
    def runtime(s):
        s=s.replace('ce.gu.surface_valid=isfinite(q.water);',
            'static const float surface[]={'+','.join(planes)+'};\n'
            '        if(!isfinite(q.water) && area>=1 && area<=3)q.water=surface[area-1];\n'
            '        if(!isfinite(q.water)){active_cpu=old;c->r[0]=0;return;}')
        s=s.replace('ce.gu.action=(CeActionState){0};','ce.gu.pending=0;ce.gu.action=(CeActionState){0};')
        s=s.replace('    if(cat==5 && (action==7', '''    if(ce.gu.pending) {
        ceadeus_resume(&ce.gu);
        c->r[0]=0;active_cpu=old;return;
    }
    if(cat==5 && (action==7''')
        return s
    edit('CeadeusRuntime.c',runtime)
    edit('ceadeus_gu.h',lambda h:h.replace('uint32_t surface_valid;', '''uint32_t pending,pending_category,pending_action;
    uint8_t source_seq,source_category,source_action;
''').replace('CE_API uint32_t ceadeus_gu_dispatch',
        'void ceadeus_resume(CeGu *);\nCE_API uint32_t ceadeus_gu_dispatch'))
    def gu(s):
        s=s.replace('        if(!g->surface_valid){g->failed=1;return 0;}\n','')
        s=s.replace('static uint32_t service(', '#include "ce_schedule.inc"\nstatic uint32_t service(')
        s=one(s,'    case CE_REQUEST_IMMEDIATE:', '    case CE_BUDGET_INIT:', '''    case CE_REQUEST_IMMEDIATE:
    case CE_REQUEST_CONTINUATION:
        return ce_schedule(g,op,a,b);
''')
        s=one(s,'        args[1]=0;args[2]=status', '    default:g->failed=1;', '''        return ce_schedule(g,op,0,status && (read8(g,record+0x1a8)&0x40)?5:4);
    }
''')
        return s
    edit('ceadeus_gu.c',gu)
    edit('ceadeus_shell16_native.h',lambda s:s.replace('!read8(object+0x15a1)', '!read8(object+0x13ad) || !read8(object+0x15a1)'))

    def scene(s):
        return s.replace('ce.demo.scene==50','(ce.demo.scene==50 || ce.demo.scene==62)').replace(
            'ce.demo.scene!=50','(ce.demo.scene!=50 && ce.demo.scene!=62)')
    def lifecycle(s):
        s=scene(s)
        s=s.replace('bool requested,bound,ready','bool break_effect;bool requested,bound,ready')
        s=s.replace('ce.gu.species=ce_is_goldbeard()?70u:20u;', '''ce.gu.species=ce_is_goldbeard()?70u:20u;
    ce.gu.track_vertical=1; /* 24779AC, +22A4 */''')
        return s
    edit('CeadeusRuntime.c', lifecycle)
    edit('ceadeus_intro_native.h',lambda h:scene(h).replace('ce.demo.scene=50;', 'ce.demo.scene=ce_is_goldbeard()?62:50;'))
    edit('ceadeus_music.h',scene)
    edit('ceadeus_actions.h',lambda s:s.replace('CE_AIM_SWEEP_YAW };','CE_AIM_SWEEP_YAW, CE_SCENE_TIMER, CE_SCENE_TILT, CE_TRACK_VERTICAL };'))
    edit('ceadeus_gu.h',lambda s:s.replace('    CeService source_service;', '    uint32_t track_vertical;float scene_time;\n    CeService source_service;'))
    def actions(s):
        s=s.replace('scene==50?ce_demo50_keys','(scene==50 || scene==62)?ce_demo50_keys')
        s=s.replace('    if(category==13 && (action==2', '''    if(category==13 && action==1) {
        /* 2480934: hold Area 3 until the scene manager admits 13/2. */
        if(!s->phase){
            s->phase=1;ENGINE(CE_SET_MODE,2,0,0,0,0);
            ENGINE(CE_PLAY,209,0,0,0,0);
            ENGINE(CE_DEMO_POSE,3,0,0,0,0);
        }
        return 1;
    }
    if(category==13 && action==3){
        /* 2481148. This scene is externally dispatched, never an AI pick. */
        if(!s->phase){
            s->phase=1;ENGINE(CE_SET_MODE,2,0,0,0,0);
            ENGINE(CE_PLAY,101,0,0,0,0);
            ENGINE(CE_DEMO_POSE,5,0,0,0,0);
        }else if(s->phase==1 && ENGINE(CE_SCENE_TIMER,215,0,0,0,0)){
            s->phase=2;ENGINE(CE_PLAY,207,0,0,0,110);
            ENGINE(CE_SCENE_TILT,0,0,0,-27.5f,0);
        }else if(s->phase==2){
            if(ENGINE(CE_SCENE_TIMER,125,0,0,0,0)){
                s->phase=3;ENGINE(CE_PLAY,44,0,0,0,0);
                ENGINE(CE_SCENE_TILT,0,0,0,-90.f,0);
            }
        }else if(s->phase==3 && ENGINE(CE_DONE,0,0,0,0,0)){
            s->phase=4;ENGINE(CE_PLAY,41,1,0,40,0);
        }
        return 1;
    }
    if(category==13 && (action==2''')
        return one(s,'                ENGINE(CE_REQUEST_IMMEDIATE,7,next_main','        return 1;', '''                ENGINE(CE_REQUEST_IMMEDIATE,7,ENGINE(CE_TRACK_VERTICAL,0,0,0,0,0)?next_main:next_alt,0,0,0);
        }
''')
    edit('ceadeus_actions.c',actions)
    def params(s):
        s=s.replace('    case CE_DEMO_POSE: {','''    case CE_TRACK_VERTICAL:return g->track_vertical;
    case CE_SCENE_TIMER:
        g->scene_time+=readf(g,g->actor+28)*.5f;
        if(g->scene_time<a)return 0;
        g->scene_time=0;return 1;
    case CE_SCENE_TILT:
        write32(g,read32(g,g->actor+0x1428)+0x50,(uint16_t)(int)(x*(65536.f/360.f)));return 1;
    case CE_DEMO_POSE: {
        g->scene_time=0;''')
        s=s.replace('positions[5][3]','positions[6][3]').replace('{-1655,-27000,-32}};', '{-1655,-27000,-32},{-4991,-20390,-3126}};')
        return s.replace('if(a>=5){g->failed', 'if(a>=6){g->failed')
    edit('ceadeus_gu.c',params)
    def fx(s):
        s=s.replace('static bool ce_attack_fx(unsigned code,unsigned bone,float y,float z) {',
            '#include "ce_roar.inc"\nstatic bool ce_attack_fx(unsigned code,unsigned bone,float y,float z) {')
        s=s.replace('        else if(node->joint_follow) {','''        else if(node->code==0 || node->code==1 || node->code==3)ce_update_roar(node);
        else if(node->joint_follow) {''')
        s=s.replace('    if(code==136 || code==137)ce_attack_audio4(position);','')
        return s.replace('    CeFollowFx *node=NULL;', '    if(code==136 || code==137)ce_attack_audio4(position);\n    CeFollowFx *node=NULL;')
    edit('ceadeus_attack_fx.h',fx)
    def events(s):
        s=s.replace('    if(a==CE_EVENT_FAMILY39 && (b==95', '''    if(a==CE_EVENT_FAMILY39 && (b==0 || b==1 || b==3))return ce_roar_effect(b);
    if(a==CE_EVENT_FAMILY39 && (b==95''')
        s=one(s,'        if(category==10 && action==247) {','            ce.progress_once|=2;', '''        if(category==10 && action==247 && !ce_is_goldbeard()) {
            /* vt+204 can run within a guest call. Defer the original one-shot
             * until the next real species tick with a valid native frame. */
            if(!(ce.progress_once&2))ce.break_effect=true;
''')
        s=s.replace('ce_visual_apply();ce_break_rewards_update();','''ce_visual_apply();
        if(!in_call && ce.break_effect){
            ce.break_effect=false;
            ce_roar_effect(183);
        }
        ce_break_rewards_update();''')
        return s
    edit('CeadeusRuntime.c', events)

    edit('ceadeus_attack_fx.h',lambda s:s.replace('bool snapshot,matrix_rotation,','bool roar,snapshot,matrix_rotation,').replace('else if(node->code==0 || node->code==1 || node->code==3)', 'else if(node->roar)'))
    # Let the existing wall model admission and the accepted event camera
    # consume their corresponding notifications. No synthetic wall opening.
    edit('ceadeus_wall_debris_native.h', lambda s:s.replace('v->playing=true;ce.wall_pending[area]&=(uint8_t)~bit;', '''v->playing=true;ce.wall_pending[area]&=(uint8_t)~bit;
            unsigned scene=ce_wall_desc[w].scene;
            if(scene<32)ce.scene_pending&=~(1u<<scene);'''))
    edit('ceadeus_visual.h',lambda s:s.replace('    if(goldbeard)ce_visual_lut_phase=2u;', '''    if(!goldbeard && area==2 && (ce.scene_pending&(1u<<9))){
        ce_visual_lut_phase_step(&ce_visual_lut_phase,area,category,sub);
        if(ce_visual_lut_phase==1)ce.scene_pending&=~(1u<<9);
    }
    else if(goldbeard)ce_visual_lut_phase=2u;'''))
    def admit(s):
        s=s.replace('if(ours && !ce.demo.playing && !ce.demo.waiting && !ce.demo.scene50_seen &&','''if(ours && !ce.demo.playing && !ce.demo.waiting && !ce.demo.scene50_seen &&
       (ce_is_goldbeard() || (ce.scene_pending&(1u<<10)) || (ce.scene_values&(1u<<10))) &&''')
        s=s.replace('ce.demo.scene50_seen=true;', '{ce.demo.scene50_seen=true;ce.scene_pending&=~(1u<<10);}')
        s=s.replace('if(!ce_demo_request((ce.demo.scene==50 || ce.demo.scene==62)?5:4))ce.gu.failed=1;',
            '''if(!ce_demo_request((ce.demo.scene==50 || ce.demo.scene==62)?5:4)){
            ce.demo.exit_pending=read8(ce.actor+0x73e0)==13 &&
                read8(ce.actor+0x73e1)==((ce.demo.scene==50 || ce.demo.scene==62)?2:0);
        }''')
        s=s.replace('    uint32_t camera=c->r[0],stack=', '''    if(ce.demo.exit_pending){ce.demo.exit_pending=false;ce_demo_release(true);}
    uint32_t camera=c->r[0],stack=''')
        return s.replace('ce.gu.failed=1;ce_demo_release(true);advance=false;', 'ce_demo_release(true);advance=false;')
    edit('ceadeus_intro_native.h',admit)
    edit('CeadeusRuntime.c',lambda s:s.replace('bool waiting,playing,','bool exit_pending,waiting,playing,').replace(
        'Keep scene9/10 requests pending until their stage actors are connected.', 'The material and camera consumers acknowledge 9/10 on admission.'))
