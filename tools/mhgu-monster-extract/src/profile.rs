//! Verified MHGU 1.4 (Switch ARM32) `uEnemy` / `uEmXXX_00` / `uEmsXXX_00` vtable profile.

use crate::{
    elf::Image,
    emc::{EmcCombo, EmcThink, extract_emc, read_cmdtbl},
    lifter::{LiftedRule, LiftedThink, lift_action_remap, lift_think_slot},
};
use mhgu_sdk::monster::MonsterKind;
use std::path::Path;

pub const NAME: &str = "MHGU 1.4 Switch ARM32 uEnemy vtable layout";
pub const U_ENEMY_VTABLE: u32 = 0x0173_4D44;
const VTABLE_SCAN_SLOTS: usize = 250;

#[derive(Clone, Copy, Debug)]
pub struct MonsterDef {
    pub kind: u16,
    pub is_small: bool,
    pub class_name: &'static str,
    pub vtable_va: u32,
}

pub const MONSTERS: &[MonsterDef] = &[
    MonsterDef { kind: 1, is_small: false, class_name: "uEm001_00", vtable_va: 0x0179acf8 },
    MonsterDef { kind: 3, is_small: false, class_name: "uEm003_00", vtable_va: 0x0179c9c0 },
    MonsterDef { kind: 4, is_small: false, class_name: "uEm004_00", vtable_va: 0x0179ed5c },
    MonsterDef { kind: 7, is_small: false, class_name: "uEm007_00", vtable_va: 0x017a059c },
    MonsterDef { kind: 8, is_small: false, class_name: "uEm008_00", vtable_va: 0x017a1d24 },
    MonsterDef { kind: 9, is_small: false, class_name: "uEm009_00", vtable_va: 0x017a36a8 },
    MonsterDef { kind: 10, is_small: false, class_name: "uEm010_00", vtable_va: 0x017a5388 },
    MonsterDef { kind: 11, is_small: false, class_name: "uEm011_00", vtable_va: 0x017a6810 },
    MonsterDef { kind: 12, is_small: false, class_name: "uEm012_00", vtable_va: 0x017a76fc },
    MonsterDef { kind: 13, is_small: false, class_name: "uEm013_00", vtable_va: 0x017acaf4 },
    MonsterDef { kind: 14, is_small: false, class_name: "uEm014_00", vtable_va: 0x017af20c },
    MonsterDef { kind: 17, is_small: false, class_name: "uEm017_00", vtable_va: 0x017b0e50 },
    MonsterDef { kind: 18, is_small: false, class_name: "uEm018_00", vtable_va: 0x017b2c08 },
    MonsterDef { kind: 19, is_small: false, class_name: "uEm019_00", vtable_va: 0x017b44e8 },
    MonsterDef { kind: 20, is_small: false, class_name: "uEm020_00", vtable_va: 0x017b5588 },
    MonsterDef { kind: 21, is_small: false, class_name: "uEm021_00", vtable_va: 0x017b6eb4 },
    MonsterDef { kind: 22, is_small: false, class_name: "uEm022_00", vtable_va: 0x017b8324 },
    MonsterDef { kind: 23, is_small: false, class_name: "uEm023_00", vtable_va: 0x017b9378 },
    MonsterDef { kind: 24, is_small: false, class_name: "uEm024_00", vtable_va: 0x017ba7a8 },
    MonsterDef { kind: 25, is_small: false, class_name: "uEm025_00", vtable_va: 0x017bc0cc },
    MonsterDef { kind: 27, is_small: false, class_name: "uEm027_00", vtable_va: 0x017bd69c },
    MonsterDef { kind: 30, is_small: false, class_name: "uEm030_00", vtable_va: 0x017bec10 },
    MonsterDef { kind: 32, is_small: false, class_name: "uEm032_00", vtable_va: 0x017bf818 },
    MonsterDef { kind: 33, is_small: false, class_name: "uEm033_00", vtable_va: 0x017c1294 },
    MonsterDef { kind: 36, is_small: false, class_name: "uEm036_00", vtable_va: 0x017c20c4 },
    MonsterDef { kind: 37, is_small: false, class_name: "uEm037_00", vtable_va: 0x017c354c },
    MonsterDef { kind: 38, is_small: false, class_name: "uEm038_00", vtable_va: 0x017c4a7c },
    MonsterDef { kind: 42, is_small: false, class_name: "uEm042_00", vtable_va: 0x017c5a70 },
    MonsterDef { kind: 43, is_small: false, class_name: "uEm043_00", vtable_va: 0x017c6dec },
    MonsterDef { kind: 44, is_small: false, class_name: "uEm044_00", vtable_va: 0x017c8504 },
    MonsterDef { kind: 45, is_small: false, class_name: "uEm045_00", vtable_va: 0x017c964c },
    MonsterDef { kind: 46, is_small: false, class_name: "uEm046_00", vtable_va: 0x017cab40 },
    MonsterDef { kind: 47, is_small: false, class_name: "uEm047_00", vtable_va: 0x017cc110 },
    MonsterDef { kind: 49, is_small: false, class_name: "uEm049_00", vtable_va: 0x017ccf84 },
    MonsterDef { kind: 50, is_small: false, class_name: "uEm050_00", vtable_va: 0x017ce324 },
    MonsterDef { kind: 55, is_small: false, class_name: "uEm055_00", vtable_va: 0x017cf838 },
    MonsterDef { kind: 56, is_small: false, class_name: "uEm056_00", vtable_va: 0x017d05b8 },
    MonsterDef { kind: 57, is_small: false, class_name: "uEm057_00", vtable_va: 0x017d19bc },
    MonsterDef { kind: 58, is_small: false, class_name: "uEm058_00", vtable_va: 0x017d3094 },
    MonsterDef { kind: 60, is_small: false, class_name: "uEm060_00", vtable_va: 0x017dc3c8 },
    MonsterDef { kind: 61, is_small: false, class_name: "uEm061_00", vtable_va: 0x017dea90 },
    MonsterDef { kind: 63, is_small: false, class_name: "uEm063_00", vtable_va: 0x017e0394 },
    MonsterDef { kind: 65, is_small: false, class_name: "uEm065_00", vtable_va: 0x017e17ec },
    MonsterDef { kind: 66, is_small: false, class_name: "uEm066_00", vtable_va: 0x017e32bc },
    MonsterDef { kind: 67, is_small: false, class_name: "uEm067_00", vtable_va: 0x017e4800 },
    MonsterDef { kind: 68, is_small: false, class_name: "uEm068_00", vtable_va: 0x017e6250 },
    MonsterDef { kind: 69, is_small: false, class_name: "uEm069_00", vtable_va: 0x017e7f88 },
    MonsterDef { kind: 70, is_small: false, class_name: "uEm070_00", vtable_va: 0x017e92fc },
    MonsterDef { kind: 71, is_small: false, class_name: "uEm071_00", vtable_va: 0x017eb25c },
    MonsterDef { kind: 76, is_small: false, class_name: "uEm076_00", vtable_va: 0x017ecf54 },
    MonsterDef { kind: 77, is_small: false, class_name: "uEm077_00", vtable_va: 0x017eecd8 },
    MonsterDef { kind: 79, is_small: false, class_name: "uEm079_00", vtable_va: 0x017f0514 },
    MonsterDef { kind: 80, is_small: false, class_name: "uEm080_00", vtable_va: 0x017f1d44 },
    MonsterDef { kind: 81, is_small: false, class_name: "uEm081_00", vtable_va: 0x017f3280 },
    MonsterDef { kind: 82, is_small: false, class_name: "uEm082_00", vtable_va: 0x017f5548 },
    MonsterDef { kind: 83, is_small: false, class_name: "uEm083_00", vtable_va: 0x017f6b78 },
    MonsterDef { kind: 84, is_small: false, class_name: "uEm084_00", vtable_va: 0x017f82cc },
    MonsterDef { kind: 85, is_small: false, class_name: "uEm085_00", vtable_va: 0x017fe578 },
    MonsterDef { kind: 86, is_small: false, class_name: "uEm086_00", vtable_va: 0x017ff380 },
    MonsterDef { kind: 87, is_small: false, class_name: "uEm087_00", vtable_va: 0x01800bbc },
    MonsterDef { kind: 88, is_small: false, class_name: "uEm088_00", vtable_va: 0x0180b3f8 },
    MonsterDef { kind: 1, is_small: true, class_name: "uEms001_00", vtable_va: 0x018112dc },
    MonsterDef { kind: 2, is_small: true, class_name: "uEms002_00", vtable_va: 0x01811da8 },
    MonsterDef { kind: 3, is_small: true, class_name: "uEms003_00", vtable_va: 0x01812798 },
    MonsterDef { kind: 4, is_small: true, class_name: "uEms004_00", vtable_va: 0x01813478 },
    MonsterDef { kind: 5, is_small: true, class_name: "uEms005_00", vtable_va: 0x01813bf0 },
    MonsterDef { kind: 6, is_small: true, class_name: "uEms006_00", vtable_va: 0x01814478 },
    MonsterDef { kind: 7, is_small: true, class_name: "uEms007_00", vtable_va: 0x01814e48 },
    MonsterDef { kind: 9, is_small: true, class_name: "uEms009_00", vtable_va: 0x01815944 },
    MonsterDef { kind: 13, is_small: true, class_name: "uEms013_00", vtable_va: 0x01816858 },
    MonsterDef { kind: 16, is_small: true, class_name: "uEms016_00", vtable_va: 0x01816ff8 },
    MonsterDef { kind: 17, is_small: true, class_name: "uEms017_00", vtable_va: 0x01817bb8 },
    MonsterDef { kind: 19, is_small: true, class_name: "uEms019_00", vtable_va: 0x01818078 },
    MonsterDef { kind: 22, is_small: true, class_name: "uEms022_00", vtable_va: 0x01818f1c },
    MonsterDef { kind: 23, is_small: true, class_name: "uEms023_00", vtable_va: 0x0181997c },
    MonsterDef { kind: 25, is_small: true, class_name: "uEms025_00", vtable_va: 0x0181a37c },
    MonsterDef { kind: 26, is_small: true, class_name: "uEms026_00", vtable_va: 0x0181ad68 },
    MonsterDef { kind: 27, is_small: true, class_name: "uEms027_00", vtable_va: 0x0181b8b4 },
    MonsterDef { kind: 34, is_small: true, class_name: "uEms034_00", vtable_va: 0x0181c3e4 },
    MonsterDef { kind: 35, is_small: true, class_name: "uEms035_00", vtable_va: 0x0181d150 },
    MonsterDef { kind: 39, is_small: true, class_name: "uEms039_00", vtable_va: 0x0181db98 },
    MonsterDef { kind: 40, is_small: true, class_name: "uEms040_00", vtable_va: 0x0181e30c },
    MonsterDef { kind: 42, is_small: true, class_name: "uEms042_00", vtable_va: 0x0181ee04 },
    MonsterDef { kind: 44, is_small: true, class_name: "uEms044_00", vtable_va: 0x0181f7b0 },
    MonsterDef { kind: 45, is_small: true, class_name: "uEms045_00", vtable_va: 0x018204d4 },
    MonsterDef { kind: 46, is_small: true, class_name: "uEms046_00", vtable_va: 0x01820ca0 },
    MonsterDef { kind: 47, is_small: true, class_name: "uEms047_00", vtable_va: 0x01821a50 },
    MonsterDef { kind: 48, is_small: true, class_name: "uEms048_00", vtable_va: 0x01822558 },
    MonsterDef { kind: 100, is_small: true, class_name: "uEms100_00", vtable_va: 0x01823030 },
];

