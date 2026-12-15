use anyhow::Result;
use mhfz_monster_port::{behavior::{Program,Source,ACTION_GROUP,FIRST_SLOT},Extensions,Combat,LegacyStrikes,Vita};
fn main()->Result<()> {
 mhfz_monster_port::run(Extensions{particles:Some(powder),appearance:Some(appearance),motion_effect_clips:&[91],combat:Some(combat),behavior:Some(behavior),..Default::default()})
}
fn appearance(_: &mhfz_monster_port::appearance::Source)->Result<mhfz_monster_port::appearance::Plan>{
 use mhfz_monster_port::appearance::{Plan,Visibility};
 let mut plan=Plan::default();
 for i in [0,2] { plan.visibility.insert((1,i),Visibility::switch(1,false)); }
 plan.visibility.insert((1,1),Visibility::Hidden);
 plan.visibility.insert((3,4),Visibility::switch(1,true));
 // em064 FMOD 7/8 are the two horn states. Both wings have the same
 // intact pair and short stump, mirrored at 14..16 and 17..19.
 for (obj,slot,bit,after) in [(2,3,2,false),(2,4,2,true),
    (3,5,4,false),(3,6,4,false),(3,7,4,true),
    (3,8,4,false),(3,9,4,false),(3,10,4,true)]{
   plan.visibility.insert((obj,slot),Visibility::switch(bit,after));
 }
 Ok(plan)
}
fn behavior(source:&Source)->Result<Program>{
 let idle=vec![0,ACTION_GROUP,FIRST_SLOT,0x20,0,255];
 let r=source.rage()?;
 let mut bindings=format!("pub const RAGE_THRESHOLD:u16={};pub const RAGE_FRAMES:f32={:?};pub const RAGE_GAINS:[f32;11]={:?};pub const BASE_SPEED:f32={:?};pub const RAGE_ATTACK:f32={:?};",r.threshold,2.*f32::from(r.ticks),r.gains,1.15_f32,1.22_f32);
 // em064 body descriptor, channel zero. 81695980 chooses entry or previous exit.
 let vita=source.vita;
 let table=vita.at(vita.ptr(0x8257e7f4+20)?)?;
 let blend:Vec<_>=table[..97*12].chunks_exact(12).map(|r|(r[6],r[7])).collect();
 bindings.push_str(&format!("pub const MOTION_BLEND:[(u8,u8);97]={blend:?};"));
 Ok(Program{states:vec![idle.clone(),vec![255],vec![255],idle],bindings,..Default::default()})
}
fn combat(v:&Vita,_:&mut String)->Result<Combat>{
 let body=LegacyStrikes::read(v,0x8273fd08,0x82c7a3d0)?;
 let mut attacks=Vec::new();
 for i in [8,11,29,30,5,17,2,3,13,4,15,56] {
   // G4 Teostra 027 HDE. Limit charge/leap and keep weaker body moves intact.
   attacks.push(body.strike(format!("BODY_{i}"),i).with_power_bonus(if i==8||i==56{-5}else{0}));
 }
 attacks.push(body.strike("BODY_28",28));
 attacks.push(body.with_radius_scale(8.5).strike("LAND",53).with_power_bonus(-10));
 attacks.push(LegacyStrikes::read(v,0x82740b04,0x82c7a4a4)?.strike("DUST",1).with_power_bonus(-20).with_attribute(0));
 attacks.push(LegacyStrikes::read(v,0x8273c8b8,0x82c7a14c)?.strike("BREATH",21).with_power_bonus(-30));
 attacks.push(LegacyStrikes::read(v,0x8270fbdc,0x82c77c38)?.strike("ARMOR",4));
 Ok(Combat{hitzones:[0,1],area_priority:3,promoted_reactions:false,attacks})
}


// em110's model-particle path also accepts the class 39 manual Vita draws.
fn powder(compiler:&mut mhfz_monster_port::ParticleCompiler, _: &mhfz_monster_port::Rig,
          vita:Option<&Vita<'_>>)->Result<String>{
 use mhfz_monster_port::{ModelParticle,Blend};
 let v=vita.ok_or_else(||anyhow::anyhow!("em064 powder requires Vita tracks"))?;
 let mut draw=|bank,object,life,scale,color,blend,camera_facing| {
  let size=v.vector_track(scale)?;
  let rgba=v.color_track(color)?;
  anyhow::ensure!(rgba.last().unwrap().0==u32::from(life));
  compiler.model_particle(ModelParticle{bank,object,life,scale:&size,colors:&rgba,
   blend,camera_facing,motion:&[],uv_start:[0.;2],uv_end:[0.;2]})
 };
 // Rows for modes 0/1, 2, 3. 81FC6F78 selects the first palette by mode+1.
 let mut body=Vec::new();
 let mut sites=Vec::new();
 for (mist,cloud,halo) in [
  (0x827bfaa0,0x82c8bdec,0x82c8be7c),
  (0x827bfac4,0x82c8be10,0x82c8bea0),
  (0x827bfa7c,0x82c8bdc8,0x82c8be58)
 ]{
  body.push(draw(1,7,30,0x827bfa48,mist,Blend::Additive,false)?);
  // 81FD4DB0 -> 81FF86DC flags 0x201d, particle clock 30 Hz.
  sites.push([draw(1,8,70,0x82c8bda4,cloud,Blend::Additive,true)?,
              draw(0,84,70,0x82c8be34,halo,Blend::Additive,true)?]);
 }
 // 81E49F30: three successive models in class 39, using the original 30 Hz tracks.
 let burst=[draw(0,81,3,0x82740b4c,0x82740b80,Blend::Additive,true)?,
            draw(0,78,15,0x82740b94,0x82740bb8,Blend::Additive,true)?,
            draw(1,1,30,0x82740bcc,0x82740bf0,Blend::Alpha,true)?];
 let sparks=draw(1,1,30,0x827bfae8,0x827bfb1c,Blend::Alpha,false)?;
 // 81E40DB0 reads 2D scale table 38 and color table 45 for slot 15.
 let fade=v.at(0x8273d970)?;
 let mut track=Vec::new();
 for row in fade.chunks_exact(12).take(3){
   let f=|i:usize|f32::from_le_bytes(row[i..i+4].try_into().unwrap());
   track.push((f(0)as u32,[f(4),f(8),1.]));
 }
 let mut tails=Vec::new();
 for i in 0..8u32{
   let mut colors=v.color_track(0x8273d998)?;
   for (_,c) in &mut colors{*c=(*c&0xffffff)|(((*c>>24)*(16-i)/16)<<24);}
   tails.push(compiler.model_particle(ModelParticle{bank:1,object:1,life:30,scale:&track,colors:&colors,
    blend:Blend::Alpha,camera_facing:true,motion:&[],uv_start:[0.;2],uv_end:[0.;2]})?);
 }

 Ok(format!("pub const BREATH_FADE:[usize;8]={tails:?};pub const POWDER_BURST:[usize;3]={burst:?};pub const POWDER_MIST:[usize;3]={body:?};pub const POWDER_SITE:[[usize;2];3]={sites:?};pub const POWDER_SPARK:usize={sparks};"))
}
