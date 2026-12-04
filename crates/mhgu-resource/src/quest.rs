//! Typed codecs for MHGU 1.4 quest binary formats (`quest_group`, `.ext`, `.qdl`, `.gmd`).

/// ARC resource kind for `quest\quest_group`.
pub const QUEST_GROUP_KIND: u32 = 0x61CF_79AF;
/// ARC resource kind for `loc\quest\questData\questData_XXXXXXX`.
pub const QUEST_DATA_KIND: u32 = 0x1BBF_D18E;
/// ARC resource kind for `loc\quest\questLink\questLink_XXXXXXX`.
pub const QUEST_LINK_KIND: u32 = 0x00E0_BB1C;
/// ARC resource kind for `{lang}\quest\questData\questData_XXXXXXX_{lang}`.
pub const QUEST_GMD_KIND: u32 = 0x242B_B29A;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum FormatError {
    TooShort,
    InvalidHeader,
    InvalidLength,
    InvalidUtf8,
    InvalidFieldCount,
    DuplicateQuestId(u32),
    NameTooLong,
}

fn read_u16_le(bytes: &[u8], offset: usize) -> Result<u16, FormatError> {
    let slice: [u8; 2] = bytes
        .get(offset..offset + 2)
        .and_then(|s| s.try_into().ok())
        .ok_or(FormatError::TooShort)?;
    Ok(u16::from_le_bytes(slice))
}

fn read_u32_le(bytes: &[u8], offset: usize) -> Result<u32, FormatError> {
    let slice: [u8; 4] = bytes
        .get(offset..offset + 4)
        .and_then(|s| s.try_into().ok())
        .ok_or(FormatError::TooShort)?;
    Ok(u32::from_le_bytes(slice))
}

fn read_f32_le(bytes: &[u8], offset: usize) -> Result<f32, FormatError> {
    Ok(f32::from_bits(read_u32_le(bytes, offset)?))
}

/// One entry in GU's `quest\quest_group` table.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct QuestGroupEntry {
    pub quest_id: u32,
    pub group: [u8; 3],
}

/// Parsed `quest\quest_group` table (`version = 4.0`).
#[derive(Clone, Debug, PartialEq)]
pub struct QuestGroup {
    pub version: f32,
    pub entries: Vec<QuestGroupEntry>,
}

impl QuestGroup {
    pub fn from_bytes(bytes: &[u8]) -> Result<Self, FormatError> {
        if bytes.len() < 8 {
            return Err(FormatError::TooShort);
        }
        let version = read_f32_le(bytes, 0)?;
        let count = read_u32_le(bytes, 4)? as usize;
        if version != 4.0 {
            return Err(FormatError::InvalidHeader);
        }
        let expected = 8usize
            .checked_add(count.checked_mul(7).ok_or(FormatError::InvalidLength)?)
            .ok_or(FormatError::InvalidLength)?;
        if bytes.len() != expected {
            return Err(FormatError::InvalidLength);
        }
        let mut entries = Vec::with_capacity(count);
        for chunk in bytes[8..].chunks_exact(7) {
            let quest_id = u32::from_le_bytes(chunk[0..4].try_into().unwrap());
            let group: [u8; 3] = chunk[4..7].try_into().unwrap();
            entries.push(QuestGroupEntry { quest_id, group });
        }
        Ok(Self { version, entries })
    }

    pub fn get(&self, quest_id: u32) -> Option<[u8; 3]> {
        self.entries
            .iter()
            .find(|e| e.quest_id == quest_id)
            .map(|e| e.group)
    }

    pub fn insert(&mut self, quest_id: u32, group: [u8; 3]) -> Result<(), FormatError> {
        if self.get(quest_id).is_some() {
            return Err(FormatError::DuplicateQuestId(quest_id));
        }
        self.entries.push(QuestGroupEntry { quest_id, group });
        Ok(())
    }

