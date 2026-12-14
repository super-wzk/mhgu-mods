"""Adapt the pinned 002 ARM/C controller to one official HCM1 plugin."""
from pathlib import Path
import os,shutil,struct,re,hashlib
# WR04: CommonLarge (0x1734D44) private data slots (10 data slots + slots 0, 1, 264 = 13 private slots).
# Slot 5 (getDTI) stays SDK-owned; slots 79 (0x0CA22C) and 130 (0x06BF20 bx lr) use CL native directly.
methods={
    0x18:(0x0c9eb0,'init_hook'),0x1d8:(0x06d6ec,'spawn_hook'),
    0x204:(0x0afc04,'action_start_hook'),
    0x1f4:(0x06d6f4,'dispatch_hook'),0x1dc:(0x06d6f0,'species_hook'),
    0x210:(0x06bf28,'presentation_hook'),
    0x214:(0x06bf2c,'query_hook'),0x3dc:(0x075224,'runtime_reaction_finish_hook'),
    0x284:(0x06bff0,'runtime_reaction_species_hook'),0xc4:(0x53a1dc,'runtime_reaction_model_hook')}
shared={0x82ddc:'ai_hook',0x4201c:'runtime_fx_destroy_hook',0xafda4:'runtime_reaction_play_hook',
    0xc46c8:'runtime_target_hook',0x862cc:'runtime_target_command_hook',0x22350:'runtime_impact_camera_hook',
    0x149c0:'runtime_intro_consumer_hook',0x29b8e8:'runtime_intro_hunter_hook',0x4d74f8:'runtime_mss_command_hook',
    0x4a1c84:'shell_binding'}
# WR04: All 9 M06 EMC interpreter hooks retired by private dire_script_vm.h:
#   49224, 496F0, 50CE0, 82020, 8282C, 82F50, 87F6C, 8E144, B88F8.
mid={0xad984:'dire_frame_call',0x9a830:'dire_incoming_site',
     0x494188:'gun_base',0x494290:'gun_child'}
sites={0xc3d3d0:'engine_scene_prepare_hook',0x181f40:'engine_scene_hit_hook',
    0x18285c:'engine_wall_hit_hook',0xc25c48:'engine_wall_prepare_hook',
    0x1825dc:'engine_wall_predicate_hook',0xc28a98:'engine_wall_response_hook',
    0xa0d10:'runtime_reaction_timer_hook',0x99f98:'runtime_part_break_hook',
    0xbcb9c:'runtime_alert_hook',0x66601c:'runtime_intro_hud_hook',**mid}
def cut(s,a,b,r=''):
    i=s.index(a)
    return s[:i]+r+s[s.index(b,i+len(a)):]
def edit(s,a,b):
    assert a in s,a
    return s.replace(a,b)
def projectile_effects(s):
    """Keep private GU FX handles separate from opaque SDK attack IDs."""
    # The 3U g00 water triangles are converted to GU group {3,0,...}.
    # A restored water face must enter the surface branch even if GU
    # supplied it during the first (wall) pass. Keep 0x22 shoreline tests.
    s=edit(s,'unsigned custom=read32(hit+0x34),dynamic=read32(hit+0x18);',
        '''bool water_face=false;
            unsigned custom=read32(hit+0x34),dynamic=read32(hit+0x18);''')
    s=edit(s,'if(ok)*attributes=words[1];','''if(ok) {
                    *attributes=words[1];
                    water_face=area==1 && words[0]==0x40000000u && words[1]==4;
                }''')
    s=edit(s,'*category=type==2?1:2;', '*category=type==2 && !water_face?1:2;')

    # The only destroy callback is shared with water. Drop the borrow
    # before GU can recycle the address into a new impact or another shell.
    s=edit(s,'    unsigned parent=c->r[0];bool tracked=false;', '''    unsigned parent=c->r[0];bool tracked=false;
    if(parent && dm.actor)for(unsigned i=0;i<64;i++) {
        DireShell001Runtime *slot=runtime_shell001_objects+i;
        if(!slot->shell)continue;
        if(slot->family==54) {
            if(slot->meteor_scene.attached==parent)slot->meteor_scene.attached=UINT32_MAX;
            if(slot->meteor_scene.shadow==parent)slot->meteor_scene.shadow=UINT32_MAX;
        } else if(slot->family==5 && slot->projectile.effect==parent)
            slot->projectile.effect=UINT32_MAX;
    }''')
    # Use the existing 054 per-projectile ownership for breath too. Each
    # carrier already closes this handle on expiry, cancellation and delete.
    s=cut(s,'    unsigned parent=out?mh3u_fx_emit_owned(', '    if(host_log)host_log("[DireBreathFx]',
        '''    unsigned bank=resident.actor.update.sound_owner+3;
    unsigned parent;
    if(out) {
        unsigned ref=runtime_fx_owner(NULL,owner);
        parent=ref?runtime_fx_spawn(&placement,ref,(uint16_t)bank,selector):0;
    } else parent=runtime_fx_emit_world_owned(&placement,owner,(uint16_t)bank,selector);
    dire_fx_event(slot,"emit",selector,parent,0,0);
''')
    # Draw allocation can lag creation. Prime the same GU cache as the live
    # tick, including the two transforms that postMove consumes. Only GU
    # native parents from 53B500 are passed to these helpers.
    s=edit(s,'    if(parent && !runtime_fx_set_shell_flag(parent))return dmcap_false(__FILE__,__func__,__LINE__);',
        '''    dire_fx_event(slot,e->attached?"attach":"shadow",e->selector,parent,0,0);
    if(parent) {
        if(!runtime_fx_set_shell_flag(parent)) {
            runtime_fx_remove(parent);
            return false;
        }
        if(runtime_fx_live(parent)) {
            if(e->attached) {
                const DireEffectSelector *entry=runtime_effect_entry(e->bank,e->selector);
                float scale[3];
                for(unsigned i=0;i<3;i++)scale[i]=placement.scale[i]*entry->scale;
                runtime_fx_sync_components(parent,placement.point,placement.degrees,scale);
            } else runtime_fx_sync_position(parent,placement.point);
        }
    }''')
    s=edit(s,'unsigned selector=slot->projectile.flight.kind>=2?0x17:slot->meteor_scene.wet?5:1;',
        '''unsigned selector=slot->projectile.flight.kind>=2?
            (slot->meteor_scene.wet?0x117:0x17):(slot->meteor_scene.wet?5:1);
        dire_fx_draw(slot,selector,parent);''')
    s=edit(s,'        q->result[0]=parent?parent:UINT32_MAX;return true;', '''        if(runtime_fx_live(parent))runtime_fx_sync_position(parent,q->point);
        dire_fx_event(slot,"world",q->arg,parent,0,0);
        q->result[0]=parent?parent:UINT32_MAX;return true;''')
    s=edit(s,'    if(runtime_fx_live(s->effect)) {','''    if(runtime_fx_live(s->effect)) {
        dire_fx_draw(slot,16,s->effect);''')

    # A bounded trace links a real shell and selector to GU draw allocation,
    # the raw pass, the normalized hit, shore test and terminal release.
    s=edit(s,'static DireShell001Runtime runtime_shell001_objects[64];',
        '''static DireShell001Runtime runtime_shell001_objects[64];
static void dire_fx_event(DireShell001Runtime *,const char *,unsigned,unsigned,unsigned,unsigned);
static void dire_fx_draw(DireShell001Runtime *,unsigned,unsigned);
static unsigned dire_fx_seen[64];''')
    s=edit(s,'static bool runtime_shell_segment(const float previous[3],',
        r'''static void dire_fx_event(DireShell001Runtime *slot,const char *stage,unsigned selector,
        unsigned parent,unsigned detail,unsigned mask) {
    static unsigned count[5];
    if(!slot || !init_log || (slot->family!=54 && slot->family!=5))return;
    unsigned kind=slot->family==54?slot->meteor_launch.kind:slot->source.launch.kind;
    unsigned bucket=slot->family==5?4:kind;
    if(bucket>4 || count[bucket]>=72)return;
    count[bucket]++;
    unsigned draw=runtime_fx_live(parent)?read32(parent+0x150):0;
    init_log("[DireFx08] shell=%x seq=%u family=%u kind=%u %s sel=%u parent=%x draw=%x info=%x mask=%x\n",
        slot->shell,slot->source.launch.serial,slot->family,kind,stage,selector,parent,draw,detail,mask);
}
static void dire_fx_draw(DireShell001Runtime *slot,unsigned selector,unsigned parent) {
    unsigned *seen=dire_fx_seen+(slot-runtime_shell001_objects);
    if(*seen==selector || (!read32(parent+0x150) && !read32(parent+0x154)))return;
    *seen=selector;
    dire_fx_event(slot,"draw",selector,parent,read32(parent+0x154),0);
}
static bool runtime_shell_segment(DireShell001Runtime *slot,const float previous[3],''')
    s=edit(s,'runtime_shell_segment(a,b,area,','runtime_shell_segment(context,a,b,area,')
    s=edit(s,'runtime_shell_segment(f->previous,f->position,','runtime_shell_segment(slot,f->previous,f->position,')
    s=edit(s,'*category=type==2 && !water_face?1:2;}','''*category=type==2 && !water_face?1:2;
                dire_fx_event(slot,"hit",0,0,(type<<8)|*category,*attributes);
            }''')
    s=edit(s,'    if(ok && slot->family==5)ok=runtime_shell005_init(slot);',
        '''    dire_fx_seen[slot-runtime_shell001_objects]=0;
        if(ok && slot->family==5)ok=runtime_shell005_init(slot);''')
    s=edit(s,'        if(ok)ok=dire_arm(slot);','''        if(ok)ok=dire_arm(slot);
        dire_fx_event(slot,ok?"armed":"rejected",0,0,0,0);''')
    s=edit(s,'        runtime_capture_shell(slot,"destructor",true);',
        '''        dire_fx_event(slot,"release",0,0,slot->source.phase,0);
        runtime_capture_shell(slot,"destructor",true);''')
    s=edit(s,'                if(category==2 && !surface_found && (attributes&4) && !s->wet) {',
        '''                if(category==2)dire_fx_event(slot,"shore",0,0,surface_found,attributes);
                if(category==2 && !surface_found && (attributes&4) && !s->wet) {''')
    a=s.index('static bool runtime_shell054_query(void *context,')
    b=s.index('static bool runtime_shell054_effect(',a)
    s=s[:a]+edit(s[a:b],'    return true;', '''    if(mask==0x22)dire_fx_event(context,"shore",0,0,*found,mask);
    return true;''')+s[b:]
    return s


