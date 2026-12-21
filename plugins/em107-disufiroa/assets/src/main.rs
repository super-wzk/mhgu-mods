mod appearance;
use mhfz_monster_port::{Combat, Extensions, LegacyStrikes, Vita};
fn combat(vita: &Vita<'_>, _: &mut String) -> anyhow::Result<Combat> {
    let mut attacks = Vec::new();
    for (family, desc, shapes, ids) in [
        (78, 0x82792570, 0x82c7c770, &include!("rows78.rs")[..]),
        (62, 0x8277174c, 0x82c7b2c8, &include!("rows62.rs")[..]),
    ] {
        let table = LegacyStrikes::read(vita, desc, shapes)?;
        for &id in ids {
            attacks.push(table.strike(format!("DISU_{family}_{id}"), id));
        }
    }
    Ok(Combat {
        hitzones: [1, 1],
        area_priority: 3,
        promoted_reactions: false,
        attacks,
    })
}

fn program(
    source: &mhfz_monster_port::behavior::Source,
) -> anyhow::Result<mhfz_monster_port::behavior::Program> {
    let idle = vec![0, 3, 128, 0x20, 0, 255];
    let rage = source.rage()?;
    let bindings = format!(
        "pub const RAGE:(u16,u16,f32,f32,[f32;11])=({},{},{:?},{:?},{:?});\n",
        rage.threshold, rage.ticks, rage.speed, rage.attack, rage.gains
    );
    Ok(mhfz_monster_port::behavior::Program {
        states: vec![idle.clone(), vec![255], vec![255], idle],
        bindings,
        ..Default::default()
    })
}
fn main() -> anyhow::Result<()> {
    mhfz_monster_port::run(Extensions {
        appearance: Some(appearance::build),
        combat: Some(combat),
        behavior: Some(program),
        ..Default::default()
    })
}
