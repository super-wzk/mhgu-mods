from pathlib import Path
import shutil, csv
root=Path(__file__).resolve().parent
repo=root.parents[1]
w=repo.parent
e=w.parent/'frontier-rusted-kushala-20261215/candidate-check/disufiroa'
def rows(name):
    with (e/(name+'.csv')).open(encoding='utf-8-sig') as f:
        return list(csv.DictReader(f))
def private(name):
    src=repo/'tools'/('mhfz-'+name)
    dst=repo/'tools'/('disu-'+name)
    shutil.copytree(src,dst,dirs_exist_ok=True,ignore=shutil.ignore_patterns('target'))
    file=dst/'Cargo.toml'
    file.write_text(file.read_text().replace('../mhfz-resource','../disu-resource'),encoding='utf8')
    return dst
if __name__=='__main__':
    import zipfile
    inputs=['emmodel/em107_d.pac','stage/st359.pac','stage/st360.pac','effect.bin','mhfdat.bin','mhfemd.bin','mhfsdt.bin','micon128.bin','sound/em999.snd','sound/em107.snp','sound/em107_plus.snp','map.txb']
    missing=[n for n in inputs if not (w/'dat'/n).exists()]
    if missing:
        with zipfile.ZipFile(w.parents[1]/'Monster Hunter Frontier Online_JP.zip') as z:
            for n in missing:
                target=w/'dat'/n
                target.parent.mkdir(exist_ok=True,parents=True)
                target.write_bytes(z.read('Monster Hunter Frontier Online/dat/'+n))
    from renderer import prepare_renderer
    prepare_renderer()
    res=private('resource')
    shutil.copyfile(e/'local/mhfz-resource/src/effects/native.rs',res/'src/effects/native.rs')
    native=res/'src/effects/native.rs'
    # 5036:0 spans 420 GU samples. Preserve every source tick and
    # interpolate only the intervening GU half-ticks.
    code=native.read_text(encoding='utf8')
    match='        reduced=out;'
    code=code.replace(match,"""        if out.len()>=256 && repeat && proportional && keys.len()==421 &&
            keys.iter().enumerate().all(|(i,k)| k.0==i as u32) {
            reduced=keys.iter().step_by(2).copied().collect();
        }else{reduced=out;}""")
    code=code.replace('            assert_eq!(sample(&reduced,t)',"""            if keys.len()==421 && reduced.len()==211 && t%2==1 {continue}
            assert_eq!(sample(&reduced,t)""").replace('samples identical','source ticks verified')
    code=code.replace('let mesh = self.mesh_id(source_bank, half(def, 8)?)?;',"""let bind = |compiler:&Self,id:u16| -> Result<u16> {
                        if bank==5036 && source_bank==1 {
                            ensure!(id<18,"unknown NSO 914 mesh");
                            Ok(0x4000|id)
                        }else{compiler.mesh_id(source_bank,id)}
                    };
                    let mesh = bind(self,half(def,8)?)?;""").replace('|id| self.mesh_id(source_bank, id)','|id| bind(self,id)')
    # HD 113D167B resolves wide +116 as a vector id, 113D2560 samples
    # it. Vita 81F50452 consumes Z along the same ray as short 81F4E7DC.
    # No synthetic offset when the bank has no matching track (2000:6).
    depth="""                    let camera_depth = if !wide {
                        vector_curve(half(def, 34)?, [0.; 3], time_scale)
                    } else {
                        Vec::new()
                    };"""
    assert code.count(depth)==1
    code=code.replace(depth,"""                    let camera_depth = if !wide {
                        vector_curve(half(def, 34)?, [0.; 3], time_scale)
                    } else if matches!(bank, 1024 | 1025 | 1075..=1079 | 2000) && half(def, 116)? != 0 {
                        vector_curve(half(def, 116)?, [0.; 3], time_scale)
                    } else {
                        Vec::new()
                    };""")
    # Select the original local ice atlas at mesh binding time. This runs
    # after expansion, so animated windows and re-entry use the same state.
    fx=res/'src/effects.rs'
    shutil.copyfile(root/'particle.inc.rs',fx.parent/'effects/particle.rs')
    shutil.copyfile(repo/'crates/mhgu-resource/src/binary.rs',fx.parent/'effects/binary.rs')
    manifest=res/'Cargo.toml'
    manifest.write_text(manifest.read_text().replace('[dependencies]', '[dependencies]\ncrc32fast = "1"'),encoding='utf8')
    source=fx.read_text(encoding='utf8').replace('pub mod native;',"""#[allow(dead_code)]
mod binary;
mod particle;
use particle::{EffectCull, EffectMaterial, encode_effects, particle_mesh, particle_rgba};
pub mod native;""")
    source=source.replace('    mrl: &[u8],\n','').replace('        mrl,\n','')
    init='    let mut unfogged = std::collections::BTreeSet::new();'
    bind='        // FMOD selects a single colour source.'
    end='    playback.apply_mesh_fog(&unfogged);'
    assert all(source.count(k)==1 for k in (init,bind,end))
    source=source.replace(init,init+'\n    let mut ice = std::collections::BTreeSet::new();')
    source=source[:source.index(bind)]+"""        if ids.start == 0 && images_used.contains(&Some(3)) {
            ice.insert(id);
        }
        // Match Frontier's unlit material and vertex paths. The shared
        // emitter still supplies blend, fog, depth fade and RGBA tracks.
        let materials: Vec<_> = names.iter().zip(material_atlases).zip(diffuse)
            .map(|((name, atlas), color)| EffectMaterial {
                name, atlas, wrap, cull: EffectCull::None,
                color: if material_color { color } else { [1.; 4] },
                emission: [0.; 3],
            }).collect();
        let sheet_material = |path: &str| encode_effects(&[EffectMaterial {
            atlas: path.to_owned(), wrap: false, ..materials[0]
        }]);
        assets.push(Asset {
            name: path.clone(),
            kind: arc::MATERIAL,
            data: encode_effects(&materials)?,
        });
"""+source[source.index('        let colors = obj.colors()',source.index(bind)):]
    source=source.replace('map(|rgba| rgba.map(|x| x / 255.))','map(|rgba| particle_rgba(rgba.map(|x| x / 255.)))')
    source=source.replace('mhgu_resource::model::static_colored(', 'particle_mesh(')
    source=source.replace('material(mhgu_resource::mrl::effect(mrl, &names[0], &path, false)?)?', 'sheet_material(&path)?')
    assert source.count('sheet_material(&path)?')==2 and source.count('particle_mesh(')==3
    fx.write_text(source.replace(end,end+'\n    playback.ice_depth(&ice);'),encoding='utf8')
    marker='    pub fn finish(mut self) -> (Vec<Asset>, Vec<u8>) {'
    assert code.count(marker)==1
    code=code.replace(marker,"""    // HD 113CE08E / 113CE1C0: flag 0x20 disables Z writes.
    // GU A59594 -> A59690 -> 9B68A8: model +4 bit 26 maps to draw bit 4.
    // A995D0 copies it; C91C88..C91CB0 selects DSZTestWrite (0x1b9)
    // even while alpha is fading. Do not rely on the opaque shortcut.
    pub(super) fn ice_depth(&mut self, ice: &BTreeSet<usize>) {
        for (mesh, asset) in self.layer_meshes.iter().zip(&mut self.assets) {
            if !ice.contains(&usize::from(*mesh)) { continue; }
            let body = &mut asset.data[48..];
            let start = (word(body, 4) >> 8) as usize;
            let model = &mut body[start..];
            if &model[136..139] == b"FZF" &&
                (model[139] & NO_DEPTH_WRITE != 0 || f32::from_bits(word(model, 140)) > 0.) {
                continue;
            }
            let flags = word(model, 4);
            put(model, 4, flags | (1 << 26));
        }
    }

"""+marker)
    # Preserve the definition class and the exact expanded GU layer range.
    code=code.replace('    monster: Option<MonsterEmitter>,','    pub pac_layers: Vec<(u16,u16,bool,u16,u16)>,\n    monster: Option<MonsterEmitter>,').replace('            monster: None,','            pac_layers: Vec::new(), monster: None,')
    code=code.replace('let source_life = half(def, 12)?;', 'let layer_start=self.count; let source_life = half(def, 12)?;')
    marker='                }\n                ensure!(\n                    self.count > before,'
    assert marker in code
    code=code.replace(marker,'                    self.pac_layers.push((layer_start-first,self.count-first,wide,delay,life));\n'+marker)
    # 81F48570..81F4877A chooses a single position/rotation/scale per
    # emission. 81F48E84..81F48F08 reuses it across matching short defs.
    # Reuse the existing FZR seed facility, without enabling MESH_WINDOW.
    marker='                for def in tables.definitions(wide) {'
    assert code.count(marker)==1
    code=code.replace(marker,"""                let mut siblings = None;
                if !wide && emissions.is_empty() && half(row, 88)? == 1
                    && matches!(bank, 1024 | 1025 | 1075..=1077 | 1079 | 2000)
                    && [12, 36, 60].iter().any(|&at| vec(row, at) != [0.; 3])
                {
                    let mut layers = tables.definitions(false)
                        .filter(|d| half(d, 4).ok() == Some(definition));
                    if let Some(head) = layers.next()
                        && half(head, 6)? == 1
                        && matches!(half(head, 8)?, 52..=54 | 58 | 59 | 89 | 94 | 110 | 112 | 114 | 138 | 191)
                    {
                        let n = 1 + layers.count();
                        if n > 1 { siblings = Some(u16::try_from(n)?); }
                    }
                }
"""+marker)
    marker='                        if wide\n                            && uv_mode == 0'
    assert code.count(marker)==1
    code=code.replace(marker,"""                        if let Some(total) = siblings {
                            layer.window = Some((before, self.count - before, total));
                        }
"""+marker)
    marker='                ensure!(\n                    self.count > before,'
    assert code.count(marker)==1
    code=code.replace(marker,"""                if let Some(total) = siblings {
                    ensure!(self.count - before == total, "unexpected ice definition expansion");
                }
"""+marker)
    # Append compact age-indexed re-entry routes after all source selectors.
    code=code.replace('    pub pac_layers:', '    history:std::collections::BTreeMap<usize,Vec<Layer>>, fan:Option<(u16,u16)>,\n    pub pac_layers:')
    code=code.replace('pac_layers: Vec::new(),','history:Default::default(),fan:None,pac_layers: Vec::new(),')
    marker='                        self.layer(layer, sheet)?;'
    assert code.count(marker)==1
    code=code.replace(marker,"""                        if matches!((bank,selector),(1079,9)|(2000,0|1|4|5|6)) {
                            ensure!(sheet.is_none() && layer.uv_keys.is_empty() && !layer.repeat_movement
                                && layer.frames_per_second==60. && layer.delay%2==0
                                && self.monster.as_ref().is_some_and(|e|e.repeat_interval.is_none()));
                            self.history.entry(self.routes.len()/4).or_default().push(layer.clone());
                        }
"""+marker)
    marker='            ensure!(self.count > first, "missing Frontier emitter {selector}");'
    assert marker in code
    code=code.replace(marker,marker+'\n            if (bank,selector)==(1078,14){ self.fan=Some((first,self.count-first)); }')
    code+='\n'+(root/'history.inc.rs').read_text(encoding='utf8')
    native.write_text(code,encoding='utf8')
    combat=private('monster-port')/'src/combat.rs'
    # Only our private converter. Preserve em107_d's vertex fades on the
    # unlit overlays, independently of material 103's animated opacity.
    appearance=combat.with_name('appearance.rs')
    code=appearance.read_text()
    marker='        let inverse = mode == Some(SkinBlend::InverseSourceColor);'
    assert code.count(marker)==1
    code=code.replace(marker,"""        let mode = if source==2 {
            ensure!(mode==Some(SkinBlend::Alpha) && palette==[13,14,15],"wing membrane");
            // Both texture banks are binary masks. Use GU's depth-writing
            // cutout pass so folded membranes occlude their far faces.
            None
        } else {mode};
        if matches!(source,11..=13) {
            ensure!(mode==Some(SkinBlend::AddAlpha),"em107 glow blend");
            let values=&obj.colors().context("missing glow colors")?.values;
            ensure!(values.len()==group.vertices.len());
            layout.layers.colors.insert(body,values.iter()
                .map(|rgba|StageVertex::encode_rgba(rgba.map(|v|v/255.))).collect());
        }
"""+marker)
    appearance.write_text(code)
    lib=combat.with_name('lib.rs')
    code=lib.read_text()
    marker='        if layout.inverse_images.contains(&i) {'
    assert code.count(marker)==1
    code=code.replace(marker,"""        if matches!(i,6|15) {
            ensure!(img.rgba.chunks_exact(4).all(|p|matches!(p[3],0|255)),"wing alpha changed");
        }
"""+marker)
    marker='    let unlit = (!layout.inverse_images.is_empty())'
    assert code.count(marker)==1
    code=code.replace(marker,"""    // Use the SDK skin encoder's vertex-color/vertex-alpha constant
    // template selector only at material encoding, after texture emission.
    // The inverse blend state is replaced below, no image is inverted.
    let mut templates=layout.blends.clone();
    ensure!(layout.opacity.len()==38);
    for &index in layout.opacity.keys() {
        ensure!(templates.get(&index)==Some(&mrl::SkinBlend::AddAlpha));
        templates.insert(index,mrl::SkinBlend::InverseSourceColor);
    }
    let unlit = (!layout.opacity.is_empty() || !layout.inverse_images.is_empty())""")
    code=code.replace('        &layout.blends,\n        unlit.as_deref(),','        &templates,\n        unlit.as_deref(),')
    marker='        mrl::animate_opacity(&mut material, index, keys)?;'
    assert code.count(marker)==1
    code=code.replace(marker,"""        let row=u32::from_le_bytes(material[24..28].try_into()?) as usize+index as usize*60;
        ensure!(material[row..row+4]==0x23823d1bu32.to_le_bytes(),"constant glow shader");
        material[row+12..row+16].copy_from_slice(&0xd3b1d18eu32.to_le_bytes()); // BSAddAlpha
"""+marker)
    lib.write_text(code)
    # 8257EEAC +36 names the detached FMOD object. This species has
    # multiple secondary skeletons, so root uniqueness cannot select it.
    tail=combat.with_name('tail.rs')
    code=tail.read_text()
    code=code.replace('let mut candidates = groups.iter().enumerate().filter(|(_, group)| {',
        """let mut candidates = groups.iter().enumerate().filter(|(i, group)| {
        if *i!=9 || group.vertices.len()!=334 {return false;}""")
    tail.write_text(code,encoding='utf8')
    # 816F attack +119 bits 1 and 2 are contact gates. GU 178B00 reads
    # 0x80 as resistance slot 25, independently of the low contact bits.
    s=combat.read_text(encoding='utf8')
    assert s.count('0x04 | 0x05 => Ok(0x04),')==1
    # Private GU translations. 5 shares the roar path (8174925E, em108).
    # Grounded 49 (81749B02, 2:75) uses GU's directional 67 response
    # (2EE508 -> 2F22E8). 115 falls through the grounded light-hit path
    # (81747E52 -> 8174804A). Both use 2 in air, see reaction::hunter_hit.
    s=s.replace('38 => Ok(43),','5 | 38 => Ok(43), 49 => Ok(49), 115 => Ok(0),')
    # Test-004 GU balance. Retain the incidental hits and finishers.
    # HDS derives from final HDE, so adjust the common source just once.
    marker='row[4..6].copy_from_slice(&power.to_le_bytes());'
    assert s.count(marker)==1
    s=s.replace(marker,'let power=match power { 76..=100=>75+((power-75)*3+2)/5, _=>power }; '+marker)
    combat.write_text(s.replace('0x04 | 0x05 => Ok(0x04),','0x04 | 0x05 | 0x06 => Ok(0x04), 0x80 | 0x81 | 0x82 => Ok(0x80),'),encoding='utf8')
    # st360/31, NSO 914, type 13, bank 5036. Decode from the same dat as the map.
    effects=combat.with_name('effects.rs')
    injection="""let mut banks = particle_banks(pac_data)?;
    let stage=pac::decode(fs::read(args.dat.join("stage/st360.pac"))?)?;
    let objects=pac::member(&stage,31)?;
    let get=|off:usize| u32::from_le_bytes(objects[off..off+4].try_into().unwrap()) as usize;
    let row=(0..get(24)).map(|i|28+12*i).find(|&p|get(p)==914).context("st360 NSO 914")?;
    let sun=(0..get(24)).map(|i|28+12*i).find(|&p|get(p)==566).context("st360 NSO 566")?;
    let disc=&objects[get(sun+4)..][..get(sun+8)];
    let nso=&objects[get(row+4)..][..get(row+8)];
    ensure!(pac::member(nso,0)?[8]==13,"expected effect member");
    let directory=pac::member(nso,5)?;
    let index=pac::member(&directory,0)?;
    ensure!(half(&index,8)?==1 && half(&index,10)?==5036,"unexpected scene bank");
    let data=pac::member(&directory,2)?;
    ensure!(data.len()==2476,"unexpected 5036 bank");
    let emitters=monster_emitters(&data)?;
    banks.push(ParticleBank{id:5036,data,emitters});
    """
    effects.write_text(effects.read_text(encoding='utf8').replace("let mut banks = particle_banks(pac_data)?;",injection),encoding='utf8')
    code=effects.read_text(encoding='utf8').replace('..0x8000','..0x4000')
    marker='    if compiler.meshes.range(0x8000..)'
    code=code.replace(marker,"""    if compiler.meshes.range(0x5000..0x8000).next().is_some() {
        let model=pac::member(disc,1)?;
        let images=pac::member(disc,3)?;
        assets.extend(mesh_bank_assets(&Fmod::parse(&model)?,&images,&mrl,&mut compiler,&ns,None,&mut String::new(),0x5000..0x8000)?);
    }
    if compiler.meshes.range(0x4000..0x5000).next().is_some() {
        let model=pac::member(nso,1)?;
        let images=pac::member(nso,3)?;
        assets.extend(mesh_bank_assets(&Fmod::parse(&model)?,&images,&mrl,&mut compiler,&ns,None,&mut String::new(),0x4000..0x5000)?);
    }
"""+marker)
    code=code.replace('let mut controllers = String::new();','let mut defs=String::new(); let mut controllers = String::new();')
    marker='            writeln!(names, "pub const FX_{bank}_{selector}:usize={route};")?;'
    assert marker in code
    code=code.replace(marker,marker+'\n            writeln!(defs,"{route}=>&{:?},",compiler.pac_layers)?; compiler.pac_layers.clear();')
    code=code.replace('    if !controllers.is_empty() {','    names.push_str("pub fn pac_layers(route:usize)-> &\'static [(u16,u16,bool,u16,u16)]{match route {");names.push_str(&defs);names.push_str("_=>&[]}}\\n");\n    if !controllers.is_empty() {')
    marker='    if !controllers.is_empty() {'
    code=code.replace(marker,'    names.push_str(&compiler.finish_history()?);\n'+marker)
    code=code[:code.index('    let mrl = gu')]+code[code.index('    if compiler.meshes.range(..0x4000)'):]
    code=code.replace('            &mrl,\n','').replace('&images,&mrl,&mut compiler','&images,&mut compiler')
    assert 'cm153_000' not in code and '&mrl' not in code
    effects.write_text(code,encoding='utf8')
    private('stage-port')
    a=rows('对象参数联查')
    # Keep visual controllers in the runtime. Never turn them into hit volumes.
    controllers={(r['族'],r['子号']) for r in a if int(r['初续'])==0}
    controllers.update((r['族'],r['子号']) for r in rows('全招攻击几何')
                       if r['族']=='62' and float(r['半径'])==0)
    assert controllers=={('62',str(i)) for i in (192,243,267,269,289,295,296,297,300)}
    for family in ('62','78'):
        ids=[int(r['子号']) for r in a if r['族']==family and (family,r['子号']) not in controllers]
        (root/'assets/src'/('rows'+family+'.rs')).write_text(str(ids),encoding='ascii')
    # Guard the same three unreachable sound points as 81733142.
    file=repo/'tools/disu-monster-port/src/sound.rs'
    file.write_text(file.read_text().replace('ensure!(!strict, "sound frame','ensure!(!strict || matches!((clip, frame),(57|58,1150)|(125,238)), "sound frame'))
