use mhgu_sdk::{scene::Scene, sound::bgm};
use mhgu_sdk::monster::{
    MonsterKind, context::MonsterContext,
    species::{Resource,ResourceSlot,ResourceSource,SpeciesDefinition,SpeciesIcon,SpeciesName}
};
const ASH:MonsterKind=MonsterKind(0x090c);
const LAO:MonsterKind=MonsterKind(12);
const MODEL:&core::ffi::CStr=c"enemy\\em012\\em012_09\\mod\\em012_09";
static FILES:&[Resource]=&[
    Resource{slot:ResourceSlot::Carve4,path:c"enemy\\hagi\\hagi_s4_em012_09"},
    Resource{slot:ResourceSlot::CameraMotion,path:c"enemy\\em012\\em012_09\\mot\\em012_09_cam"},
    Resource{slot:ResourceSlot::Attack,path:c"enemy\\hit_data\\em012_09_attackdata"},
    Resource{slot:ResourceSlot::HitSize,path:c"enemy\\hit_data\\em012_09_hitsize"},
    Resource{slot:ResourceSlot::Model,path:MODEL},
    Resource{slot:ResourceSlot::ModelProperties,path:MODEL},
];
unsafe extern "C" {
    fn ash_attach(actor:u32)->u32;
    fn ash_bgm_phase()->u32;
}
extern "C" fn select_bgm(_:u16)->u32 {
    if !matches!(Scene::current(),Some(Scene::Quest(q)) if q.number()==11003127) {
        return bgm::NO_OVERRIDE;
    }
    match unsafe {ash_bgm_phase()} {
        1 => 0x9f8,
        2 => 0x9f9,
        3 => 0x9fa,
        _ => bgm::NO_OVERRIDE,
    }
}
fn register_bgm() -> bool {
    if !bgm::register(ASH,c"sound\\bgm\\battle\\bgm_ashen_lao",select_bgm) {
        forge::log::prelude::error!("Ashen Lao BBG1 registration failed");
        return false;
    }
    true
}
extern "C" fn created(ctx:&mut MonsterContext<'_>){
 if ctx.kind()==ASH && unsafe{ash_attach(ctx.actor_address())}==0 {
    forge::log::prelude::error!("Ashen Lao: unexpected actor table");
 }
}
static SPECIES: SpeciesDefinition = SpeciesDefinition {
   name:SpeciesName::Localized([Some(c"ラオシャンロン亜種"),Some(c"Ashen Lao-Shan Lung"),None,None,None,None,None,Some(c"岩山龍"),Some(c"岩山龙")]),
   resources:ResourceSource::Native{base:LAO,overrides:FILES},
   icon:SpeciesIcon::Texture{code:10050,path:c"GUI\\ashen\\species\\em012_09"},
   on_create:Some(created),
   ..SpeciesDefinition::variant_of(ASH,LAO)
 };
static DEFINITION: mhgu_sdk::monster::MonsterDefinition = mhgu_sdk::monster::MonsterDefinition {
    entities: &[mhgu_sdk::monster::MonsterEntity {
        ..mhgu_sdk::monster::MonsterEntity::new(&SPECIES)
    }],
    ..mhgu_sdk::monster::MonsterDefinition::DEFAULT
};

pub(super) fn register() -> bool {
    if let Err(e) = mhgu_sdk::monster::register(&DEFINITION) {
        forge::log::prelude::error!("Ashen Lao registration: {e:?}");
        return false;
    }
    register_bgm()
}

// Keep C / Rust arguments integral. The SDK puts the GU speed in s0.
#[unsafe(no_mangle)]
unsafe extern "C" fn ash_walk_rate(actor:u32,rate_bits:u32) {
 if let Some(mut ctx)=unsafe{MonsterContext::from_raw(actor)} {
    ctx.set_motion_speed(f32::from_bits(rate_bits));
 }
}

// The SDK owns contact lifetime, per-hunter history and area invalidation.
#[unsafe(no_mangle)]
unsafe extern "C" fn ash_platform(actor:u32,area:u32) {
 let Some(mut ctx)=(unsafe{MonsterContext::from_raw(actor)}) else{return};
 let (row,center)=match area{
    2=>(219,[-3530.,1700.,2470.]),
    4=>(220,[-2200.,1700.,-3800.]),
    5=>(221,[-300.,1700.,100.]),
    _=>return
 };
 ctx.world_attack_at(row,center,1.,0.,0.);
}
