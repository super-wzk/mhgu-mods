//! Compare the distributed slay and repel quest files before mapping a completion reward.
use mhf_resource::pac;
use std::{collections::BTreeMap, env, fs, path::Path};

// The file stores weight, Frontier item ID, quantity as three little-endian halfwords.
type Rewards = BTreeMap<u16, Vec<(u16, u16, u16)>>;

fn rewards(dir: &Path, id: u16, variant: &str, objective: u32) -> Rewards {
    let path = dir.join(format!("{id}{variant}.bin"));
    let file = fs::read(&path).unwrap_or_else(|err| panic!("{}: {err}", path.display()));
    let data = pac::decode(file).unwrap();
    let word = |at: usize| u32::from_le_bytes(data[at..at + 4].try_into().unwrap());
    let half = |at: usize| u16::from_le_bytes(data[at..at + 2].try_into().unwrap());
    let main = word(0) as usize;
    assert_eq!(
        (half(main + 46), word(main + 48), half(main + 52)),
        (id, objective, 146)
    );
    if objective == 0x0201 {
        assert_eq!(half(main + 54), 1);
    }
    if id == 55535 {
        assert_eq!(
            (word(main + 56), half(main + 60), half(main + 62)),
            (0x8004, 146, 216)
        );
        assert_eq!(
            (word(main + 64), half(main + 68), half(main + 70)),
            (0x8004, 146, 162)
        );
    }
    let mut directory = word(12) as usize;
    let mut groups = Rewards::new();
    while half(directory) != u16::MAX {
        let tag = half(directory);
        let mut row = word(directory + 4) as usize; // Absolute offset in the decoded file.
        let mut items = Vec::new();
        while half(row) != u16::MAX {
            items.push((half(row), half(row + 2), half(row + 4)));
            row += 6;
        }
        assert_eq!(
            items.iter().map(|r| r.0).sum::<u16>(),
            100,
            "{id} {tag:#06x}"
        );
        assert!(groups.insert(tag, items).is_none());
        directory += 8;
    }
    groups
}

#[test]
#[ignore = "requires the original server bin/quests directory via MHFZ_QUEST_DIR"]
fn slay_reward_tables_and_variant_boundaries() {
    let root = env::var_os("MHFZ_QUEST_DIR").expect("set MHFZ_QUEST_DIR");
    let dir = Path::new(&root);
    let slay = 0x0201;
    let quest = rewards(dir, 55535, "d0", slay);
    assert_eq!(
        quest.keys().copied().collect::<Vec<_>>(),
        [0x8001, 0x8002, 0x8003, 0x8004, 0x8005]
    );
    assert_eq!(
        quest[&0x8001],
        [
            (4, 0x3254, 15),
            (4, 0x058a, 3),
            (4, 0x058d, 3),
            (4, 0x0584, 3),
            (4, 0x14cc, 5),
            (4, 0x04f8, 5),
            (4, 0x1673, 5),
            (4, 0x0552, 5),
            (4, 0x0592, 5),
            (4, 0x0583, 5),
            (4, 0x057a, 5),
            (4, 0x0580, 5),
            (4, 0x057d, 5),
            (4, 0x0589, 5),
            (4, 0x0442, 5),
            (4, 0x056a, 5),
            (4, 0x0529, 5),
            (5, 0x1a66, 10),
            (5, 0x1a67, 10),
            (5, 0x1a64, 15),
            (5, 0x1a65, 15),
            (4, 0x1a61, 5),
            (4, 0x1a62, 5),
            (4, 0x1a63, 5)
        ]
    );
    assert_eq!(
        quest[&0x8002],
        [
            (25, 0x1a5e, 10),
            (25, 0x1a60, 10),
            (25, 0x1a5f, 10),
            (25, 0x1a5d, 10)
        ]
    );
    assert_eq!(
        quest[&0x8003],
        [
            (25, 0x1d38, 3),
            (25, 0x1d37, 3),
            (25, 0x1c63, 5),
            (25, 0x1a5c, 20)
        ]
    );
    assert_eq!(quest[&0x8004], [(100, 0x36c2, 1)]);
    assert_eq!(quest[&0x8005], quest[&0x8004]);
    for variant in ["d0", "d1", "d2", "n0", "n1", "n2"] {
        assert_eq!(rewards(dir, 55535, variant, slay), quest);
        assert_eq!(rewards(dir, 55919, variant, slay), quest);
    }
    for id in [54926, 55192, 55345, 55398] {
        let other = rewards(dir, id, "d0", slay);
        for tag in 0x8001..=0x8003 {
            assert_eq!(other[&tag], quest[&tag]);
        }
        if id == 55345 || id == 55398 {
            assert_eq!(other[&0x8004], [(50, 0x36c2, 1), (50, 0x2ee7, 1)]);
            assert_eq!(other[&0x8005], other[&0x8004]);
        } else {
            assert_eq!(other.len(), 3);
        }
    }
    let repel = rewards(dir, 55918, "d0", 0x8004);
    assert!(repel[&0x8000].contains(&(26, 0x2ee7, 1)));
    let series = rewards(dir, 56131, "d0", slay);
    assert!(series[&0x8001].contains(&(5, 0x30a6, 5)));
}
