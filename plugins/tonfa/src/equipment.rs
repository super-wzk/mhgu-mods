use super::{ARCHIVE, TYPE, motion};
use mhgu_sdk::weapon::{
    EquipmentId,
    registry::WeaponRegistry,
    style::{RegisterError, part_motion},
};

const ITEM: EquipmentId = EquipmentId::new(0x1101).unwrap();
const TIGREX: EquipmentId = EquipmentId::new(0x1102).unwrap();
const MANIFEST_PATH: &core::ffi::CStr = c"nativeNX/loc/frontier/tonfa_equipment.bin";

pub fn register(registry: &WeaponRegistry) -> Result<(), RegisterError> {
    mhfz_sdk::equipment::register_manifest(MANIFEST_PATH, TYPE, ARCHIVE, registry)?;
    for (id, offhand) in [(ITEM, &motion::TRIAL_OFFHAND), (TIGREX, &motion::TIGREX_OFFHAND)] {
        if !part_motion::bind_offhand(id, offhand) {
            return Err(RegisterError::Invalid);
        }
    }
    Ok(())
}