    pub fn to_bytes(&self) -> Vec<u8> {
        let mut out = Vec::with_capacity(8 + self.entries.len() * 7);
        out.extend_from_slice(&self.version.to_le_bytes());
        out.extend_from_slice(&(self.entries.len() as u32).to_le_bytes());
        for entry in &self.entries {
            out.extend_from_slice(&entry.quest_id.to_le_bytes());
            out.extend_from_slice(&entry.group);
        }
        out
    }
}

/// Lossless `questData_XXXXXXX.ext` record (`version = 203.0`, `count = 1`).
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct QuestData {
    raw: Vec<u8>,
}

impl QuestData {
    pub fn from_bytes(bytes: &[u8]) -> Result<Self, FormatError> {
        if bytes.len() < 219 {
            return Err(FormatError::TooShort);
        }
        if read_f32_le(bytes, 0)? != 203.0 || read_u32_le(bytes, 4)? != 1 {
            return Err(FormatError::InvalidHeader);
        }
        Ok(Self {
            raw: bytes.to_vec(),
        })
    }

    pub fn as_bytes(&self) -> &[u8] {
        &self.raw
    }

    pub fn into_bytes(self) -> Vec<u8> {
        self.raw
    }

    pub fn quest_id(&self) -> u32 {
        read_u32_le(&self.raw, 12).unwrap()
    }

    pub fn set_quest_id(&mut self, quest_id: u32) {
        self.raw[12..16].copy_from_slice(&quest_id.to_le_bytes());
    }

    pub fn quest_type(&self) -> u8 {
        self.raw[20]
    }

    pub fn set_quest_type(&mut self, value: u8) {
        self.raw[20] = value;
    }

    pub fn main_monsters(&self) -> [u16; 2] {
        [
            read_u16_le(&self.raw, 32).unwrap(),
            read_u16_le(&self.raw, 100).unwrap(),
        ]
    }

    pub fn set_main_monsters(&mut self, primary: u16, secondary: u16) {
        self.raw[32..34].copy_from_slice(&primary.to_le_bytes());
        self.raw[100..102].copy_from_slice(&secondary.to_le_bytes());
    }

    pub fn sub_objectives(&self) -> [u8; 6] {
        self.raw[40..46].try_into().unwrap()
    }

    pub fn set_sub_objectives(&mut self, objectives: [u8; 6]) {
        self.raw[40..46].copy_from_slice(&objectives);
    }

    /// `[hp_rank, atk_rank, def_rank]` at offsets `105..108`.
    pub fn stat_ranks(&self) -> [u8; 3] {
        self.raw[105..108].try_into().unwrap()
    }

    pub fn set_stat_ranks(&mut self, ranks: [u8; 3]) {
        self.raw[105..108].copy_from_slice(&ranks);
    }

    pub fn icons(&self) -> [u8; 5] {
        self.raw[214..219].try_into().unwrap()
    }

    pub fn set_icons(&mut self, icons: [u8; 5]) {
        self.raw[214..219].copy_from_slice(&icons);
    }
}

/// One 20-byte link record in `questLink_XXXXXXX.qdl`.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct QuestLinkEntry {
    pub flags: u32,
    raw_name: [u8; 16],
}

impl QuestLinkEntry {
    pub fn name_bytes(&self) -> &[u8] {
        let len = self
            .raw_name
            .iter()
            .position(|&b| b == 0)
            .unwrap_or(self.raw_name.len());
        &self.raw_name[..len]
    }

    pub fn name(&self) -> Result<&str, FormatError> {
        core::str::from_utf8(self.name_bytes()).map_err(|_| FormatError::InvalidUtf8)
    }

    pub fn set_name(&mut self, name: &str) -> Result<(), FormatError> {
        let bytes = name.as_bytes();
        if bytes.len() > self.raw_name.len() {
            return Err(FormatError::NameTooLong);
        }
        self.raw_name = [0; 16];
        self.raw_name[..bytes.len()].copy_from_slice(bytes);
        Ok(())
    }
}

/// Parsed `questLink_XXXXXXX.qdl` table.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct QuestLink {
    pub header: [u8; 8],
    pub entries: Vec<QuestLinkEntry>,
}

