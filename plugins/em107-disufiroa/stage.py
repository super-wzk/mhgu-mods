"""Specialize the private stage converter without changing shared map tools."""
from prepare import repo
s=(repo/'tools/mhfz-stage-port/src/main.rs').read_text(encoding='utf8')
def cut(start,stop,value):
    global s
    i=s.index(start)
    s=s[:i]+value+s[s.index(stop,i):]
s=s.replace('-11250.0, 0.0, -11000.0','-8466.0, 0.0, -8479.0').replace('-8044.0, 0.0, -8600.0','-12000.0, 0.0, -10000.0')
# 914 chunk 13 holds bank 5036. It has no destructible pillar.
s=s.replace('if !nso.has_chunk_type(13) {','if nso_id == 914 || !nso.has_chunk_type(13) {')
s=s.replace('|_, nso| !nso.has_chunk_type(13)','|id, nso| id == 914 || !nso.has_chunk_type(13)')
cut('    // Area 0 (','    let sis_a01 =',"""
    // st359 spawn 8259C2C0 + 359*40. Keep the old XZ and snap to the GU floor.
    let ground=|x,z| -> Result<[f32;3]> { Ok(shift_pos([x,snap_ground_y(&st460.ground_hits,x,z,"camp")?,z],A00_SHIFT)) };
    let camp=ground(8466.,8479.)?;
    let camp_yaw=0xdb7f;
    // The only 0x01010000 pair in st359 seals the diagonal west passage.
    // Use the st460 walk-in cylinder placement on the playable side.
    let mut walls=st460.wall_hits.triangles.iter().filter(|t|t.attr==0x01010000);
    let a=walls.next().context("st359 exit")?;
    let b=walls.next().context("st359 exit pair")?;
    ensure!(walls.next().is_none() && a.normal[0]>0.9 && b.normal[0]>0.9,"st359 wall changed");
    let [p,q,_]=a.vertices;
    // At X=6824 the passage is bounded by Z=9067 and 9426 at waist
    // height. Both ends of the wall itself extend into solid scenery.
    let pos=|i:usize|(p[i]+q[i])*0.5+200.*a.normal[i];
    let gate=ground(pos(0),pos(2))?;
    eprintln!("st359 gate={gate:?}");
    let sis_a00=StageInfoSet{
        default_spawn:SiSpawn{pos:camp,pad:0,angle:camp_yaw},
        acts:vec![],
        area_moves:vec![SiAreaMove::new(1,gate,300.,800.)],
        area_appears:vec![SiAreaAppear::new(0xff,camp,camp_yaw),SiAreaAppear::new(1,camp,camp_yaw)],
        sun_shades:Vec::new(),
    };
    let entry_y=snap_ground_y(&st461.ground_hits,12000.,13000.,"arena entry")?;
    let boss_y=snap_ground_y(&st461.ground_hits,12000.,10000.,"arena boss")?;
    eprintln!("camp={camp:?} entry_y={entry_y} boss_y={boss_y}");
    let arena_entry_pos=shift_pos([12000.,entry_y,13000.],A01_SHIFT);
    let arena_yaw=0x8000;
""")
cut('    // 4. Decode','    // 5. Emit',"""
    let a00_overview_offset=(8500,8500);
    let a01_overview_offset=(0,0);
    eprintln!("camp bounds {:?}, arena bounds {:?}",camp_grid.world_bounds(),arena_grid.world_bounds());
    ensure!(camp_grid.contains_world(-1642.,756.) && arena_grid.contains_world(0.,3000.),"portal outside connected HITS");
""")
cut('    // 6. Resample','    let camp_map_tex',"""
    // Project actual traversable polygons into the carrier's HUD projections.
    let raster=|layers:&[(&PlayableGrid,(i32,i32))], center:(f32,f32), scale:f32| {
        let mut pixels=vec![0u8;256*256*4];
        for y in 0..256 {for x in 0..256 {
            let start=4*(y*256+x);
            if layers.iter().any(|(grid,(dx,dz))|grid.contains_world((x as f32-center.0)/scale-*dx as f32,(y as f32-center.1)/scale-*dz as f32)){
                pixels[start..start+4].copy_from_slice(&[188,211,216,203]);
            }
        }}
        pixels
    };
    let camp_rgba=raster(&[(&camp_grid,(0,0))],A00_DETAIL_CENTER_PX,A00_DETAIL_PX_PER_UNIT);
    let arena_rgba=raster(&[(&arena_grid,(0,0))],A01_DETAIL_CENTER_PX,A01_DETAIL_PX_PER_UNIT);
    let overview_rgba=raster(&[(&camp_grid,a00_overview_offset),(&arena_grid,a01_overview_offset)],OVERVIEW_CENTER_PX,OVERVIEW_PX_PER_UNIT);
""")
s=s.replace('st460','st359').replace('st461','st360').replace('Ancient Ruins','World’s End').replace(' + 6 intact pillars','')
# Keep st360's raw walls for the floor flood fill, camera and shell SBCs.
# Substitute only the actor wall group before rebuilding its spatial index.
marker='wall_sbc: sbc::build_sbc_groups(&wall_groups, &[WALL_STAGE])?,'
assert s.count(marker)==1
s=s.replace(marker,"""wall_sbc: if shift == A01_SHIFT {
                let mut actors = wall_tris.clone();
                trim_arena_walls(&mut actors)?;
                let mut groups = wall_groups.clone();
                groups[0].triangles = &actors;
                sbc::build_sbc_groups(&groups, &[WALL_STAGE])?
            } else {
                sbc::build_sbc_groups(&wall_groups, &[WALL_STAGE])?
            },""")
