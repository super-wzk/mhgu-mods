use anyhow::{Result, ensure};
use mhfz_monster_port::appearance::{Plan, Source, Visibility};
// 819FE036 parameter 103. The GU material clock advances at 60 Hz,
// including during motion changes. Repeat one full 64-tick source cycle.
const fn glow() -> [(u32,f32);65] {
    let mut keys=[(0,0.);65];
    let mut i=0;
    while i<=64 {
        let q=i & 63;
        let wave=if q<=32 {q} else {64-q};
        let alpha=255*(32+wave)/64;
        keys[i]=((2*i) as u32,alpha as f32/255.);
        i+=1;
    }
    keys
}
static GLOW:[(u32,f32);65]=glow();
fn textures(_: usize, index: usize) -> Result<Vec<(u8, usize)>> {
    ensure!(index < 9, "invalid em107_d base image");
    Ok(vec![(1, index), (2, index + 9)])
}
pub fn build(_: &Source<'_>) -> Result<Plan> {
    let mut plan = Plan {
        textures: Some(textures),
        ..Plan::default()
    };
    // 819FE036. Bits 0..5 denote completed breaks, bit 6 is rage.
    // 9 is a separate GU child. Native detach commits bit 7 for the stump and body.
    for (obj, first, last, required, forbidden) in [
        (0, 3, 4, 0, 64),
        (0, 5, 6, 0, 1),
        (0, 7, 7, 128, 0),
        (3, 0, 0, 0, 128),
        (2, 1, 2, 0, 2),
        (6, 0, 1, 64, 0),
        (6, 2, 2, 64, 1),
        (7, 0, 0, 1, 0),
        (7, 1, 1, 1, 64),
        (7, 2, 2, 65, 0),
        (7, 7, 8, 2, 0),
        (8, 1, 1, 64, 0),
        (10, 0, 0, 128, 0),
        (11, 0, 12, 64, 0),
        (12, 0, 1, 64, 0),
        (13, 0, 3, 64, 0),
    ] {
        for slot in first..=last {
            if matches!(obj,11..=13) {
                plan.opacity.insert((obj,slot),&GLOW);
            }
            plan.visibility.insert(
                (obj, slot),
                Visibility::When {
                    required,
                    forbidden,
                },
            );
        }
    }
    plan.visibility.insert((9, 0), Visibility::Hidden);
    for i in 0..4 {
        plan.visibility
            .insert((1, i + 1), Visibility::switch(4 << i, false));
        plan.visibility
            .insert((7, i + 3), Visibility::switch(4 << i, true));
    }
    Ok(plan)
}