impl QuestLink {
    pub fn from_bytes(bytes: &[u8]) -> Result<Self, FormatError> {
        if bytes.len() < 8 {
            return Err(FormatError::TooShort);
        }
        if !(bytes.len() - 8).is_multiple_of(20) {
            return Err(FormatError::InvalidLength);
        }
        let header: [u8; 8] = bytes[0..8].try_into().unwrap();
        let mut entries = Vec::with_capacity((bytes.len() - 8) / 20);
        for chunk in bytes[8..].chunks_exact(20) {
            let flags = u32::from_le_bytes(chunk[0..4].try_into().unwrap());
            let raw_name: [u8; 16] = chunk[4..20].try_into().unwrap();
            entries.push(QuestLinkEntry { flags, raw_name });
        }
        Ok(Self { header, entries })
    }

    pub fn replace_name(&mut self, old: &str, new: &str) -> Result<usize, FormatError> {
        let mut replaced = 0;
        for entry in &mut self.entries {
            if entry.name()? == old {
                entry.set_name(new)?;
                replaced += 1;
            }
        }
        Ok(replaced)
    }

    pub fn to_bytes(&self) -> Vec<u8> {
        let mut out = Vec::with_capacity(8 + self.entries.len() * 20);
        out.extend_from_slice(&self.header);
        for entry in &self.entries {
            out.extend_from_slice(&entry.flags.to_le_bytes());
            out.extend_from_slice(&entry.raw_name);
        }
        out
    }
}

/// Parsed `questData_XXXXXXX_{lang}.gmd` message bundle (7 NUL-terminated strings).
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct QuestGmd {
    prefix: Vec<u8>,
    pub fields: [String; 7],
}

impl QuestGmd {
    pub fn from_bytes(bytes: &[u8]) -> Result<Self, FormatError> {
        if bytes.len() < 41 {
            return Err(FormatError::TooShort);
        }
        let count = read_u32_le(bytes, 24)?;
        let payload_len = read_u32_le(bytes, 32)? as usize;
        let label_len = read_u32_le(bytes, 36)? as usize;
        if count != 7 {
            return Err(FormatError::InvalidFieldCount);
        }
        let start = 41usize
            .checked_add(label_len)
            .ok_or(FormatError::InvalidLength)?;
        if start > bytes.len() || bytes.len() - start != payload_len {
            return Err(FormatError::InvalidLength);
        }
        let body =
            core::str::from_utf8(&bytes[start..]).map_err(|_| FormatError::InvalidUtf8)?;
        let mut parts = body.split('\0');
        let mut parsed = Vec::with_capacity(7);
        for _ in 0..7 {
            parsed.push(
                parts
                    .next()
                    .map(String::from)
                    .ok_or(FormatError::InvalidFieldCount)?,
            );
        }
        // Must end with a single trailing NUL terminator and no extra fields.
        match (parts.next(), parts.next()) {
            (Some(""), None) => {}
            _ => return Err(FormatError::InvalidFieldCount),
        }
        let fields: [String; 7] = parsed
            .try_into()
            .map_err(|_| FormatError::InvalidFieldCount)?;
        Ok(Self {
            prefix: bytes[..start].to_vec(),
            fields,
        })
    }