s+='\n'+(repo/'plugins/em107-disufiroa/arena_walls.rs').read_text(encoding='utf8')
# Stage geometry uses FZ world units and a translation only. GU 8EDED4
# consumes linear endpoints in those same units. Keep m02's existing filter
# type, alpha, density and unlit material branches.
from prepare import rows,root
from collections import defaultdict
fog=rows('test002-review/基础雾与屏幕色层')
assert [r['场景'] for r in fog]==['359','360']
# Both color rows in st360 have the same four directional keys. st359
# is fully transparent. Use a single native screen rectangle, not the
# m02 additive sky strip plus its lens flare.
screen=[]
for r in fog:
    cols=[int(r[f'颜色{i}'],16).to_bytes(4,'big') for i in range(8)]
    assert cols[:4]==[cols[0]]*4 and cols[4:]==[cols[4]]*4
    assert (int(r['上界']),int(r['下界']))==(0,448)
    sun=[float(q) for q in r['位置XYZ'].split()]
    screen.append('('+str(sun)+','+str([list(c[1:]+c[:1]) for c in cols])+')')
marker='a.data = retarget_fixed_ascii(a.data, &[("m02", &m_tag)])?;'
assert s.count(marker)==1
s=s.replace(marker,marker+"""
                // Only the regular daylight ColorFog properties in m02d-a00/01.
                let (object, start,end,rgb,source) = if area_idx==0 {
                    (58u32,0x17c0,0x17d0,0x17e0,[74u8,58,90])
                } else { (83u32,0x1910,0x1920,0x18f0,[26u8,10,42]) };
                let word=|i:usize| u32::from_le_bytes(a.data[i..i+4].try_into().unwrap());
                let strings=word(20) as usize;
                let prop=|i:usize| {
                    let p=strings+word(i+8) as usize;
                    a.data[p..].split(|b|*b==0).next().unwrap()
                };
                ensure!(prop(24+32*object as usize)==b"ColorFog","fog class");
                for (name,ptr) in [("mStart",start),("mEnd",end),("mColor",rgb)] {
                    ensure!((1..=6).any(|n|{
                        let i=24+32*(object as usize+n);
                        word(i+4)==object && word(i+28) as usize==ptr && prop(i)==name.as_bytes()
                    }),"fog property {name}");
                }
                let write_f32s=|data:&mut [u8],at:usize,values:&[f32]|{
                    for (i,v) in values.iter().enumerate(){data[at+i*4..at+i*4+4].copy_from_slice(&v.to_le_bytes());}
                };
                let (sun,colors):([f32;3],[[u8;4];8])=["""+','.join(screen)+"""][area_idx as usize];
                let top=if area_idx==0 {28} else {53};
                let main=top+15;
                ensure!(prop(24+32*top)==b"MhFilter_top" && prop(24+32*main)==b"MhFilter","screen passes");
                let address=|parent:usize,n:usize,name:&str|->Result<usize>{
                    let i=24+32*(parent+n);
                    ensure!(word(i+4)==parent as u32 && prop(i)==name.as_bytes(),"m72 layer {name}");
                    Ok(word(i+28) as usize)
                };
                let strip=address(top,1,"Draw")?;
                let draw=address(main,1,"Draw")?;
                let blend=address(main,2,"mBreandState")?;
                let flare=address(main,3,"mLensFlare")?;
                let pos=address(main,4,"mSunPos")?;
                let upper=address(main,5,"mTopPos")?;
                let lower=address(main,6,"mBottomPos")?;
                let mut keys=[0usize;8];
                for (i,key) in ["Top Front","Top Back","Top Near","Top Far","Btm Front","Btm Back","Btm Near","Btm Far"].iter().enumerate(){
                    keys[i]=address(main,7+i,key)?;
                }
                // 697F88 converts normalized 0..256 to the entire viewport.
                // C7A3CC state 1 is BSBlendBlendAlpha in AppShaderPackage.mfx.
                a.data[strip]=0;
                a.data[draw]=u8::from(colors.iter().any(|c|c[3]!=0));
                a.data[blend..blend+4].copy_from_slice(&1u32.to_le_bytes());
                a.data[flare]=0;
                write_f32s(&mut a.data,pos,&shift_pos(sun,if area_idx==0 {A00_SHIFT} else {A01_SHIFT}));
                a.data[upper..upper+2].copy_from_slice(&0u16.to_le_bytes());
                a.data[lower..lower+2].copy_from_slice(&256u16.to_le_bytes());
                for (at,color) in keys.into_iter().zip(colors){
                    write_f32s(&mut a.data,at,&color.map(|v|v as f32/255.));
                }
                write_f32s(&mut a.data,start,&[0.]);
                write_f32s(&mut a.data,end,&[40000.]);
                write_f32s(&mut a.data,rgb,&source.map(|v|v as f32/255.));
""")
# Only existing instances of NSO 566 with opcode 4. A zero alpha key
# hides the group, it does not delete the asset before the delayed event.
keys=defaultdict(list)
for r in rows('场景轨迹键'):
    if r['NSO']=='566' and r['类别'] in ('色彩','变换'):
        fields=['X或R','Y或G','Z或B']+(['A'] if r['类别']=='色彩' else [])
        keys[r['类别'],int(r['轨号'])].append((int(r['计时']),[float(r[k]) for k in fields]))