#[derive(Clone, Copy, Debug)]
pub struct VtableOverride {
    pub slot: usize,
    pub base_fn: u32,
    pub override_fn: u32,
}

#[derive(Debug)]
pub struct ExtractedMonster {
    pub kind: MonsterKind,
    pub is_small: bool,
    pub class_name: &'static str,
    pub vtable_va: u32,
    pub overrides: Vec<VtableOverride>,
    pub lifted_rules: Vec<LiftedRule>,
    pub lifted_thinks: Vec<LiftedThink>,
    pub emc_thinks: Vec<EmcThink>,
    pub emc_combos: Vec<EmcCombo>,
    pub warnings: Vec<String>,
}

pub fn lookup(kind: MonsterKind) -> Result<MonsterDef, String> {
    MONSTERS
        .iter()
        .copied()
        .find(|m| !m.is_small && m.kind == kind.get())
        .ok_or_else(|| {
            format!(
                "monster kind {} is not mapped in the MHGU 1.4 vtable profile",
                kind.get()
            )
        })
}

pub fn extract_def(
    image: &Image,
    def: MonsterDef,
    romfs: Option<&Path>,
) -> Result<ExtractedMonster, String> {
    let mut overrides = Vec::new();
    for slot in 0..VTABLE_SCAN_SLOTS {
        let offset = (slot * 4) as u32;
        let base_fn = image.read_u32(U_ENEMY_VTABLE + offset)?;
        let override_fn = image.read_u32(def.vtable_va + offset)?;
        if override_fn == 0 {
            break;
        }
        if override_fn != base_fn {
            overrides.push(VtableOverride {
                slot,
                base_fn,
                override_fn,
            });
        }
    }

    let mut warnings = Vec::new();
    if overrides.is_empty() {
        warnings.push("no vtable overrides found relative to uEnemy".to_owned());
    }

    let lifted_rules = if let Some(slot127) = overrides.iter().find(|ov| ov.slot == 127) {
        lift_action_remap(image, slot127.override_fn)
    } else {
        Vec::new()
    };

    let mut lifted_thinks = Vec::new();
    for slot in [130usize, 132usize] {
        if let Some(ov) = overrides.iter().find(|ov| ov.slot == slot) {
            lifted_thinks.extend(lift_think_slot(image, ov.override_fn));
        }
    }
    lifted_thinks.sort();
    lifted_thinks.dedup();

    let (emc_thinks, emc_combos) = if let Some(romfs_dir) = romfs {
        match read_cmdtbl(romfs_dir, def.class_name)? {
            Some(emc_bytes) => extract_emc(&emc_bytes),
            None => (Vec::new(), Vec::new()),
        }
    } else {
        (Vec::new(), Vec::new())
    };

    Ok(ExtractedMonster {
        kind: MonsterKind::new(def.kind),
        is_small: def.is_small,
        class_name: def.class_name,
        vtable_va: def.vtable_va,
        overrides,
        lifted_rules,
        lifted_thinks,
        emc_thinks,
        emc_combos,
        warnings,
    })
}
