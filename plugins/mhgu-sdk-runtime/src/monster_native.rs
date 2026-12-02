//! Own a complete GU script image and its null-terminated runtime directories.
use alloc::{boxed::Box, vec::Vec};
use mhgu_monster_dsl::{Error, emc::ImageLayout};

pub(super) struct NativeTables {
    _image: Box<[u8]>,
    slots: [Vec<*const u8>; 21],
    tables: [*const *const u8; 21],
}

impl NativeTables {
    pub fn build(image: Vec<u8>) -> Result<Self, Error> {
        let layout = ImageLayout::read(&image)?;
        let image = image.into_boxed_slice();
        let slots = layout.slots.map(|ranges| {
            let mut slots = Vec::with_capacity(ranges.len() + 1);
            for range in ranges {
                slots.push(image[range].as_ptr());
            }
            slots.push(core::ptr::null());
            slots
        });
        let tables = core::array::from_fn(|i| {
            if slots[i].len() == 1 {
                core::ptr::null()
            } else {
                slots[i].as_ptr()
            }
        });
        Ok(Self {
            _image: image,
            slots,
            tables,
        })
    }

    /// GU native handlers can index a species-specific state directly. Preserve
    /// every slot addressable in the original resource (sub_520A0 appends a null).
    pub unsafe fn covers(&self, original: *const *const *const u8) -> bool {
        for (index, slots) in self.slots.iter().enumerate() {
            let old = unsafe { *original.add(index) };
            if !old.is_null() {
                let mut i = 0;
                while i < slots.len() && unsafe { !(*old.add(i)).is_null() } {
                    i += 1;
                }
                if i == slots.len() {
                    return false;
                }
            }
        }
        true
    }

    pub fn as_ptr(&self) -> u32 {
        self.tables.as_ptr() as u32
    }
}