def sample(track,t):
    a,x=track[0]
    for b,y in track[1:]:
        if t<b:return [u+(v-u)*(t-a)/(b-a) for u,v in zip(x,y)]
        a,x=b,y
    return x
actions={(int(r['事件']),int(r['网格'])):(int(r['首个到达增量']),int(r['色轨']))
    for r in rows('test002-review/背景事件分组') if r['NSO']=='566' and r['色轨'] and r['实例']=='65535'}
base={int(r['网格']):int(r['初始色轨']) for r in rows('场景子物件') if r['NSO']=='566'}
meshes=sorted(m for m in base if (1,m) in actions)
assert meshes==[2,5,6,8,9,11,17,18,19,20,21,22]
catalog=[]
group_ids={}
# GU's additive pass cannot remove green and blue already written by the
# white disc. Transfer the halo's red ramp to the disc, retaining its own
# luminance dip. Both endpoints and the return clock come from st360.
halo=keys['色彩',actions[1,6][1]]
recovery=keys['色彩',actions[2,6][1]]
low=min(halo,key=lambda k:k[1][3])
peak=halo[-1]
assert (low[0],peak[0],peak[1],recovery[0][1])==(300,580,[255,0,50,255],peak[1])
white=[255]*3
red=peak[1][:3]
disc_color={1:[(low[0],white),(peak[0],red)],2:[(recovery[0][0],red),(recovery[-1][0],white)]}
def group(mesh,event,time):
    delay,track=actions.get((event,mesh),(0,base[mesh]))
    if mesh==5 and event==2:
        # During the death event 5 holds event 1's final luminance.
        track=actions[1,mesh][1]
        age=keys['色彩',track][-1][0]
    elif time<delay or (event==2 and (event,mesh) not in actions):
        return group(mesh,event-1,2400)
    else:
        age=time-delay
    tint=[round(x) for x in sample(keys['色彩',track],age)]
    if mesh==5 and event:
        curve=disc_color[event]
        rgb=sample(curve,max(time,curve[0][0]))
        tint[:3]=[round(x*y/255) for x,y in zip(tint,rgb)]
    if tint[3]==0:return None
    pos=[0.,0.,0.]
    if mesh==22 and event==1:
        pos=sample(keys['变换',5],age)
    return mesh,tint,pos

