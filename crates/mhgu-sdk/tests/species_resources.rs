#[allow(dead_code)]
#[path = "../src/monster/species/resources.rs"]
mod resources;
use resources::{Resource, ResourceKeys, ResourceSlot};

#[test]
fn original_model_cache_key_and_slot_validation() {
    let model = || Resource {
        slot: ResourceSlot::Model,
        path: c"enemy\\em057\\em057_00\\mod\\em057_00",
    };
    let keys = ResourceKeys::compile(&[model()]).unwrap();
    // Original resource ID 0x7CD3 at GU 15A0CE0 has this CRC and rModel type.
    assert_eq!(keys.paths[0], 0x8863a4d8);
    assert_eq!(keys.present, [1, 0]);
    assert!(ResourceKeys::compile(&[model(), model()]).is_none());
    assert!(
        ResourceKeys::compile(&[Resource {
            slot: ResourceSlot::Model,
            path: c"wrong/path"
        }])
        .is_none()
    );
}
