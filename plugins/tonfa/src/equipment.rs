use super::{TYPE, motion};
use mhgu_sdk::weapon::style::{RegisterError, part_motion};

pub fn register() -> Result<(), RegisterError> {
    if !part_motion::bind_offhand_template(TYPE, &motion::OFFHAND_TEMPLATE) {
        return Err(RegisterError::Invalid);
    }
    Ok(())
}
