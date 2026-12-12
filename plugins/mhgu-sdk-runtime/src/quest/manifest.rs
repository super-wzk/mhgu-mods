//! Convention-directory JSON manifest parser for append-only custom quests
//! (`app:/nativeNX/table/quest/**/*.json`).
//!
//! Custom quests (`quest_id >= 10_000_000`) declare their board category, star rank,
//! prowler flag, `rQuestGroup` bytes, unlock rule, and optional species and map
//! dependencies explicitly in the manifest instead of encoding metadata in decimal quest ID digits.

use alloc::{collections::BTreeSet, format, string::String, vec::Vec};
use mhgu_sdk::{
    quest::{FIRST_CUSTOM_QUEST_ID, is_valid_custom_quest_id},
    stage::MapId,
};
use serde::Deserialize;

/// Board category for a manifest-registered custom quest.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum QuestCategory {
    Village,
    Hub,
    Arena,
    Training,
    SpecialPermit,
}

/// Unlock condition for a manifest-registered custom quest.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Default)]
pub enum QuestUnlock {
    /// Always available at the quest counter.
    #[default]
    Always,
    /// Mirror the unlock state of another quest ID (typically a retail prerequisite).
    Mirror { quest_id: u32 },
    /// Always locked at the quest counter.
    Locked,
}

/// Validated quest entry parsed from a JSON manifest.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct ParsedQuest {
    pub quest_id: u32,
    pub category: QuestCategory,
    pub star: u8,
    pub prowler: bool,
    pub group: [u8; 3],
    pub unlock: QuestUnlock,
    pub required_species: Vec<u16>,
    pub required_map: Option<MapId>,
    pub player_start_area: Option<u8>,
    pub icons: [Option<u32>; 5],
}

impl ParsedQuest {
    /// Synthesize a canonical local-RomFS 7-digit GU classification ID from this
    /// entry's manifest metadata (`category`, `star`, `prowler`).
    ///
    /// Used exclusively inside classification hooks so arbitrary `quest_id >= 10_000_000`
    /// (including IDs whose millions digit happens to be `1`, such as `11xxxxxx`)
    /// classify accurately without depending on decimal digit ranges.
    pub const fn synthetic_class_id(&self) -> u32 {
        let prowler = if self.prowler { 100_000 } else { 0 };
        let cat = match self.category {
            QuestCategory::Village => 0,
            QuestCategory::Hub => 10_000,
            QuestCategory::Arena => 20_000,
            QuestCategory::Training => 30_000,
            QuestCategory::SpecialPermit => 40_000,
        };
        prowler + cat + (self.star as u32) * 100 + 1
    }
}