def dire_swim_pose(s):
    # Share the existing 9BD638 owner. The unmodified switch-axe handler
    # retains every non-Dire call, including its own quaternion substitution.
    anchor='typedef struct {uint32_t rva,hle;const char *name;GuestFn fn;} Hook;'
    s='#define water_sa_fx_world_pose_hook water_sa_fx_world_pose_fallback\n'+s
    return edit(s,anchor,r'''#undef water_sa_fx_world_pose_hook
extern unsigned water_rt_world_origin(unsigned,unsigned);
static void water_sa_fx_world_pose_hook(Cpu *c) {
    /* 32AA44: r5 is parent+50, stack[0] is a quaternion, stack[1]
     * is the position consumed by 9B62E0 for both initial matrices. */
    if(c->r[14]==MAIN+0x32ab50 && c->r[5]>=0x50) {
        unsigned origin=water_rt_world_origin(c->r[5]-0x50,c->r[0]);
        if(origin) {
            unsigned arg=c->r[13]+4,saved=u32(arg);
            put32(arg,origin);
            original(c,MAIN+0x9bd638);
            put32(arg,saved);
            return;
        }
    }
    water_sa_fx_world_pose_fallback(c);
}
'''+anchor)


def dire_world_pose(s):
    anchor='static bool runtime_fx_sync_position(unsigned parent,const float pos[3]) {'
    s=edit(s,anchor,r'''/* Only GU 40978 parents of the private world PEL. 329308 stores
 * a zero-based PEL index at +44. The IDs below are the original bank's
 * records for 1,3,5,16,23,39,279. Never interpret SDK attack IDs here. */
static unsigned dire_projectile_selector(unsigned parent) {
    if(!runtime_fx_resource || read32(parent)!=MAIN+0x1731578 ||
       read32(parent+0x34)!=runtime_fx_resource || read32(parent+0x40)!=2)return 0;
    switch(read32(parent+0x44)+1) {
    case 2:return 1; case 3:return 3; case 4:return 5; case 8:return 16;
    case 15:return 23; case 25:return 39; case 48:return 279;
    default:return 0;
    }
}
static bool dire_world_child(unsigned parent,unsigned child) {
    return child && read32(child)==MAIN+0x17317dc && read32(child+0x210)==parent;
}
unsigned dire_world_origin(unsigned parent,unsigned child) {
    if(!dm.actor || !dire_projectile_selector(parent) ||
       !dire_world_child(parent,child) || read32(parent+0x50)!=3)return 0;
    /* Redirect the constructor argument only. The descriptor's +40
     * remains a local offset used again by 31D92C. */
    static unsigned traced;
    unsigned sel=dire_projectile_selector(parent);
    unsigned bit=sel==1?1:sel==23?2:sel==3?4:sel==39?8:0;
    if(init_log && bit && !(traced&bit)) {
        traced|=bit;
        init_log("[DireFx09] ctor sel=%u p=%x child=%x localY=%x worldY=%x\n",
            sel,parent,child,read32(parent+0x94),read32(parent+0x134));
    }
    return parent+0x130;
}
'''+anchor)
    s=cut(s,'    /* parent+0x50 is sEffectAttachInfo','    memcpy((void*)(GB+parent+0x130)',r'''    /* 32A548 sets descriptor+20 to the identity quaternion. 3273F0
     * copies it to child+240. Neither is a translation. */
    bool projectile=dire_projectile_selector(parent)!=0;
    if(!projectile)memcpy((void*)(GB+parent+0x70),pos,12);
''')
    s=edit(s,'            memcpy((void*)(GB+draw+0x240),pos,12);',r'''            if(projectile) {
                if(!dire_world_child(parent,draw))continue;
                /* 9B5254 builds these from +40. 9C0020 supplies +120 to
                 * 9BEA1C; synchronize translations before the next emitter
                 * update without modifying the node's previous position. */
                if(!read32(draw+0x30)) {
                    memcpy((void*)(GB+draw+0xe0),pos,12);
                    memcpy((void*)(GB+draw+0x150),pos,12);
                }
            } else memcpy((void*)(GB+draw+0x240),pos,12);''')
    # Observe actual child/layer state after asynchronous allocation, not
    # just the parent from the submission. No native predicates are re-run.
    anchor='static bool runtime_fx_tick(void) {'
    s=edit(s,anchor,r'''typedef struct {unsigned parent,age;} DireLayerSample;
static DireLayerSample dire_samples[7][3];
static void dire_sample_layers(unsigned parent,unsigned selector) {
    unsigned bucket=selector==1?0:selector==23?1:selector==3?2:selector==39?3:selector==5?4:selector==22?5:selector==802?6:7;
    if(bucket==7 || !init_log || !parent || !dm.actor)return;
    DireLayerSample *sample=dire_samples[bucket];
    for(unsigned i=0;i<3;i++,sample++) {
        if(!sample->parent)sample->parent=parent;
        if(sample->parent!=parent)continue;
        if(sample->age>=24)return;
        unsigned age=++sample->age;
        if(age!=1 && age!=4 && age!=12 && age!=24 && !(age==2 && bucket>=5))return;
        unsigned child=read32(parent+0x150);
        if(!dire_world_child(parent,child)) {
            init_log("[DireFx09] sel=%u p=%x tick=%u waiting\n",selector,parent,age);
            return;
        }
        unsigned manager=read32(MAIN+0x2126504),camera=manager?read32(manager+0x54):0;
        unsigned view=camera?u8(camera+0x168):0;
        if(view>=8)view=0;
        unsigned mask=camera?read16(camera+0x16a)&255:0;
        unsigned layers=0,ready=0,particles=0,visible=0;
        /* Same GU linked list as 9BA5B0. A5B558 tests +B0 for
         * billboard, polyline and polygon layers after AECB48. */
        unsigned layer=read32(child+0x1f0);
        for(unsigned j=0;layer && j<(selector==802?12u:6u);j++,layer=read32(layer+12)) {
            if(read32(layer+8)!=child)break;
            unsigned vt=read32(layer),bit=1u<<j;
            layers|=bit;
            if(u8(layer+16)&2)ready|=bit;
            if((vt==MAIN+0x179017c || vt==MAIN+0x1790cf0 || vt==MAIN+0x1790aac ||
                vt==MAIN+0x17908fc || vt==MAIN+0x17907fc) && read32(layer+0xb0))particles|=bit;
            if(u8(layer+68)&mask)visible|=bit;
        }
        init_log("[DireFx09] sel=%u p=%x child=%x tick=%u groups=%x camera=%x alpha=%x layers=%x enabled=%x particles=%x cameraMatch=%x\n",
            selector,parent,child,age,read32(child+0x1c8),mask,read32(child+0x180+4*view),
            layers,ready,particles,visible);
        return;
    }
}
'''+anchor)
    s=edit(s,'        if(runtime_fx_bones[i]) {', '''        if(p->bank==3 && (p->effect_id==3 || p->effect_id==39 ||
           (runtime_intro_active() && (p->effect_id==22 || p->effect_id==802))))
            dire_sample_layers(p->handle,p->effect_id);
        if(runtime_fx_bones[i]) {''')
    s=edit(s,'    unsigned *seen=dire_fx_seen+', '''    dire_sample_layers(parent,selector);
    unsigned *seen=dire_fx_seen+''')
    s=edit(s,'    runtime_fx_closing=true;', '''    memset(dire_samples,0,sizeof dire_samples);
    runtime_fx_closing=true;''')
    return s


