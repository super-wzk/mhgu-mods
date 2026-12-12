//! Generate Switch MHGU HTS (0x20131015) hit shapes directly from MHXR `libMHS.so` `we15_hit_data00..08`.
//! Author / Credit: knivesphere (Bilibili / B站ID: knivesphere)
use anyhow::Result;
use mhgu_resource::{
    arc::Asset,
    hts::{Shape, ShapeGroups},
};

pub const HTS_KIND: u32 = 0x5653c1b0;

fn capsule(joint: u16, radius: f32, p0: [f32; 3], p1: [f32; 3]) -> Shape {
    let mut row = [0u8; 48];
    row[0..2].copy_from_slice(&joint.to_le_bytes());
    row[4] = 1; // GU capsule (two distinct live endpoints p0 -> p1)
    row[12..16].copy_from_slice(&radius.to_le_bytes());
    for (i, f) in p0.into_iter().enumerate() {
        row[16 + 4 * i..20 + 4 * i].copy_from_slice(&f.to_le_bytes());
    }
    for (i, f) in p1.into_iter().enumerate() {
        row[32 + 4 * i..36 + 4 * i].copy_from_slice(&f.to_le_bytes());
    }
    row
}

fn sphere(joint: u16, radius: f32, center: [f32; 3]) -> Shape {
    let mut row = [0u8; 48];
    row[0..2].copy_from_slice(&joint.to_le_bytes());
    row[4] = 0; // GU true sphere (matches Switch Axe / Magnet Spike blast spheres)
    row[12..16].copy_from_slice(&radius.to_le_bytes());
    for (i, f) in center.into_iter().enumerate() {
        row[16 + 4 * i..20 + 4 * i].copy_from_slice(&f.to_le_bytes());
    }
    row
}

fn encode_hts(shapes: Vec<Shape>) -> Result<Vec<u8>> {
    ShapeGroups::new(vec![shapes]).encode()
}

/// All 9 authentic MHXR Accel Axe melee hit volumes (`we15_hit_data00..08` verbatim from `libMHS.so`)
/// plus radial jet-blast shockwave sphere (`joint 255 = GU hunter root`).
///
/// Verified joint IDs on `f_body001`:
/// - `joint 8`  = Left Hand (`L_Hand`: X1, X2, X3, A1, DashX, HyperDash, FullBurst, AirX, AirDash, AirA, SpinningBurst)
/// - `joint 12` = Right Hand (`R_Hand`: A2 Rising Slash `1405` -> `we15_hit_data01` / `04`)
/// - `joint 255` = Hunter Root (position + yaw relative)
pub fn build_all() -> Result<Vec<Asset>> {
    let specs: [(&str, Vec<Shape>); 11] = [
        // melee_1 = we15_hit_data00: Standard L-hand axe swing (rad=125, len=200)
        (
            r"player\hit\xr_ax\melee_1",
            vec![capsule(8, 125.0, [0.0, -35.0, 0.0], [50.0, 25.0, 200.0])],
        ),
        // melee_2 = we15_hit_data01: Standard R-hand axe swing — A2 Rising Slash (rad=125, len=200)
        (
            r"player\hit\xr_ax\melee_2",
            vec![capsule(12, 125.0, [0.0, 35.0, 0.0], [50.0, -25.0, 200.0])],
        ),
        // melee_3 = we15_hit_data02: Heavy L-hand finisher swing (rad=150, len=250)
        (
            r"player\hit\xr_ax\melee_3",
            vec![capsule(8, 150.0, [0.0, -35.0, 0.0], [100.0, 25.0, 250.0])],
        ),
        // melee_4 = we15_hit_data03: Full Accel extended L-hand swing (rad=125, len=350)
        (
            r"player\hit\xr_ax\melee_4",
            vec![capsule(8, 125.0, [0.0, -35.0, 0.0], [50.0, 25.0, 350.0])],
        ),
        // melee_5 = we15_hit_data04: Full Accel extended R-hand swing — A2 Rising Slash (rad=125, len=350)
        (
            r"player\hit\xr_ax\melee_5",
            vec![capsule(12, 125.0, [0.0, 35.0, 0.0], [50.0, -25.0, 350.0])],
        ),
        // melee_6 = we15_hit_data05: Full Accel heavy L-hand swing (rad=150, len=437.5)
        (
            r"player\hit\xr_ax\melee_6",
            vec![capsule(8, 150.0, [0.0, -35.0, 0.0], [100.0, 25.0, 437.5])],
        ),
        // melee_7 = we15_hit_data06: Spinning double-sided slash (rad=125, ±200)
        (
            r"player\hit\xr_ax\melee_7",
            vec![
                capsule(8, 125.0, [0.0, -35.0, 0.0], [50.0, 25.0, 200.0]),
                capsule(8, 125.0, [0.0, -35.0, 0.0], [-50.0, 25.0, -200.0]),
            ],
        ),
        // melee_8 = we15_hit_data07: Full Accel spinning double-sided slash (rad=125, ±450)
        (
            r"player\hit\xr_ax\melee_8",
            vec![
                capsule(8, 125.0, [0.0, -35.0, 0.0], [50.0, 25.0, 450.0]),
                capsule(8, 125.0, [0.0, -35.0, 0.0], [-50.0, 25.0, -450.0]),
            ],
        ),
        // melee_9 = we15_hit_data08: Full Accel Burst / Spinning Finisher reach (rad=150, len=600)
        (
            r"player\hit\xr_ax\melee_9",
            vec![capsule(8, 150.0, [0.0, -35.0, 0.0], [100.0, 25.0, 600.0])],
        ),
        // burst: Radial jet-blast shockwave (true sphere, joint 255 = hunter root, rad=250cm forward)
        (
            r"player\hit\xr_ax\burst",
            vec![sphere(255, 250.0, [0.0, 100.0, 130.0])],
        ),
        // crescent: Dedicated Full Burst / Spinning Burst giant crescent wave (matches `acaxe_1120_0` J9..J14 @ Z=+240cm + forward sweep)
        (
            r"player\hit\xr_ax\crescent",
            vec![
                sphere(255, 270.0, [0.0, 95.0, 240.0]),
                capsule(255, 195.0, [0.0, 85.0, 110.0], [0.0, 85.0, 440.0]),
            ],
        ),
    ];

    let mut out = Vec::with_capacity(specs.len());
    for (name, shapes) in specs {
        out.push(Asset {
            name: name.to_owned(),
            kind: HTS_KIND,
            data: encode_hts(shapes)?,
        });
    }
    Ok(out)
}