#[derive(Deserialize)]
#[serde(untagged)]
enum ManifestRoot {
    List(Vec<JsonQuest>),
    Wrapper(JsonQuestWrapper),
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct JsonQuestWrapper {
    quests: Vec<JsonQuest>,
}

#[derive(Deserialize)]
#[serde(tag = "kind", rename_all = "snake_case", deny_unknown_fields)]
enum JsonUnlock {
    Always,
    Mirror { quest_id: u32 },
    Locked,
}

#[derive(Deserialize)]
#[serde(untagged)]
enum JsonRequiredSpecies {
    Single(u16),
    List(Vec<u16>),
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct JsonQuest {
    quest_id: u32,
    category: QuestCategory,
    star: u8,
    #[serde(default)]
    prowler: bool,
    group: [u8; 3],
    #[serde(default)]
    unlock: Option<JsonUnlock>,
    #[serde(default)]
    required_species: Option<JsonRequiredSpecies>,
    #[serde(default)]
    required_map: Option<u8>,
    #[serde(default)]
    player_start_area: Option<u8>,
    #[serde(default)]
    icons: Option<Vec<Option<u32>>>,
}

fn valid_star(category: QuestCategory, star: u8) -> bool {
    match category {
        QuestCategory::Village => (1..=10).contains(&star),
        QuestCategory::Hub => (1..=7).contains(&star) || (11..=14).contains(&star),
        QuestCategory::Arena => star == 0,
        QuestCategory::Training => (1..=3).contains(&star),
        QuestCategory::SpecialPermit => (1..=18).contains(&star),
    }
}

/// Parse and validate one JSON quest manifest.
///
/// Rejects any quest ID strictly below [`FIRST_CUSTOM_QUEST_ID`] (`10_000_000`),
/// duplicate quest IDs within the same file, unknown fields, invalid `(category, star)`
/// pairs, invalid mirror targets, and required maps outside the custom daytime ID range.
pub fn parse_manifest_bytes(bytes: &[u8]) -> Result<Vec<ParsedQuest>, String> {
    let root: ManifestRoot =
        serde_json::from_slice(bytes).map_err(|e| format!("invalid quest JSON: {e}"))?;
    let raw_list = match root {
        ManifestRoot::List(list) => list,
        ManifestRoot::Wrapper(w) => w.quests,
    };
    let mut seen = BTreeSet::new();
    let mut out = Vec::with_capacity(raw_list.len());
    for (idx, q) in raw_list.into_iter().enumerate() {
        if !is_valid_custom_quest_id(q.quest_id) {
            return Err(format!(
                "quests[{idx}]: quest_id {} is below protected retail threshold {}",
                q.quest_id, FIRST_CUSTOM_QUEST_ID
            ));
        }
        if !seen.insert(q.quest_id) {
            return Err(format!(
                "quests[{idx}]: duplicate quest_id {}",
                q.quest_id
            ));
        }
        if !valid_star(q.category, q.star) {
            return Err(format!(
                "quests[{idx}]: invalid star {} for category {:?}",
                q.star, q.category
            ));
        }
        let unlock = match q.unlock {
            None | Some(JsonUnlock::Always) => QuestUnlock::Always,
            Some(JsonUnlock::Locked) => QuestUnlock::Locked,
            Some(JsonUnlock::Mirror { quest_id }) => {
                if quest_id == 0 || quest_id == q.quest_id {
                    return Err(format!(
                        "quests[{idx}]: invalid mirror quest_id {quest_id}"
                    ));
                }
                QuestUnlock::Mirror { quest_id }
            }
        };
        let required_species = match q.required_species {
            None | Some(JsonRequiredSpecies::Single(0)) => Vec::new(),
            Some(JsonRequiredSpecies::Single(id)) => alloc::vec![id],
            Some(JsonRequiredSpecies::List(list)) => {
                let mut deduped = Vec::with_capacity(list.len());
                for id in list {
                    if id == 0 {
                        return Err(format!(
                            "quests[{idx}]: required_species array cannot contain 0"
                        ));
                    }
                    if !deduped.contains(&id) {
                        deduped.push(id);
                    }
                }
                deduped
            }
        };
        let required_map = q.required_map.map(MapId);
        if let Some(id) = required_map
            && !id.is_custom()
        {
            return Err(format!(
                "quests[{idx}]: required_map {} must be a custom base map ID (28..=99)",
                id.get()
            ));
        }
        let mut icons = [None; 5];
        if let Some(raw_icons) = q.icons {
            if raw_icons.len() > 5 {
                return Err(format!(
                    "quests[{idx}]: icons has {} entries (max 5)",
                    raw_icons.len()
                ));
            }
            for (slot, val) in raw_icons.into_iter().enumerate() {
                icons[slot] = val;
            }
        }
        out.push(ParsedQuest {
            quest_id: q.quest_id,
            category: q.category,
            star: q.star,
            prowler: q.prowler,
            group: q.group,
            unlock,
            required_species,
            required_map,
            player_start_area: q.player_start_area,
            icons,
        });
    }
    Ok(out)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn parses_array_and_wrapper_manifests_and_synthesizes_class_ids() {
        let json = br#"[
            {
                "quest_id": 11000001,
                "category": "hub",
                "star": 3,
                "group": [0, 0, 0],
                "unlock": { "kind": "mirror", "quest_id": 10334 },
                "required_species": 2873,
                "required_map": 70,
                "player_start_area": 1,
                "icons": [10146, null, 0]
            },
            {
                "quest_id": 11000003,
                "category": "hub",
                "star": 14,
                "group": [0, 0, 1]
            }
        ]"#;
        let parsed = parse_manifest_bytes(json).unwrap();
        assert_eq!(parsed.len(), 2);
        assert_eq!(parsed[0].quest_id, 11000001);
        assert_eq!(parsed[0].category, QuestCategory::Hub);
        assert_eq!(parsed[0].star, 3);
        assert!(!parsed[0].prowler);
        assert_eq!(parsed[0].synthetic_class_id(), 10301);
        assert_eq!(parsed[0].unlock, QuestUnlock::Mirror { quest_id: 10334 });
        assert_eq!(parsed[0].required_species, vec![2873]);
        assert_eq!(parsed[0].required_map, Some(MapId(70)));
        assert_eq!(parsed[0].player_start_area, Some(1));
        assert_eq!(parsed[0].icons, [Some(10146), None, Some(0), None, None]);
        assert_eq!(parsed[1].required_species, Vec::<u16>::new());
        assert_eq!(parsed[1].required_map, None);
        assert_eq!(parsed[1].player_start_area, None);
        assert_eq!(parsed[1].icons, [None; 5]);
        assert_eq!(parsed[1].synthetic_class_id(), 11401);
        assert_eq!(parsed[1].unlock, QuestUnlock::Always);

        let wrapped = br#"{"quests":[{"quest_id":11000002,"category":"village","star":6,"prowler":true,"group":[0,0,0],"unlock":{"kind":"locked"}}]}"#;
        let parsed2 = parse_manifest_bytes(wrapped).unwrap();
        assert_eq!(parsed2.len(), 1);
        assert_eq!(parsed2[0].synthetic_class_id(), 100601);
        assert_eq!(parsed2[0].unlock, QuestUnlock::Locked);
        assert!(parsed2[0].required_species.is_empty());
    }