# PartsDisp has 512 bits, including static group zero. The disc and halo
# always appear together. Share one bit per pair and one per background
# sample. Reuse pairs only when both encoded vertex colors match exactly.
def register(layers,lunar):
    layers=[v for v in layers if v is not None]
    key=tuple((m,tuple((89*x+127)//255 for x in c[:3])+(c[3],)
               if lunar else tuple(c),tuple(pos)) for m,c,pos in layers)
    if key not in group_ids:
        gid=len(group_ids)+1
        group_ids[key]=gid
        catalog.extend((m,c,pos,gid) for m,c,pos in layers)
    return group_ids[key]

background=[m for m in meshes if m not in (5,6)]
schedules=[]
for ev,limit in [(0,0),(1,1620),(2,800)]:
    frames=[]
    # 81F77D80 advances by two. Keep the full awakening cadence and
    # half that cadence on the slower linear return, preserving both ends.
    step=4 if ev==2 else 2
    sky_times=set(range(0,min(600,limit)+1,20 if ev==1 else 30))
    sky_times.update(range(600,limit+1,30))
    sky_times.add(limit)
    for m in background:
        if (ev,m) in actions:
            delay,track=actions[ev,m]
            sky_times.update(delay+k for k,_ in keys['色彩',track] if delay+k<=limit)
    for time in sorted(sky_times|set(range(0,min(limit,600)+1,step))):
        if time in sky_times:
            sky_id=register([group(m,ev,time) for m in background],False)
        if time%step==0 and time<=600:
            moon_id=register([group(m,ev,time) for m in (5,6)],True)
        ids=[sky_id,moon_id]
        if not frames or frames[-1][1]!=ids:frames.append((time,ids))
    schedules.append(frames)
print('m72d dynamic groups',len(group_ids),'states',list(map(len,schedules)),'draws',len(catalog))
assert len(group_ids)<512
# The disc and halo have white vertex colors and share FMOD material 10.
# Carry its diffuse RGB into these two GU draws before the event modulation.
# The dynamic copies share GU materials with other objects in this atlas.
marker='            let tint_f = color_tint.map(|c| c as f32 / 255.0);'
assert s.count(marker)==1
s=s.replace(marker,marker.replace('let tint_f','let mut tint_f'))
marker='            let material_diffuse_rgba = if rw.color_source == 1 {'
assert s.count(marker)==1
s=s.replace(marker,"""            if matches!(lunar,5|6) {
                ensure!(mat_list==Some(&[10u32][..]) && rw.color_source==0,"st360 moon material");
                let diffuse = fmod_mats[10].diffuse_rgba();
                ensure!(diffuse==[0.7,0.7,0.7,1.0],"st360 lunar diffuse");
                tint_f=diffuse;
            }
"""+marker)
out=root/'target/assets'
out.mkdir(exist_ok=True,parents=True)
(out/'moon.rs').write_text(f'pub const COUNT:u16={len(group_ids)};pub type Groups=[u16;2];pub static STATES:[&[(u16,Groups)];3]=['+','.join('&'+str(x) for x in schedules)+'];')
s=s.replace('let mut tiered_groups: Vec<(u8, StageMeshGroup)>','let mut tiered_groups: Vec<(u8,u16, StageMeshGroup)>')
s=s.replace('let color_tint = nso','let lunar=if nso_id==566 && matches!(sub.mesh_index,'+'|'.join(map(str,meshes))+'){sub.mesh_index as u16}else{0}; let color_tint = if lunar!=0 {[255;4]}else{nso').replace('m.color_for_sub_in_slot(sub_idx, 1));','m.color_for_sub_in_slot(sub_idx, 1))};')
s=s.replace('tier,\n                    StageMeshGroup {','tier, lunar,\n                    StageMeshGroup {')
cut('    tiered_groups.sort_by_key','    let mut tex_paths',"""
    tiered_groups.sort_by_key(|(tier, _, _)| *tier);
    let mut groups=Vec::new();
    let palette:&[(u16,[u8;4],[f32;3],u16)]=&PALETTE;
    let mut sort_bytes=Vec::new();
    let mut rank=0x10u8;
    let mut found=std::collections::BTreeSet::new();
    for (_,layer,mesh) in tiered_groups {
        let sort=mesh.transparent.then_some(rank);
        if mesh.transparent {rank=rank.checked_add(1).context("sky sort overflow")?;}
        if layer==0 {
            sort_bytes.extend(std::iter::repeat_n(sort,mesh.strips.len()));
            groups.push(model::GroupedStageMesh{group_id:0,mesh});continue
        }
        found.insert(layer);
        for &(target,tint,pos,gid) in palette {
            if layer!=target{continue}
            sort_bytes.extend(std::iter::repeat_n(sort,mesh.strips.len()));
            let mut vertices=mesh.vertices.clone();
            for v in &mut vertices {
                v.position+=Vec3::from_array(pos);
                for (c,k) in v.color.iter_mut().zip(tint){
                    *c=((u32::from(*c)*u32::from(k)+127)/255) as u8;
                }
            }
            groups.push(model::GroupedStageMesh{group_id:gid,mesh:StageMeshGroup{
                vertices,strips:mesh.strips.clone(),transparent:mesh.transparent
            }});
        }
    }
    if area_idx==1 {ensure!(palette.iter().all(|v|found.contains(&v.0)),"missing active group in {found:?}");}
    eprintln!("area={area_idx} mesh groups={} event meshes={found:?}",groups.len());
""".replace('PALETTE',str(catalog)))
marker='    let mod_bytes = model::static_stage_colored(&groups, &mat_names)?;'
assert s.count(marker)==1
s=s.replace(marker,"""    let mut mod_bytes = model::static_stage_colored_grouped(&groups, &mat_names)?;
    // Mutually exclusive samples share the original layer's sort rank.
    // Otherwise the 8-bit transparent sort field saturates before the halo.
    if area_idx==1 {
        let table=u32::from_le_bytes(mod_bytes[48..52].try_into()?) as usize;
        ensure!(sort_bytes.len()==u16::from_le_bytes(mod_bytes[8..10].try_into()?) as usize,"stage sort count");
        for (i,sort) in sort_bytes.into_iter().enumerate() {
            if let Some(byte)=sort {mod_bytes[table+48*i+9]=byte;}
        }
    }""")
# NSO 566 shares atlas 1 between the moon and its glow. The atlas-wide
# cutout heuristic loses the disc's soft edge and selects GU's lit material.
# Use the two source blend pairs, keeping both passes in authored order.
marker='                    wrap_uv = wrap_uv || matches!(uv_anim, StageUvAnim::Scroll { .. });'
assert s.count(marker)==1
s=s.replace(marker,"""                    let (blend,unlit,two_sided) = match lunar {
                        5 | 6 => {
                            let pair = (rw.src_blend, rw.dest_blend, rw.blend_op);
                            ensure!(pair == (2, if lunar == 5 {3} else {1}, 0), "moon blend changed");
                            let pass = if lunar == 5 {StageBlendMode::AlphaBlend} else {StageBlendMode::Additive};
                            (pass,true,true)
                        }
                        _ => (blend,unlit,two_sided),
                    };
"""+marker)
(repo/'tools/disu-stage-port/src/main.rs').write_text(s,encoding='utf8')
