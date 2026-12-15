use anyhow::{ensure,Result};
use glam::{Mat4,Vec3};
use mhf_resource::{rig::Rig,fmod::Fmod};
use mhgu_resource::model::{Bone,encode_with_ids,MeshGroup};
use std::fs::{read,write,read_to_string};
#[allow(dead_code)]
mod fz {
    include!("../../../../abyssal-water-sdk-20261211/mhgu-mods/tools/mhfz2mhgu/src/model.rs");
    pub fn mesh(o:&Object<'_>,r:&Rig)->Result<MeshGroup> {
        // Original eye UVs coincide with GU's upper-left atlas quadrant at half scale.
        extract_mesh(o,Some(r),TextureV::Source)
    }
}
fn main()->Result<()> {
    let rig=Rig::parse(&read("em050-hd.pac.0.1")?)?;
    let data=read("em050-hd.pac.0.0")?;
    let f=Fmod::parse(&data)?;
    let gu=read("host.mod")?;
    let mut bones:Vec<Bone>=vec![];
    let mut logical=vec![];
    for i in 0..51 {
        let r=132+24*i;
        logical.push(gu[r]);
        let p=gu[r+1];
        let parent=(p!=255).then_some(p);
        let local=Mat4::from_cols_array(&std::array::from_fn(|j| {
            let t=132+24*51+64*i+4*j;
            f32::from_le_bytes(gu[t..t+4].try_into().unwrap())
        }));
        let world=parent.map_or(local,|j| bones[j as usize].world*local);
        bones.push(Bone{local,world,parent});
    }
    let mut map=[None;51];
    for row in read_to_string("../../frontier-ashen-lao-20261215/bone-map.csv")?.lines().skip(1) {
        let x:Vec<_>=row.split(',').collect();
        if x[0].is_empty() || x[2].is_empty(){continue}
        let i:usize=x[0].parse()?;
        let j:usize=x[2].parse()?;
        ensure!(logical[j]==x[3].parse::<u8>()?);
        map[i]=Some((j as u8,bones[j].world*rig.joints[i].world.inverse()));
    }
    // FSKL and GU have nearly identical local axes even where the limb
    // segments point in different directions in their respective bind poses.
    // Rotate about each joint before blending, without rotating the GU rig.
    for chain in [&[5usize, 6, 7][..], &[11, 12, 13], &[19, 20, 21, 22, 23, 24],
                  &[25, 26, 27, 28, 29, 30]] {
        for pair in chain.windows(2) {
            let (i, child) = (pair[0], pair[1]);
            let (j, bind) = map[i].unwrap();
            let next = map[child].unwrap().0;
            ensure!(rig.joints[child].parent == Some(i));
            ensure!(bones[next as usize].parent == Some(j));
            let pivot = bones[j as usize].world.w_axis.truncate();
            let from = bind.transform_point3(rig.joints[child].world.w_axis.truncate()) - pivot;
            let to = bones[next as usize].world.w_axis.truncate() - pivot;
            let rotation = glam::Quat::from_rotation_arc(from.normalize(), to.normalize());
            ensure!(rotation.is_finite());
            let align = |p: Vec3| Mat4::from_rotation_translation(rotation, p - rotation * p);
            map[i] = Some((j, align(pivot) * bind));
            // The hind toe ends the chain without a further direction marker.
            if matches!(child, 24 | 30) {
                let tip = bones[next as usize].world.w_axis.truncate();
                map[child] = Some((next, align(tip) * map[child].unwrap().1));
            }
        }
    }
    let mut draws:Vec<MeshGroup>=vec![];
    for o in f.objects(){
        let mut obj=fz::mesh(o,&rig)?;
        for v in &mut obj.vertices {
            let (mut pos,mut n,mut t,mut b)=(Vec3::ZERO,Vec3::ZERO,Vec3::ZERO,Vec3::ZERO);
            for k in 0..4 {
                let (id,m)=map[v.bones[k] as usize].expect("unmapped influence");
                v.bones[k]=id;
                let w=v.weights[k];
                if w==0. {continue}
                pos+=m.transform_point3(v.position)*w;
                n+=m.inverse().transpose().transform_vector3(v.normal)*w;
                t+=m.transform_vector3(v.tangent)*w;
                b+=m.transform_vector3(v.bitangent)*w;
            }
            ensure!(pos.is_finite() && n.is_finite() && t.is_finite() && b.is_finite());
            v.position=pos;v.normal=n.normalize_or_zero();v.tangent=t;v.bitangent=b;
        }
        draws.push(obj);
    }
    let textures:Vec<_>=f.textures().collect();
    let mut bindings=String::new();
    let mut names=vec![];
    for (i,m) in f.materials().enumerate() {
        let ids:Vec<_>=m.texture_indices.iter().map(|&j|textures[j as usize].image_id).collect();
        ensure!(ids==[ids[0],ids[0]+1,ids[0]+2] && ids[0]%3==0);
        bindings.push_str(&format!("{i},{}\n",ids[0]));
        names.push(fz::material_name(i));
    }
    ensure!(draws.len()==6 && names.len()==21);
    let mut blob=encode_with_ids(&bones,&draws,&names,&logical)?;
    // Preserve the host's mirrored joints, logical lookup and local pose.
    // Inverse binds include the new mesh's quantisation box, so retain those.
    blob[132..132+88*51].copy_from_slice(&gu[132..132+88*51]);
    blob[132+152*51..8140].copy_from_slice(&gu[132+152*51..8140]);
    write("bound.mod",blob)?;
    write("bindings.csv",bindings)?;
    Ok(())
}