    #[test]
    fn parses_required_species_single_array_and_rejects_zero_in_array() {
        let json = br#"[
            {"quest_id":11000010,"category":"hub","star":3,"group":[0,0,0],"required_species":0},
            {"quest_id":11000011,"category":"hub","star":3,"group":[0,0,0],"required_species":null},
            {"quest_id":11000012,"category":"hub","star":3,"group":[0,0,0],"required_species":[]},
            {"quest_id":11000013,"category":"hub","star":3,"group":[0,0,0],"required_species":[2873,2874,2873]}
        ]"#;
        let parsed = parse_manifest_bytes(json).unwrap();
        assert!(parsed[0].required_species.is_empty());
        assert!(parsed[1].required_species.is_empty());
        assert!(parsed[2].required_species.is_empty());
        assert_eq!(parsed[3].required_species, vec![2873, 2874]);

        let bad = br#"[{"quest_id":11000014,"category":"hub","star":3,"group":[0,0,0],"required_species":[2873,0]}]"#;
        assert!(
            parse_manifest_bytes(bad)
                .unwrap_err()
                .contains("cannot contain 0")
        );
    }

    #[test]
    fn rejects_protected_retail_quest_ids() {
        for bad in [0u32, 10334, 10337, 11491, 9_999_999] {
            let json = format!(r#"[{{"quest_id":{bad},"category":"hub","star":3,"group":[0,0,0]}}]"#);
            let err = parse_manifest_bytes(json.as_bytes()).unwrap_err();
            assert!(err.contains("protected retail threshold"), "{bad}: {err}");
        }
    }

    #[test]
    fn rejects_invalid_stars_duplicates_unknown_fields_and_self_mirror() {
        let bad_star = br#"[{"quest_id":11000001,"category":"hub","star":9,"group":[0,0,0]}]"#;
        assert!(parse_manifest_bytes(bad_star).unwrap_err().contains("invalid star"));

        let dup = br#"[{"quest_id":11000001,"category":"hub","star":3,"group":[0,0,0]},{"quest_id":11000001,"category":"hub","star":3,"group":[0,0,1]}]"#;
        assert!(parse_manifest_bytes(dup).unwrap_err().contains("duplicate"));

        let unknown = br#"[{"quest_id":11000001,"category":"hub","star":3,"group":[0,0,0],"extra":1}]"#;
        assert!(parse_manifest_bytes(unknown).is_err());

        let too_many_icons = br#"[{"quest_id":11000001,"category":"hub","star":3,"group":[0,0,0],"icons":[1,2,3,4,5,6]}]"#;
        assert!(parse_manifest_bytes(too_many_icons).is_err());

        let self_mirror =
            br#"[{"quest_id":11000001,"category":"hub","star":3,"group":[0,0,0],"unlock":{"kind":"mirror","quest_id":11000001}}]"#;
        assert!(parse_manifest_bytes(self_mirror).unwrap_err().contains("mirror"));
    }

    #[test]
    fn required_map_uses_unencoded_custom_base_id() {
        for (id, valid) in [
            (16, false),
            (27, false),
            (28, true),
            (99, true),
            (100, false),
            (170, false),
        ] {
            let json = format!(r#"[{{"quest_id":11000001,"category":"hub","star":3,"group":[0,0,0],"required_map":{id}}}]"#);
            assert_eq!(parse_manifest_bytes(json.as_bytes()).is_ok(), valid, "{id}");
        }
    }

    #[test]
    fn parses_all_example_quest_manifests() {
        let dir = std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("examples/quest");
        let mut files: Vec<_> = std::fs::read_dir(&dir)
            .expect("examples/quest directory missing")
            .filter_map(|e| e.ok().map(|e| e.path()))
            .filter(|p| p.extension().is_some_and(|ext| ext == "json"))
            .collect();
        files.sort();
        assert!(!files.is_empty(), "expected example quest manifests");
        let mut seen = BTreeSet::new();
        for path in files {
            let raw = std::fs::read(&path).unwrap();
            let quests = parse_manifest_bytes(&raw)
                .unwrap_or_else(|e| panic!("failed to parse {}: {e}", path.display()));
            assert!(!quests.is_empty(), "empty manifest {}", path.display());
            for q in quests {
                assert!(
                    seen.insert(q.quest_id),
                    "duplicate quest_id {} across example manifests",
                    q.quest_id
                );
            }
        }
    }
}
