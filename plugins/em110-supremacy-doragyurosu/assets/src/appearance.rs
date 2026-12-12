//! 81D4F52C selects the normal species 95 directory. 81D4F13A chooses
//! one table from each pair and rebinds textures for quest variant 9.
use anyhow::{Result, ensure};
use mhfz_monster_port::appearance::{Plan, Source, Visibility};

pub(super) fn build(source: &Source<'_>) -> Result<Plan> {
    let mut plan = Plan {
        textures: Some(textures),
        ..Default::default()
    };
    // actor+2908: eight break flags, followed by the sever flag.
    for (pair, bit) in (1..=8).chain([0]).enumerate() {
        for set in [false, true] {
            let index = 2 * pair as u8 + u8::from(set);
            for (slot, visible) in source.table(0x82c74db0, index)? {
                ensure!(!visible, "expected a hide row in Doragyurosu table {index}");
                let rule = Visibility::switch(1 << bit, !set);
                ensure!(
                    plan.visibility.insert(slot, rule).is_none(),
                    "overlapping Doragyurosu hide tables"
                );
            }
        }
    }
    Ok(plan)
}

fn textures(object: usize, image: usize) -> Result<Vec<(u8, usize)>> {
    // Object 11 is suppressed until the rise. The image and its inverse
    // source-color blend are both taken from the FMOD.
    if object == 11 {
        return Ok(vec![(4, image)]);
    }
    ensure!(image < 7, "unexpected Doragyurosu base image {image}");
    let rage = if image < 5 { image + 7 } else { image };
    let awake = if image < 6 { image + 12 } else { image };
    Ok(vec![(1, image), (2, rage), (4, awake)])
}
