use anyhow::{Result,ensure};
use mhfz_resource::{model,rig::Rig,pac};
use mhgu_resource::arc::{self,Asset};
use std::{path::{Path,PathBuf},fs::{read,write}};
#[allow(dead_code)]
#[path="../../../bbg1/mhgu-mods/tools/mhfz-weapon-port/src/package.rs"]
mod package;
struct ModelArchive { pac:PathBuf,model_member:usize }
impl ModelArchive {
    fn open(&self)->Result<(Vec<u8>,Vec<u8>,Rig)>{
        let data=pac::decode(read(&self.pac)?)?;
        let pair=pac::member(&data,self.model_member)?;
        let rig=Rig::parse(&pac::member(&pair,1)?)?;
        Ok((data,pair,rig))
    }
}
fn main()->Result<()> {
    let template=Path::new("../../../MHGU-apkvision/romfs/nativeNX/arc/enemy/em030_00.arc");
    for (no,kind,prefix) in [(192,2,"ham"),(213,4,"hbg"),(329,1,"one")] {
        let dir=PathBuf::from(format!("main/we{no}"));
        let mesh=read(dir.join("source.fmod"))?;
        let rig=Rig::parse(&read(dir.join("source.fskl"))?)?;
        let images=read(dir.join("textures.pac"))?;
        let mut assets=vec![];
        ensure!(rig.roots.len()==if kind==1 {2} else {1});
        for &root in &rig.roots {
            let part=if root==0 {prefix} else {"sld"};
            let name=format!("weapon\\w{kind:02}\\ash{no}\\{part}{no}");
            let mut mats=package::material_assets(&mesh,&images,&name,template)?;
            let data=native_model(&mesh,&rig,kind,root,part)?;
            assets.append(&mut mats);
            assets.push(Asset{name,kind:arc::MODEL,data});
        }
        write(format!("w{kind:02}.arc"),arc::encode(&assets)?)?;
    }
    Ok(())
}
use glam::{Mat4,Vec3};
use mhgu_resource::model::{Bone,encode_draw_groups};
use std::collections::BTreeMap;

// Use the matching GU equipment's joint order for the native playback channels.
fn native_model(source:&[u8],rig:&Rig,kind:u32,root:usize,part:&str)->Result<Vec<u8>> {
    let id=match kind { 1=>53, 2=>189, 4=>143, _=>unreachable!() };
    let file=read(format!("../../../MHGU-apkvision/romfs/nativeNX/arc/weapon/w{kind:02}/{id:03}.arc"))?;
    let host=arc::entries(&file)?.into_iter()
        .find(|x|x.kind==arc::MODEL && x.name.ends_with(&format!("\\{part}{id:03}"))).unwrap().unpack()?;
    let mut bones:Vec<Bone>=vec![];
    let n=host[6] as usize;
    let ids:Vec<u8>=(0..n).map(|i|host[132+24*i]).collect();
    for i in 0..n {
        let p=host[133+24*i];
        let parent=(p!=255).then_some(p);
        let local=Mat4::from_cols_array(&std::array::from_fn(|j|{
            let o=132+24*n+64*i+4*j;
            f32::from_le_bytes(host[o..o+4].try_into().unwrap())
        }));
        let world=parent.map_or(local, |j|bones[j as usize].world*local);
        bones.push(Bone{parent,local,world});
    }
    let f=mhfz_resource::fmod::Fmod::parse(source)?;
    let names:Vec<String>=f.materials().enumerate().map(|(i,_)|model::material_name(i)).collect();
    let mut meshes=vec![];
    for object in f.objects() {
        let mut mesh=model::extract_mesh(object,Some(rig),model::TextureV::Source)?;
        let owner=|mut j:usize|{while let Some(p)=rig.joints[j].parent {j=p;} j};
        if owner(mesh.vertices[0].bones[0] as usize)!=root {continue}
        for v in &mut mesh.vertices {
            let mut xyz=Vec3::ZERO;
            let mut normal=Vec3::ZERO;
            let mut tangent=Vec3::ZERO;
            let mut bitangent=Vec3::ZERO;
            for k in 0..4 {
                let b=v.bones[k] as usize;
                ensure!(owner(b)==root);
                let w=v.weights[k];
                let j=if kind==4 {b.saturating_sub(1)} else {0};
                v.bones[k]=j as u8;
                // FZ stores the second and third nodes turned about the GU pivot.
                // Rigid vertex ownership, not the material index, selects the pose.
                let flip=if kind==4 && b>=2 {Vec3::new(1.,-1.,-1.)} else {Vec3::ONE};
                let pivot=bones.get(1).map(|b|b.world.w_axis.truncate()).unwrap_or_default();
                xyz+=(pivot+(v.position-pivot)*flip)*w;
                normal+=v.normal*flip*w;
                tangent+=v.tangent*flip*w;
                bitangent+=v.bitangent*flip*w;
            }
            v.position=xyz;
            v.normal=normal.normalize_or_zero();
            v.tangent=tangent;
            v.bitangent=bitangent;
        }
        meshes.push(mesh);
    }
    ensure!(meshes.len()==1);
    let mut groups=BTreeMap::new();
    if kind==4 {groups.insert((0,1),1);groups.insert((0,2),2);}
    encode_draw_groups(&bones,&meshes,&names,&ids,&groups)
}