    pub fn to_bytes(&self) -> Vec<u8> {
        let payload_len: usize = self.fields.iter().map(|s| s.len() + 1).sum();
        let mut out = Vec::with_capacity(self.prefix.len() + payload_len);
        out.extend_from_slice(&self.prefix);
        out[32..36].copy_from_slice(&(payload_len as u32).to_le_bytes());
        for field in &self.fields {
            out.extend_from_slice(field.as_bytes());
            out.push(0);
        }
        out
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn quest_group_round_trip_and_insert() {
        let mut raw = Vec::new();
        raw.extend_from_slice(&4.0f32.to_le_bytes());
        raw.extend_from_slice(&1u32.to_le_bytes());
        raw.extend_from_slice(&10334u32.to_le_bytes());
        raw.extend_from_slice(&[1, 2, 3]);

        let mut group = QuestGroup::from_bytes(&raw).unwrap();
        assert_eq!(group.get(10334), Some([1, 2, 3]));
        assert_eq!(group.insert(10334, [9, 9, 9]), Err(FormatError::DuplicateQuestId(10334)));
        group.insert(10337, [1, 2, 3]).unwrap();

        let encoded = group.to_bytes();
        let reparsed = QuestGroup::from_bytes(&encoded).unwrap();
        assert_eq!(reparsed, group);
        assert_eq!(reparsed.get(10337), Some([1, 2, 3]));
    }

    #[test]
    fn quest_data_round_trip_and_mutations() {
        let mut raw = vec![0u8; 224];
        raw[0..4].copy_from_slice(&203.0f32.to_le_bytes());
        raw[4..8].copy_from_slice(&1u32.to_le_bytes());
        raw[12..16].copy_from_slice(&10334u32.to_le_bytes());
        raw[20] = 16;
        raw[32..34].copy_from_slice(&72u16.to_le_bytes());
        raw[100..102].copy_from_slice(&72u16.to_le_bytes());
        raw[105..108].copy_from_slice(&[22, 22, 16]);
        raw[214..219].copy_from_slice(&[61, 0, 0, 0, 0]);

        let mut data = QuestData::from_bytes(&raw).unwrap();
        assert_eq!(data.quest_id(), 10334);
        assert_eq!(data.main_monsters(), [72, 72]);
        assert_eq!(data.stat_ranks(), [22, 22, 16]);

        data.set_quest_id(10337);
        data.set_main_monsters(108, 108);
        data.set_stat_ranks([24, 26, 20]);
        let mut icons = data.icons();
        icons[0] = 197;
        data.set_icons(icons);

        let reparsed = QuestData::from_bytes(data.as_bytes()).unwrap();
        assert_eq!(reparsed.quest_id(), 10337);
        assert_eq!(reparsed.main_monsters(), [108, 108]);
        assert_eq!(reparsed.stat_ranks(), [24, 26, 20]);
        assert_eq!(reparsed.icons(), [197, 0, 0, 0, 0]);
    }

    #[test]
    fn quest_link_round_trip_and_replace() {
        let mut raw = vec![0u8; 8 + 40];
        raw[0..4].copy_from_slice(&1.0f32.to_le_bytes());
        raw[4..8].copy_from_slice(&2u32.to_le_bytes());
        raw[12..25].copy_from_slice(b"b_m16em072_00");
        raw[32..42].copy_from_slice(b"rem_103340");

        let mut link = QuestLink::from_bytes(&raw).unwrap();
        assert_eq!(link.replace_name("b_m16em072_00", "b_m16em108_00").unwrap(), 1);
        let reparsed = QuestLink::from_bytes(&link.to_bytes()).unwrap();
        assert_eq!(reparsed.entries[0].name().unwrap(), "b_m16em108_00");
        assert_eq!(reparsed.entries[1].name().unwrap(), "rem_103340");
    }

    #[test]
    fn quest_gmd_round_trip_updates_payload_length() {
        let fields = ["title", "client", "summary", "main", "target", "fail", "sub"];
        let body: String = fields.iter().flat_map(|s| [s, "\0"]).collect();
        let label = b"questData_0010334";
        let mut raw = vec![0u8; 41 + label.len()];
        raw[24..28].copy_from_slice(&7u32.to_le_bytes());
        raw[32..36].copy_from_slice(&(body.len() as u32).to_le_bytes());
        raw[36..40].copy_from_slice(&(label.len() as u32).to_le_bytes());
        raw[41..].copy_from_slice(label);
        raw.extend_from_slice(body.as_bytes());

        let mut gmd = QuestGmd::from_bytes(&raw).unwrap();
        gmd.fields[0] = String::from("极吼雷狼龙");
        let encoded = gmd.to_bytes();
        let reparsed = QuestGmd::from_bytes(&encoded).unwrap();
        assert_eq!(reparsed.fields[0], "极吼雷狼龙");
        assert_eq!(reparsed.fields[6], "sub");
    }
}