def prepare(source,output):
    swim=output/'swim/WaterSwim.c'
    s=swim.read_text('utf8')
    s=edit(s,'if(quest_is_m14() && s.spawn_y>TAINTED_SURFACE_Y) {','''if(quest_is_m14() && s.spawn_y>TAINTED_SURFACE_Y && five_water_allowed(a) &&
        !isfinite(tainted_ground(f32(a+0x40),s.spawn_y,f32(a+0x48)).land)) {''')
    s=edit(s,'static void tainted_shore_tick(uint32_t,float);','static bool tainted_exit_water(uint32_t);\nstatic void tainted_shore_tick(uint32_t,float);')
    old=(source/'swim/WaterSwim.c').read_text('utf8')
    coast=next(l for l in old.splitlines() if 'tainted_exit_water(a);' in l)
    coast=coast.replace('if(s.swimming','if(quest_is_m14() && !five_facility_camera_active() && !s.native_item && !s.native_carve && s.swimming').replace(')tainted_exit_water(a);',' && tainted_exit_water(a))return;')
    s=edit(s,'    if(begin_water_carve())return;','    if(begin_water_carve())return;\n'+coast)
    s=edit(s,'if(quest_is_m14())five_coast_begin(a);','if(quest_is_m14()){five_coast_begin(a);if(!s.swimming && eligible_group(u16(a+0x2506)))tainted_land_mode(a);}')
    swim.write_text(dire_swim_pose(s),'utf8')
    d=output/'dire_tree/dire-miralis/src'
    d.mkdir(parents=True,exist_ok=True)
    for f in (source/'dire_tree/dire-miralis/src').glob('*'):
        if f.suffix in ('.h','.c'):shutil.copyfile(f,d/f.name)
    shutil.copytree(source/'dire_tree/mh3u-runtime',output/'dire_tree/mh3u-runtime')
    im=Path(os.environ['GU_MAIN']).read_bytes()
    assert hashlib.sha256(im).hexdigest()=='24c208c395c65727b21b5fa91af8381396e70cf421b0fcfee0345d8743298110'
    table=['static struct {unsigned offset,rva;GuestFn fn;unsigned stub;} methods[]={']
    for offset,(rva,fn) in methods.items():
        assert struct.unpack_from('<I',im,0x1734d44+offset)[0]==rva, f'CL vtable +{offset:#x} != {rva:#x}'
        table.append(f'    {{{offset:#x},{rva:#x},{fn},0}},')
    table+=['};','static const struct {unsigned rva,first,second; GuestFn fn;unsigned mid;} sites[]={']
    for rva,fn in sites.items():
        a,b=struct.unpack_from('<II',im,rva)
        table.append(f'    {{{rva:#x},{a:#x},{b:#x},{fn},{int(rva in mid)}}},')
    (d/'dire_sites.inc').write_text('\n'.join(table+['};','']),'utf8')
    f=d/'DireMiralisHost.c'
    s=f.read_text('utf8')
    s=edit(s,'QUEST=11584,QUEST_G4=11584','QUEST=10011584,QUEST_G4=10011584')
    s=cut(s,'static bool target(uint32_t a) {','static bool source_bank(','''static unsigned bound_actor,dire_drop_stub,dire_free_stub,shell_drop_stub,shell_free_stub;
static unsigned shell_methods[2+90];
static bool dire_quest(void);
static void carve_points(unsigned);
static bool target(unsigned a) {
    return a && a==bound_actor && read16(a+0xb5f0)==0x50d && dire_quest();
}
static bool managed(unsigned a){return dm.source && a==dm.actor && a==bound_actor;}
''')
    s=edit(s,'manager,48,13,0,&arc','manager,48,0x50d,0,&arc')
    s=edit(s,'manager,13,0,0,&r))dm.requested','manager,0x50d,0,0,&r) && r)dm.requested')
    s=edit(s,'dm.bound=true;dm.source=source_bank(a);','if(!source_bank(a))goto pending;\n        dm.bound=true;dm.source=true;')
    s=edit(s,'forward_original(c,MAIN+0xd80844);','/* The private destructor thunk chains to the correct variant. */')
    s=edit(s,'if(!dm.blocked)invoke(0x7e084,dm.actor,0,0,0,&r);\n    dm.blocked=true;', '''/* Failure before activation must not publish a partially bound actor.
     * In battle the operation returns to its real owner at the next update. */
    if(!bootstrap.complete)dm.blocked=true;''')
    s=edit(s,'if(dm.blocked){c->r[0]=bootstrap.native_result;active_cpu=old;return;}','if(dm.blocked)goto rejected;')
    s=edit(s,'if(result==DIRE_PREPARE_PENDING)goto pending;', 'if(result==DIRE_PREPARE_PENDING || !bootstrap.spawn_received)goto pending;')
    s=edit(s,'bootstrap.pending=false;c->r[0]=bootstrap.native_result;', '''if(dm.blocked)goto rejected;
        bootstrap.pending=false;c->r[0]=bootstrap.native_result;''')
    s=edit(s,'pending:\n    put32(a+12', '''rejected:
    runtime_intro_release(false);runtime_fx_close();runtime_shell_close();
    invoke(0x7e084,a,0,0,0,&r);c->r[0]=0;active_cpu=old;return;
pending:
    put32(a+12''')
    s=cut(s,'static void script_request_hook(Cpu *c) {','static void presentation_hook(Cpu *c) {')
    s=s[:s.index('typedef struct {uint32_t rva,hle;')]
    s+='''static void shell_binding(Cpu *c);
static struct {unsigned rva;GuestFn fn,previous;} shared_sites[]={
'''+''.join(f'    {{{rva:#x},{fn},NULL}},\n' for rva,fn in shared.items())+'''};
#include "dire_runtime_entry.h"
#include "dire_bind.inc"
'''
    s=edit(s,'if(!target(a)){forward_original(c,MAIN+0xd8089c);return;}',"""if(a!=bound_actor){forward_original(c,MAIN+0x0c9eb0);return;}
    if(!target(a)){put32(a+12,(read32(a+12)&~7u)|1u);c->r[0]=0;return;}""")
    # WR04: Replace all remaining Fatalis (0xD8xxxx) fallbacks in DireMiralisHost.c with CommonLarge targets.
    s=edit(s,'forward_original(c,MAIN+0xd8089c);','forward_original(c,MAIN+0x0c9eb0);')
    s=edit(s,'if(!managed(c->r[0])){forward_original(c,MAIN+0xd808f0);return;}',
             'if(!managed(c->r[0])){forward_original(c,MAIN+0x06d6ec);return;}')
    s=cut(s,'static void motion_changed_hook(Cpu *c) {','static void action_start_hook(Cpu *c) {')
    s=edit(s,'if(!managed(c->r[0])){forward_original(c,MAIN+0xd80c84);return;}',
             'if(!managed(c->r[0])){forward_original(c,MAIN+0x0afc04);return;}')
    s=edit(s,'if(!managed(c->r[0])){forward_original(c,MAIN+0xd8d7ac);return;}',
             'if(!managed(c->r[0])){forward_original(c,MAIN+0x06d6f4);return;}')
    s=edit(s,'if(!managed(c->r[0])){forward_original(c,MAIN+0xd81a08);return;}',
             'if(!managed(c->r[0])){forward_original(c,MAIN+0x06d6f0);return;}')
    s=edit(s,'BYPASS(donor_frame_hook,0xd80eec)\n','')
    s=edit(s,'if(!managed(c->r[0])){forward_original(c,MAIN+0xd8d8f8);return;}',
             'if(!managed(c->r[0])){forward_original(c,MAIN+0x06bf28);return;}')
    s=edit(s,'if(!managed(c->r[0])){forward_original(c,MAIN+0xd817f0);return;}',
             'if(!managed(c->r[0])){forward_original(c,MAIN+0x06bf2c);return;}')
    s=edit(s,'BYPASS(species_hook,0xd81a08)\nBYPASS(frame_hook,0xd80eec)',
             'BYPASS(species_hook,0x06d6f0)\nBYPASS(frame_hook,0x06bf20)')
    s=edit(s,'BYPASS(presentation_hook,0xd8d8f8)','BYPASS(presentation_hook,0x06bf28)')
    # WR04: ai_hook (0x82DDC) never re-enters GU 0x82DDC for Dire Miralis once private EMC VM runs.
    s=edit(s,'    if(engine.interpreting && in_call){forward_original(c,MAIN+0x82ddc);return;}\n',
             '    if(engine.interpreting){c->r[0]=0;return;}\n')
    s=edit(s,'if(!source_bank(a))goto pending;',"""if(!read32(read32(a+0xf04)+0x64) || !read32(a+0x490))goto pending;
        if(!source_bank(a))goto rejected;""")
    s=edit(s,'if(!arc || !(read32(arc+80)&1) || (read32(arc+80)&16))goto pending;',"""if(arc && (read32(arc+80)&16))goto rejected;
        if(!arc || !(read32(arc+80)&1))goto pending;""")
    s=edit(s,'invoke(0x7e084,a,0,0,0,&r);c->r[0]=0;',"""if(init_log)init_log("[Dire] rejected bootstrap actor=%x bank=%x\\n",a,dm.bank);
    invoke(0x539de0,a,0,0,0,&r);c->r[0]=0;""")
    s=edit(s,'if(result==DIRE_PREPARE_PENDING || !bootstrap.spawn_received)goto pending;', 'if(result==DIRE_PREPARE_PENDING || (result==DIRE_PREPARE_READY && !bootstrap.spawn_received))goto pending;')
    f.write_text(s,'utf8')
    f=d/'dire_engine_owner.h'
    s=f.read_text('utf8').replace('if(h->failed || !h->actor','if(!h->actor')
    s=s.replace('((void)dmcap_false(__FILE__,__func__,__LINE__),h->failed=true);','')
    s=s.replace('if(!ok)\n    return ok;', 'return ok;')
    # Opcode zero is 25C59E4 -> 25BFE7C -> 25C001C, not 25B5588.
    s=cut(s,'/* Only the observed native ordinary EMC76154','static inline bool dire_engine_owner_script_request',
        '/* 25A53E8 kind0 releases F2. Only natural finish uses kind2. */\n')
    s=edit(s,"""    return dire_engine_owner_publish(h,
        dire_combat_owner_script(h->actor,false,category,action));""","""    unsigned disposition;
    bool ok=dire_combat_owner_request(h->actor,category,action,native_kind,&disposition);
    return dire_engine_owner_publish(h,ok);""")
    f.write_text(s,'utf8')
    f=d/'dire_intro.h'
    s=f.read_text('utf8')
    s=cut(s,'static void runtime_intro_area_hook(Cpu *c) {','static void runtime_intro_consumer_hook(Cpu *c) {')
    s=edit(s,'forward_original(c,MAIN+0x1de34);','/* ce_camera_event runs after the native camera update. */')
    s=edit(s,'forward_original(c,MAIN+0x1e954);','')
    s=edit(s,'if(!call(0x1635c,args,2,blend,1,&result))engine.failed=true;', 'if(!runtime_shell_call(NULL,0x1635c,args,2,blend,1,&result))return;')
    s=edit(s,'if(exit_action && f->category==13 && f->action==0 &&\n       !runtime_intro_request(1))engine.failed=true;', '''if(exit_action && f->category==13 && f->action==0)
        intro_successor_pending=!runtime_intro_request(1);''')
    # GU 20944/20958, shared with ceadeus_intro_native.h. Observe input
    # only after an accepted push, with a released edge before the first skip.
    s=edit(s,'bool applying,audio_playing;', 'bool applying,audio_playing,skip_armed;')
    s=edit(s,'runtime_intro.clock=runtime_intro.previous=0;', 'runtime_intro.skip_armed=false;\n                runtime_intro.clock=runtime_intro.previous=0;')
    s=edit(s,'        if(!runtime_intro_sample(runtime_intro.clock,&p))', '''        unsigned input=read32(MAIN+0x188c670),mask=0;
        bool skip=false;
        if(input &&
           invoke(0x65f9b4,0,0,0,0,&mask) && mask) {
            bool down=(read32(input+0x6ba4)&mask)!=0;
            skip=runtime_intro.skip_armed && down;
            if(!down)runtime_intro.skip_armed=true;
        }
        if(skip || !runtime_intro_sample(runtime_intro.clock,&p))''')
    # WR02-C: route de067 intro track 0x09E8 through official SDK BGM1 virtual sequence.
    s=edit(s,'unsigned level,record,action,event_frame,audio_stqr;',
             'unsigned level,record,action,event_frame,audio_stqr,audio_seq;')
    s=edit(s,'''static void runtime_intro_audio_start(void) {
    if(runtime_intro.audio_playing)return;
    unsigned mgr=read32(MAIN+0x1896f38),bgm=read32(MAIN+0x1896f5c);
    unsigned stqr=bgm?read32(bgm+6788):0;
    if(!mgr || !stqr)return;
    unsigned seq_args[]={stqr,0x9e8u},seq_ptr=0;
    if(!runtime_native(0xb6d72c,seq_args,2,&seq_ptr) || !seq_ptr)return;
    unsigned play_args[]={mgr,stqr,0x9e8u,0xffffffffu,0,0},res=0;
    if(runtime_native(0xbf1364,play_args,6,&res)) {
        runtime_intro.audio_playing=true;
        runtime_intro.audio_stqr=stqr;
    }
}
static void runtime_intro_audio_stop(bool immediate) {
    if(!runtime_intro.audio_playing)return;
    unsigned mgr=read32(MAIN+0x1896f38),bgm=read32(MAIN+0x1896f5c);
    unsigned stqr=bgm?read32(bgm+6788):0,res=0;
    if(mgr && stqr && stqr==runtime_intro.audio_stqr) {
        if(immediate) {
            unsigned stop_args[]={mgr,stqr,0x9e8u,0xffffffffu,0};
            runtime_native(0xbf178c,stop_args,5,&res);
        } else {
            unsigned fade_args[]={mgr,stqr,0x9e8u,0xffffffffu,500u,0};
            runtime_native(0xbf1af8,fade_args,6,&res);
        }
    }
    runtime_intro.audio_playing=false;
    runtime_intro.audio_stqr=0;
}''',
'''extern unsigned water_bgm_resolve_vseq(unsigned raw_id);
static void runtime_intro_audio_start(void) {
    if(runtime_intro.audio_playing)return;
    unsigned mgr=read32(MAIN+0x1896f38),bgm=read32(MAIN+0x1896f5c);
    unsigned stqr=bgm?read32(bgm+6788):0;
    if(!mgr || !stqr)return;
    unsigned seq=water_bgm_resolve_vseq(0x9e8u);
    if(!seq)return;
    unsigned seq_args[]={stqr,seq},seq_ptr=0;
    if(!runtime_native(0xb6d72c,seq_args,2,&seq_ptr) || !seq_ptr)return;
    unsigned play_args[]={mgr,stqr,seq,0xffffffffu,0,0},res=0;
    if(runtime_native(0xbf1364,play_args,6,&res)) {
        runtime_intro.audio_playing=true;
        runtime_intro.audio_stqr=stqr;
        runtime_intro.audio_seq=seq;
    }
}
static void runtime_intro_audio_stop(bool immediate) {
    if(!runtime_intro.audio_playing)return;
    unsigned mgr=read32(MAIN+0x1896f38),bgm=read32(MAIN+0x1896f5c);
    unsigned stqr=bgm?read32(bgm+6788):0,res=0;
    unsigned seq=runtime_intro.audio_seq;
    if(mgr && stqr && stqr==runtime_intro.audio_stqr && seq) {
        if(immediate) {
            unsigned stop_args[]={mgr,stqr,seq,0xffffffffu,0};
            runtime_native(0xbf178c,stop_args,5,&res);
        } else {
            unsigned fade_args[]={mgr,stqr,seq,0xffffffffu,500u,0};
            runtime_native(0xbf1af8,fade_args,6,&res);
        }
    }
    runtime_intro.audio_playing=false;
    runtime_intro.audio_stqr=0;
    runtime_intro.audio_seq=0;
}''')
    # Consume no camera input and write no other owner's stack after loss.
    s=edit(s,'if(ours && runtime_intro_owned()) {',
             'if(ours && runtime_intro_owned() && read32(stack+0x39c)==runtime_intro.level) {\n'
             '        if(!runtime_intro.audio_playing && runtime_intro.clock<15.f)runtime_intro_audio_start();')
    s=edit(s,'resident.actor.update.flow.action==0 &&\n           runtime_fx_poll() && runtime_shell001_poll()', 'resident.actor.update.flow.action==0')
    s='static bool intro_successor_pending;\n'+s.replace('engine.failed=true;runtime_intro_release(true);','runtime_intro_release(true);')
    f.write_text(s,'utf8')
    # 02595594 selects a different threshold for movie 692. The original
    # inventory sampled frame zero and marked the whole site blocked.
    f=d/'dire_presentation_hits.h'
    hits=edit(f.read_text('utf8'),
        '{52,0x25955ecu,1,{3u,22u,0u,0u,0u,0u},0.0f,{0.0f,0.0f,0.0f},0.0f,15,1}',
        '{52,0x25955ecu,1,{3u,22u,0u,0u,0u,0u},0.0f,{0.0f,0.0f,0.0f},0.0f,15,0}')
    f.write_text(hits,'utf8')
    f=d/'dire_runtime_entry.h'
    s=f.read_text('utf8').replace('../../water-combat/src/water_lbg_camera_shot.h','water_lbg_camera_shot.h')
    s=edit(s,'#include "dire_intro.h"', '''static bool runtime_shell_call(void *,unsigned,const unsigned *,unsigned,const float *,unsigned,unsigned *);
#include "dire_intro.h"''')
    s=cut(s,'static void runtime_incoming_ips_bridge(Cpu *c) {','static void runtime_part_break_hook(Cpu *c) {')
    s=cut(s,'static void runtime_bgm_table_hook(Cpu *c) {','static void runtime_feedback_step(void) {')
    s=cut(s,'    uint32_t (*allocate)(uint32_t)=NULL;', '    if(!runtime_scratch || !span', '''    if(!runtime_scratch)runtime_scratch=mhgu_guest_alloc(512+DIRE_REACTION_BYTES+16);
''')
    s=edit(s,'forward_original(c,MAIN+0x496f0);','''/* GU 496F0..496FC: the recompiler cannot dispatch inside
     * this four-instruction wrapper at 496F8. Resolve both loads, then
     * tail-enter its actual branch target with the original caller LR. */
    c->r[0]=read32(read32(MAIN+0x1838bb4));
    unsigned next=MAIN+0x3f8344;memcpy(c->pad,&next,4);''')
    s=edit(s,'runtime_death_native=true;', 'runtime_death_native=true;\n        dire_cancel_attacks();')
    s=edit(s,'    *handled=true;\n    unsigned script=', '    *handled=true;\n    if(u8(engine.native.actor+0x73e0)==11)carve_points(engine.native.actor);\n    unsigned script=')
    s=edit(s,'    memset(&runtime_intro,0,sizeof runtime_intro);','    intro_successor_pending=false;\n    memset(&runtime_intro,0,sizeof runtime_intro);')
    s=edit(s,'    if(runtime_intro_active() && resident.actor.update.flow.category!=13)', '''    if(intro_successor_pending) {
        DireBattleFlow *flow=&resident.actor.update.flow;
        intro_successor_pending=flow->category==13 && !flow->action && !runtime_intro_request(1);
    }
    if(runtime_intro_active() && resident.actor.update.flow.category!=13)''')
    s=cut(s,'/*48C388 owns','static bool runtime_shell001_poll(void) {')
    s=cut(s,'    unsigned public_root=read32(shells','static void runtime_shell001_init_hook(Cpu *c) {','''    return true; /* 48C5E8 supplies this root only for our live request. */
}
''')
    s=cut(s,'    /* Detach only our owner','    if(runtime_shell001_resource) {')
    s=edit(s,'forward_original(c,MAIN+0x43b488);','/* shell_delete calls GU once after releasing private state. */')
    s=edit(s,'    forward_original(c,MAIN+0x3fbed0);','    if(!slot){forward_original(c,MAIN+0x3fbed0);return;}')
    s=edit(s,'static bool runtime_shell_call(void *context,', '#include "dire_flight.inc"\nstatic bool runtime_shell_call(void *context,')
    # 3FB1A8 calls vt+40 (4A247C) and returns 0; GU 48C650 tests
    # exactly 1 before manager insertion. A rejected carrier cannot be swept.
    s=edit(s,'if(slot->meteor_scene.dead)return runtime_shell054_destroy(slot);',
        'if(slot->meteor_scene.dead)return false; /* init owns retirement */')
    s=edit(s,'        if(!ok)runtime_native(0x4a247c,&slot->shell,1,&result);','''        if(ok)ok=dire_arm(slot);
        if(!ok) {
            dire_cancel(slot);
            runtime_shell005_close(slot);
            runtime_shell054_close(slot);
            slot->source.phase=3;slot->source.live=0;
            runtime_native(0x4a247c,&slot->shell,1,&result);
        }''')
    s=edit(s,'    /* Native owner request retains', '''    if(slot->retired){c->r[0]=0;return;}
    /* Native owner request retains''')
    s=edit(s,'        /* virtual148 is cancellation', '''        if(slot->retired){c->r[0]=0;return;}
        /* virtual148 is cancellation''')
    s=edit(s,'    runtime_shell_contact=contact;\n    if(!ok)', '''    runtime_shell_contact=contact;
    if(ok && slot->source.live && slot->source.phase==1 &&
        (slot->family!=54 || slot->meteor_scene.phase==1) &&
        (slot->family!=5 || slot->projectile.phase==1))dire_sweep(slot);
    else dire_cancel(slot);
    if(!ok)''')
    s=edit(s,'runtime_shell001_find(c->r[0]) && !runtime_shell_contact','runtime_shell001_find(c->r[0])')
    s=edit(s,'        runtime_capture_shell(slot,"destructor",true);','        dire_cancel(slot);\n        runtime_capture_shell(slot,"destructor",true);')
    s=edit(s,'    runtime_shell_closing=true;', '    runtime_shell_closing=true;\n    dire_cancel_attacks();')
    s=edit(s,'bool hunter=u8(slot->shell+0x13ae)!=255;', 'bool hunter=dire_contact(slot)==2;')
    s=edit(s,'q->result[0]=u8(slot->shell+0x13ae);\n        q->result[1]=read32(slot->shell+0x1458);', '''q->result[0]=dire_contact(slot)==2?2:255;
        q->result[1]=read32(read32(MAIN+0x184d750)+0x54);''')
    s=edit(s,'life=span(owner,16)?','life=owner && owner==bound_actor && owner==dm.actor && !runtime_death_native && !runtime_shell_closing?')
    s=edit(s,'    bool ok=slot->family==3?',"""    if(!owner_valid) {
        runtime_shell_contact=contact;
        runtime_shell001_cancel_hook(c);
        c->r[0]=0;active_cpu=old;return;
    }
    bool ok=slot->family==3?""")
    s=edit(s,'    for(unsigned i=0;i<64;i++)if(runtime_shell001_objects[i].shell)return;',"""    bool outstanding=false;
    for(unsigned i=0;i<64;i++){
        DireShell001Runtime *slot=runtime_shell001_objects+i;
        if(!slot->shell)continue;
        outstanding=true;
        if(slot->source.live) {
            unsigned result;
            runtime_shell005_close(slot);runtime_shell054_close(slot);
            slot->source.live=0;
            runtime_native(0x4a247c,&slot->shell,1,&result);
        }
    }
    if(outstanding)return; /* release the root when the last carrier is destroyed */""")
    s=edit(s,'        /* virtual148 is cancellation','        dire_cancel(slot);\n        /* virtual148 is cancellation')
    s=edit(s,'    return dire_shell054_native_clear(slot->native,slot->shell);','    dire_cancel(slot);\n    return dire_shell054_native_clear(slot->native,slot->shell);')
    s=edit(s,'runtime_native(0x4a2360,args,1,&result);','true; /* sweep once after the final endpoints are known */')
    s=edit(s,'case DS054_HIT_LAST:\n        q->result[0]=dire_contact(slot)==2?2:255;\n        q->result[1]=read32(read32(MAIN+0x184d750)+0x54);return true;',"""case DS054_HIT_LAST: {
        unsigned registry=read32(MAIN+0x1885b58),hunter=0;
        if(dire_contact(slot)==2 && registry)invoke(0x276278,registry,0,0,0,&hunter);
        q->result[0]=hunter?2:255;q->result[1]=hunter;return true;
    }""")
    # All carrier exits use the same physical retirement. Source phase 3
    # alone does not imply that the GU scheduler has received the request.
    s=edit(s,'    if(!in_call)return call(rva,args,n,fp,nf,result);','''    if(rva==0x4a247c && n==1) {
        DireShell001Runtime *slot=runtime_shell001_find(args[0]);
        if(slot)return dire_retire(slot,result);
    }
    if(!in_call)return call(rva,args,n,fp,nf,result);''')
    s=edit(s,'#include "dire_flight.inc"', '''#include "dire_flight.inc"
static DireShell001Runtime *runtime_shell001_find(unsigned);
static bool dire_retire(DireShell001Runtime *slot,unsigned *result) {
    if(slot->retired){*result=0;return true;}
    dire_cancel(slot);
    if(!runtime_native(0x4a247c,&slot->shell,1,result))return false;
    slot->retired=true;
    return true;
}''')
    s=s.replace('runtime_native(0x4a247c,&slot->shell,1,&result)','dire_retire(slot,&result)')
    s=edit(s,'runtime_native(0x4a247c,args,1,&result);','dire_retire(slot,&result);')
    s=edit(s,'static void runtime_reaction_finish_hook(Cpu *c) {\n'
             '    if(!dire_reaction_native_event(&runtime_reaction.reaction,c->r[0],DIRE_REACTION_COMPLETE,0,&c->r[0]))\n'
             '        forward_original(c,MAIN+0xd81bb0);\n}',
             '''static void runtime_reaction_finish_hook(Cpu *c) {
    if(dire_reaction_native_event(&runtime_reaction.reaction,c->r[0],DIRE_REACTION_COMPLETE,0,&c->r[0]))return;
    /* WR04: Corpse/death stages must never fall through to 0x75224 (which would
     * request 0/0 idle on a corpse) or recurse into 0xCA10C/0xCA118 (which jump
     * back to slot 247). Non-reaction live/other actors forward to native 0x75224. */
    if(managed(c->r[0]) && (runtime_death_native || u8(c->r[0]+0x73e0)==11 || u8(c->r[0]+0x73e0)==12)) {
        c->r[0]=0;
        return;
    }
    forward_original(c,MAIN+0x75224);
}''')
    # WR04: Route dire_script_execution_step through our private 23-opcode EMC VM
    # (dire_script_vm.h), retiring all 9 M06 hooks (49224..B88F8).
    s=edit(s,'static bool runtime_think(void *context) {',
             '#include "dire_script_vm.h"\nstatic bool runtime_think(void *context) {')
    s=edit(s,'    bool ok=dire_script_execution_step(&runtime_execution,engine.motion.frame.dt,&result);',
        '''    *(uint8_t*)(GB+engine.native.actor+0x72f0)=resident.actor.tail.rethink;
    bool ok=dire_script_native_capture(&runtime_script_native);
    if(ok) {
        if(!runtime_script.state.cursor) {
            result=0;
        } else if(runtime_script.state.timer>0.0f) {
            runtime_script.state.timer=-fmaf(engine.motion.frame.dt,0.5f,-runtime_script.state.timer);
            result=0;
            ok=engine.native.write(engine.native.context,engine.native.actor+0x7300,
                &runtime_script.state.timer,4);
        } else {
            ok=dire_script_vm_run(&runtime_execution,&result);
        }
    }''')
    # Remove now-unused M06 hook bodies (kept runtime_script_scope, runtime_target_hook, runtime_target_command_hook).
    s=cut(s,'static void runtime_interpreter_hook(Cpu *c) {','static void runtime_target_hook(Cpu *c) {')
    s=cut(s,'static void runtime_water_query_hook(Cpu *c) {','static bool dire_runtime_register(void) {')
    # Before entering 13/0, resolve the two dependencies while GU can
    # still reject the spawn. Pending requests keep their real references.
    s=edit(s,'if((u8(runtime_shell001_resource+0x50)&0x11)!=1)', 'if((u8(runtime_shell001_resource+0x50)&0x51)!=1)')
    s=edit(s,'    unsigned root,args[]={native->actor,0},row;', '''    bool shell_ready=runtime_shell001_poll(),fx_ready=runtime_fx_poll();
    unsigned root_ref=runtime_shell001_resource,fx_ref=runtime_fx_resource;
    if((root_ref && (u8(root_ref+0x50)&0x50)) ||
       (fx_ref && ((u8(fx_ref+0x50)&0x50) ||
                   ((u8(fx_ref+0x50)&1) && read32(fx_ref)!=MAIN+0x175261c)))) {
        init_log("[Dire] rejected intro dependencies shell=%x fx=%x\\n",root_ref,fx_ref);
        return DIRE_PREPARE_REJECTED;
    }
    if(!shell_ready || !fx_ready)return DIRE_PREPARE_PENDING;
    unsigned root,args[]={native->actor,0},row;''')
    # 25A90B8/BC. F2/F3 suspend both counters, with separate expiry rules.
    s=cut(s,'        /*25A9030 ->25A8398','        if(!runtime_perception()',"""        if(!resident.actor.admission.field_f2 && !resident.actor.update.flow.pending) {
            if(resident.slope_timer>0)
                resident.slope_timer=fmaf(-engine.motion.frame.dt,.5f,resident.slope_timer);
            if(resident.slope_hold) {
                resident.slope_hold=0;
                if(!(resident.slope_timer>0))resident.slope_timer=.01f; /*25A838C*/
            }
            if(runtime_stagger_hold>0)runtime_stagger_hold--;
        }
""")
    # 8AB belongs to the encounter tail. GU consumes 36B at 7F250.
    s=edit(s,"""    if(ok)ok=runtime_native(0x7fda8,args,1,&result) &&
        runtime_native(0x7f0cc,args,1,&result);""","""    if(ok)ok=runtime_native(0x7fda8,args,1,&result);
    if(ok) {
        if(resident.suppress_reaction)*(uint8_t*)(GB+r+0x36b)=1;
        ok=runtime_native(0x7f0cc,args,1,&result);
        if(ok && !a->admission.field_f2 && !a->update.flow.pending && !u8(r+0x36b))
            resident.suppress_reaction=0;
    }""")
    # 25CBF94 and 25CC030 use 954 independently of 95A. Scope the
    # additional protection to the actual native contact transaction.
    s=edit(s,'    bool guard=runtime_stagger_hold>0;',"""    bool guard=runtime_stagger_hold>0;
    unsigned protection=engine.native.record+0x3a2;
    uint8_t prior=u8(protection);
    bool transition=resident.slope_timer>0;
    if(transition)*(uint8_t*)(GB+protection)=1;""")
    s=edit(s,'    runtime_incoming_active=false;\n    if(!ok)',"""    runtime_incoming_active=false;
    if(transition)*(uint8_t*)(GB+protection)=prior;
    if(!ok)""")
    s=edit(s,'+0x370)!=0 && !guard &&','+0x370)!=0 && !guard && !transition && !prior &&')
    # The intro starts motion 52 at 11, then resumes it at 310 and 481.
    # Only its first segment crosses 12. Retain native charge/stop ownership.
    s=edit(s,'        DireBattleCommand gate={.api=DM_PRESENTATION_FRAME,.fp={e->frame,0}};', '''
        float threshold=e->frame;
        if(e->site==0x25955ec && runtime_intro_active()) {
            if(!runtime_intro_owned() || runtime_intro.record!=5)return true;
            threshold=12.f; /* 025955B4, 1004B8C4 */
        }
        DireBattleCommand gate={.api=DM_PRESENTATION_FRAME,.fp={threshold,0}};''')
    s=edit(s,'static uint32_t runtime_fx_spawn(void *context,', '''static bool intro_shoulder(unsigned bank,unsigned selector) {
    return bank==3 && (selector==22 || selector==802) && runtime_intro_active();
}
static uint32_t runtime_fx_spawn(void *context,''')
    s=edit(s,'    unsigned post[]={engine.native.actor,runtime_fx_bank,2,entry->record_id,request,0};',
        '''    unsigned record=intro_shoulder(bank,selector)?(selector==22?68u:69u):entry->record_id;
    unsigned post[]={engine.native.actor,runtime_fx_bank,2,record,request,0};''')
    s=edit(s,'            b->effects[e->site==0x25955ec?0:1]=event.result;',r'''            b->effects[e->site==0x25955ec?0:1]=event.result;
            if(init_log && runtime_intro_active() && (e->site==0x25955ec || e->site==0x259563c))
                init_log("[DireFx13] clip=52 frame=%u sel=%u parent=%x segment=%u\n",
                    (unsigned)threshold,event.a[1],event.result,runtime_intro.record);''')
    # PEL 57 attaches the child to the actor. 9BEA1C resolves each
    # EFL node's joint through the actor, so do not overwrite it with root TRS.
    s=edit(s,'            runtime_fx_bones[i]=0x10000u;',
           '            runtime_fx_bones[i]=((q->a[0]==3 && q->a[1]==802) || intro_shoulder(q->a[0],q->a[1]))?0:0x10000u;')
    f.write_text(dire_world_pose(projectile_effects(s)),'utf8')
    f=d/'dire_shell001_lifecycle.h'
    s=edit(f.read_text('utf8'),'    unsigned family;', '    unsigned family;bool attack_active,retired;')
    s=edit(s,'!h->read(n->context,h->shell+0x1c,&dt,4) ||\n       !h->read(n->context,h->shell+0x13ad,&active,1))return dmcap_false(__FILE__,__func__,__LINE__);','!h->read(n->context,h->shell+0x1c,&dt,4))return dmcap_false(__FILE__,__func__,__LINE__);\n    active=h->attack_active;')
    s=re.sub(r' &&\s+n->call\(n->context,0x4a2360,args,1,NULL,0,&result\)','',s)
    s=cut(s,'        /* Real4A2360','        return dire_shell001_runtime_sync(h);','        /* SDK sweep consumes these endpoints in the enclosing update. */\n')
    f.write_text(s,'utf8')
    f=d/'dire_shell001_native.h'
    s=edit(f.read_text('utf8'),'    unsigned family=231;', '''    if(!request){*object=0;return true;} /* no carrier allocated */
    unsigned family=231;''')
    f.write_text(s,'utf8')
    f=d/'dire_action_admission.h'
    s=edit(f.read_text('utf8'),'q->result=0; /* source is void; service success is NOT acceptance */','q->result=disposition==DIRE_ADMISSION_ACCEPTED; /* internal acknowledgement */')
    f.write_text(s,'utf8')
    f=d/'dire_battle_flow.h'
    f.write_text(edit(f.read_text('utf8'),'if(kind==5)s->script_handoff=1;', 'if(kind==5 && r)s->script_handoff=1;'),'utf8')
    f=d/'dire_battle_actions.h'
    classify="""static inline bool dire_emc_action(unsigned group,unsigned slot) {
    switch(group){
    case 0:return slot<=2 || slot==4 || slot==5 || slot==255;
    case 1:return slot<=2;
    case 2:return slot<=7 || (slot>=12 && slot<=31 && slot!=20);
    case 5:return slot<=3;
    case 7:return slot<2 || (slot>=4 && slot<=14) || (slot>=16 && slot<=28) || slot==30 || slot==33;
    default:return false;
    }
}
"""
    s=edit(f.read_text('utf8'),'static inline bool dire_battle_step(',classify+'static inline bool dire_battle_step(')
    s=edit(s,'    if(category==0 && (action==0', """    if((category==0 || category==1 || category==2 || category==5 || category==7) &&
        !dire_emc_action(category,action))return true;
    if(category==0 && (action==2 || action==5))return dire_battle_idle(s,action==5?4u:0u,h);
    if(category==0 && (action==0""")
    f.write_text(s,'utf8')
