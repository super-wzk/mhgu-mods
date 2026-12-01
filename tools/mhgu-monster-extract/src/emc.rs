//! Full decoder for MHGU `rEnemyCmd` (`*_cmdtbl`, `"EMC\0"`) inside enemy `.arc` archives.
//!
//! Uses the exact 167-entry opcode length table (`byte_1732C8C` from `mhgu/main.elf`)
//! to parse `tbl0` / `tbl1` scripts into structured trees, decode condition opcodes,
//! merge duplicate-weight `choose` branches, and emit block-structured `.mbh` rules.

use flate2::read::ZlibDecoder;
use mhgu_sdk::monster::ActionId;
use std::{
    collections::{BTreeMap, BTreeSet},
    fmt::Write as _,
    fs,
    io::Read,
    path::{Path, PathBuf},
};

/// Exact `byte_1732C8C[0x00..=0xA6]` opcode descriptor table from MHGU 1.4 `main.elf`.
/// - Bit 7 clear (`0x00..=0x7F`): fixed-length command with `v` operand bytes (`1 + v` total).
/// - Bit 7 set (`0x80..=0xFF`): structured block opcode with sub-opcodes `0x00`, `0x01`, `0x02`, `0xFF`.
const EMC_LEN_TABLE: [u8; 0xA7] = [
    0x02, 0x04, 0x80, 0x02, 0x01, 0x80, 0x02, 0x80, // 0x00..0x07
    0x80, 0x80, 0x80, 0x81, 0x80, 0x00, 0x80, 0x03, // 0x08..0x0F
    0x00, 0x81, 0x80, 0x81, 0x01, 0x80, 0x81, 0x80, // 0x10..0x17
    0x81, 0x00, 0x01, 0x06, 0x80, 0x82, 0x01, 0x80, // 0x18..0x1F
    0x01, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, // 0x20..0x27
    0x80, 0x80, 0x80, 0x01, 0x03, 0x01, 0x81, 0x01, // 0x28..0x2F
    0x00, 0x82, 0x80, 0x81, 0x82, 0x80, 0x02, 0x00, // 0x30..0x37
    0x80, 0x00, 0x80, 0x80, 0x01, 0x80, 0x80, 0x80, // 0x38..0x3F
    0x80, 0x81, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, // 0x40..0x47
    0x00, 0x80, 0x80, 0x83, 0x82, 0x01, 0x80, 0x00, // 0x48..0x4F
    0x80, 0x80, 0x80, 0x80, 0x80, 0x01, 0x80, 0x81, // 0x50..0x57
    0x81, 0x80, 0x02, 0x81, 0x80, 0x00, 0x80, 0x80, // 0x58..0x5F
    0x01, 0x80, 0x81, 0x80, 0x01, 0x80, 0x80, 0x80, // 0x60..0x67
    0x80, 0x80, 0x80, 0x00, 0x83, 0x81, 0x80, 0x81, // 0x68..0x6F
    0x81, 0x82, 0x81, 0x81, 0x81, 0x81, 0x81, 0x82, // 0x70..0x77
    0x82, 0x90, 0x81, 0x80, 0x80, 0x81, 0x81, 0x03, // 0x78..0x7F
    0x80, 0x03, 0x81, 0x80, 0x82, 0x80, 0x80, 0x80, // 0x80..0x87
    0x00, 0x81, 0x80, 0x80, 0x80, 0x00, 0x80, 0x81, // 0x88..0x8F
    0x80, 0x80, 0x80, 0x81, 0x02, 0x02, 0x02, 0x01, // 0x90..0x97
    0x80, 0x02, 0x02, 0x80, 0x80, 0x80, 0x02, 0x02, // 0x98..0x9F
    0x02, 0x01, 0x80, 0x02, 0x00, 0x01, 0x00,       // 0xA0..0xA6
];

#[inline]
fn is_block_op(op: u8) -> bool {
    usize::from(op) < EMC_LEN_TABLE.len() && (EMC_LEN_TABLE[usize::from(op)] & 0x80) != 0
}

fn insn_len(buf: &[u8], i: usize) -> Option<usize> {
    let op = *buf.get(i)?;
    if op == 0xFF {
        return Some(1);
    }
    let desc = *EMC_LEN_TABLE.get(usize::from(op))?;
    if (desc & 0x80) == 0 {
        return Some(1 + usize::from(desc));
    }
    let sub = *buf.get(i + 1).unwrap_or(&0xFF);
    let op_bytes = match sub {
        0 => usize::from((desc.wrapping_add(1)) & 0x0F),
        1 => match desc & 0xF0 {
            0x90 => 3,
            0xA0 => 4,
            0xB0 => 5,
            _ => 2,
        },
        _ => 1,
    };
    Some(1 + op_bytes)
}

#[derive(Clone, Copy, Debug, PartialEq, Eq, PartialOrd, Ord)]
pub enum EmcState {
    Normal,
    Enraged,
    Fatigued,
}

#[derive(Clone, Debug, PartialEq, Eq, PartialOrd, Ord)]
pub struct EmcCond {
    pub quest_rank_ge: Option<u8>,
    pub dist_band: Option<u8>,
    pub dist_max: Option<u16>,
    pub state: Option<EmcState>,
    pub extra_conds: Vec<String>,
}

#[derive(Clone, Debug, PartialEq, Eq, PartialOrd, Ord)]
pub struct EmcThink {
    pub tbl_id: u8,
    pub state_idx: usize,
    pub cond: EmcCond,
    pub unmapped_guards: Vec<String>,
    /// Merged `(weight_pct, action_sequence)`
    pub choices: Vec<(u8, Vec<ActionId>)>,
    pub non_action_pct: u8,
}

#[derive(Clone, Debug, PartialEq, Eq, PartialOrd, Ord)]
pub struct EmcCombo {
    pub cond: EmcCond,
    pub prev: ActionId,
    pub next: ActionId,
}

#[derive(Clone, Debug)]
enum EmcNode {
    Cond {
        op: u8,
        header: Vec<u8>,
        cases: Vec<(Vec<u8>, Vec<EmcNode>)>,
        then_body: Vec<EmcNode>,
        else_body: Vec<EmcNode>,
    },
    Choose {
        branches: Vec<(u8, Vec<EmcNode>)>,
    },
    Action(ActionId),
    Macro(u8),
    Cmd,
}

/// Resolve `MHGU_ROMFS` from CLI flag, environment variable, or `.env` in `cwd`.
pub fn resolve_romfs(cli: Option<&Path>, cwd: &Path) -> Option<PathBuf> {
    if let Some(p) = cli {
        return Some(cwd.join(p));
    }
    if let Some(val) = std::env::var_os("MHGU_ROMFS")
        && !val.is_empty()
    {
        return Some(PathBuf::from(val));
    }
    let env_file = cwd.join(".env");
    if let Ok(text) = fs::read_to_string(env_file) {
        for line in text.lines() {
            let line = line.trim();
            if line.starts_with('#') || line.is_empty() {
                continue;
            }
            if let Some(rest) = line.strip_prefix("MHGU_ROMFS=") {
                let val = rest.trim().trim_matches('"').trim_matches('\'');
                if !val.is_empty() {
                    return Some(PathBuf::from(val));
                }
            }
        }
    }
    None
}

/// Read and decompress `enemy\cmd_tbl\<name>_cmdtbl` from `<romfs>/nativeNX/arc/enemy/<name>.arc`.
pub fn read_cmdtbl(romfs: &Path, class_name: &str) -> Result<Option<Vec<u8>>, String> {
    let stem = class_name
        .strip_prefix('u')
        .unwrap_or(class_name)
        .to_ascii_lowercase();
    let arc_path = romfs
        .join("nativeNX/arc/enemy")
        .join(format!("{stem}.arc"));
    let Ok(arc) = fs::read(&arc_path) else {
        return Ok(None);
    };
    if arc.len() < 12 || &arc[0..4] != b"ARC\x00" {
        return Err(format!("{}: invalid ARC header", arc_path.display()));
    }
    let count = u16::from_le_bytes([arc[6], arc[7]]) as usize;
    for i in 0..count {
        let off = 12 + i * 80;
        if off + 80 > arc.len() {
            break;
        }
        let name_bytes = &arc[off..off + 64];
        let end = name_bytes.iter().position(|&b| b == 0).unwrap_or(64);
        let name = std::str::from_utf8(&name_bytes[..end]).unwrap_or("");
        if !name.to_ascii_lowercase().ends_with("_cmdtbl") {
            continue;
        }
        let csize = u32::from_le_bytes(arc[off + 68..off + 72].try_into().unwrap()) as usize;
        let foff = u32::from_le_bytes(arc[off + 76..off + 80].try_into().unwrap()) as usize;
        if foff.checked_add(csize).is_none_or(|e| e > arc.len()) {
            return Err(format!("{}: truncated cmdtbl entry", arc_path.display()));
        }
        let mut dec = ZlibDecoder::new(&arc[foff..foff + csize]);
        let mut out = Vec::new();
        dec.read_to_end(&mut out)
            .map_err(|e| format!("{}: zlib decompress failed: {e}", arc_path.display()))?;
        if out.len() < 16 || &out[0..4] != b"EMC\x00" {
            return Err(format!("{}: invalid EMC header", arc_path.display()));
        }
        return Ok(Some(out));
    }
    Ok(None)
}

pub fn extract_emc(emc: &[u8]) -> (Vec<EmcThink>, Vec<EmcCombo>) {
    if emc.len() < 16 + 21 * 16 {
        return (Vec::new(), Vec::new());
    }
    let tbl1 = read_table(emc, 1);

    let mut thinks = BTreeSet::new();
    let mut combos = BTreeSet::new();

    for tbl_id in std::iter::once(0u8).chain(2..=20u8) {
        let tbl = read_table(emc, usize::from(tbl_id));
        for (state_idx, script) in tbl.iter().enumerate() {
            let mut i = 0;
            let nodes = parse_emc_block(script, &mut i, None);
            let ctx = EmcCond {
                quest_rank_ge: None,
                dist_band: None,
                dist_max: None,
                state: None,
                extra_conds: Vec::new(),
            };
            collect_from_nodes(
                &nodes,
                tbl_id,
                state_idx,
                &tbl1,
                &ctx,
                &[],
                &mut thinks,
                &mut combos,
            );
        }
    }

    (thinks.into_iter().collect(), combos.into_iter().collect())
}

fn read_table(emc: &[u8], idx: usize) -> Vec<&[u8]> {
    let hdr = 16 + idx * 16;
    if hdr + 16 > emc.len() {
        return Vec::new();
    }
    let cnt = u32::from_le_bytes(emc[hdr..hdr + 4].try_into().unwrap()) as usize;
    let toff = u32::from_le_bytes(emc[hdr + 4..hdr + 8].try_into().unwrap()) as usize;
    let mut out = Vec::with_capacity(cnt);
    for k in 0..cnt {
        let row = toff + k * 16;
        if row + 16 > emc.len() {
            break;
        }
        let size = u32::from_le_bytes(emc[row..row + 4].try_into().unwrap()) as usize;
        let eoff = u32::from_le_bytes(emc[row + 4..row + 8].try_into().unwrap()) as usize;
        if eoff.checked_add(size).is_some_and(|e| e <= emc.len()) {
            out.push(&emc[eoff..eoff + size]);
        }
    }
    out
}

fn parse_emc_block(buf: &[u8], i: &mut usize, stop_op: Option<u8>) -> Vec<EmcNode> {
    let mut out = Vec::new();
    while *i < buf.len() {
        let op = buf[*i];
        if op == 0xFF {
            *i += 1;
            if stop_op.is_none() {
                continue;
            }
            break;
        }
        if let Some(stop) = stop_op
            && op == stop
            && matches!(buf.get(*i + 1).copied(), Some(0x01 | 0x02 | 0xFF))
        {
            break;
        }
        let Some(len) = insn_len(buf, *i) else {
            *i += 1;
            continue;
        };
        if *i + len > buf.len() {
            break;
        }
        if is_block_op(op) {
            let sub = buf.get(*i + 1).copied().unwrap_or(0xFF);
            if sub == 0x00 {
                let header = buf[*i + 2..*i + len].to_vec();
                *i += len;
                if op == 0x02 {
                    let mut branches = Vec::new();
                    while *i < buf.len() {
                        if buf[*i] == 0x02 && buf.get(*i + 1).copied() == Some(0x01) {
                            let blen = insn_len(buf, *i).unwrap_or(3);
                            let w = buf.get(*i + 2).copied().unwrap_or(0);
                            *i += blen.min(buf.len() - *i);
                            let body = parse_emc_block(buf, i, Some(0x02));
                            branches.push((w, body));
                        } else if buf[*i] == 0x02 && buf.get(*i + 1).copied() == Some(0x02) {
                            let blen = insn_len(buf, *i).unwrap_or(2);
                            *i += blen.min(buf.len() - *i);
                            let _ = parse_emc_block(buf, i, Some(0x02));
                        } else if buf[*i] == 0x02 && buf.get(*i + 1).copied() == Some(0xFF) {
                            *i += 2.min(buf.len() - *i);
                            break;
                        } else {
                            break;
                        }
                    }
                    out.push(EmcNode::Choose { branches });
                } else {
                    let then_body = parse_emc_block(buf, i, Some(op));
                    let mut cases = Vec::new();
                    while *i < buf.len() && buf[*i] == op && buf.get(*i + 1).copied() == Some(0x01)
                    {
                        let clen = insn_len(buf, *i).unwrap_or(3);
                        let args = buf[*i + 2..(*i + clen).min(buf.len())].to_vec();
                        *i += clen.min(buf.len() - *i);
                        let body = parse_emc_block(buf, i, Some(op));
                        cases.push((args, body));
                    }
                    let mut else_body = Vec::new();
                    if *i < buf.len() && buf[*i] == op && buf.get(*i + 1).copied() == Some(0x02) {
                        let elen = insn_len(buf, *i).unwrap_or(2);
                        *i += elen.min(buf.len() - *i);
                        else_body = parse_emc_block(buf, i, Some(op));
                    }
                    if *i < buf.len() && buf[*i] == op && buf.get(*i + 1).copied() == Some(0xFF) {
                        *i += 2.min(buf.len() - *i);
                    }
                    out.push(EmcNode::Cond {
                        op,
                        header,
                        cases,
                        then_body,
                        else_body,
                    });
                }
                continue;
            }
            // Orphan sub-op (should not happen in well-formed scripts)
            *i += len;
            continue;
        }

        match op {
            0x00 if len >= 3 => {
                out.push(EmcNode::Action(ActionId::new(buf[*i + 1], buf[*i + 2])));
            }
            0x14 if len >= 2 => {
                out.push(EmcNode::Macro(buf[*i + 1]));
            }
            _ => {
                out.push(EmcNode::Cmd);
            }
        }
        *i += len;
    }
    out
}

fn describe_unmapped_cond(op: u8, header: &[u8], case_args: Option<&[u8]>, negated: bool) -> String {
    let prefix = if negated { "!" } else { "" };
    match (op, case_args) {
        (0x6f, Some([val, ..])) => format!("mode == {val}"),
        (0x6f, None) => format!("{prefix}mode_check"),
        (0x4b, _) => format!("{prefix}target_check({:02x?})", header),
        (0x0a, Some([val, ..])) => format!("ai_phase == {val}"),
        (0x0c, Some([val, ..])) => format!("move_mode == {val}"),
        (0x6d, Some([val, ..])) => format!("target_kind == {val}"),
        (0x65, Some([val, ..])) => format!("cond_65 == {val}"),
        (0x57, Some([val, ..])) => format!("cond_57 == {val}"),
        (0x11, _) => format!("{prefix}has_target({})", header.first().copied().unwrap_or(0)),
        (0x1d, _) => format!("{prefix}target_angle(slot={})", header.first().copied().unwrap_or(0)),
        (0x73, Some([t, ..])) => format!("target_dy <= {}", u16::from(*t) * 100),
        (0x74, Some([t, ..])) => format!("target_ground_h <= {}", u16::from(*t) * 100),
        (0x82, Some([t, ..])) => format!("self_ground_h <= {}", u16::from(*t) * 100),
        (0x75, _) => format!("{prefix}actor_flags(0x{:02x})", header.first().copied().unwrap_or(0)),
        (0x76, _) => format!("{prefix}status_flags(0x{:02x})", header.first().copied().unwrap_or(0)),
        (0x7e, _) => format!("{prefix}part_state({})", header.first().copied().unwrap_or(0)),
        (0x79, Some(args)) => format!("mask_79({:02x?})", args),
        (0x4e, _) => format!("{prefix}no_pending_4e"),
        (0x68, _) => format!("{prefix}status_1319_bit0"),
        (0x83, _) => format!("{prefix}actor_flag_4200_bit6"),
        (0x85, _) => format!("{prefix}post_fatigue_1304_eq2"),
        (0x87, _) => format!("{prefix}target_same_area_valid_ground"),
        (0x90, _) => format!("{prefix}target_player_state_2a702c"),
        (0x9b, _) => format!("{prefix}actor_46880_nz"),
        (_, Some(args)) => format!("emc_{op:02x}({:02x?})", args),
        (_, None) => format!("{prefix}emc_{op:02x}"),
    }
}

fn format_move_mode(v: u8) -> String {
    match v {
        0 => "MoveMode::Ground".to_owned(),
        1 => "MoveMode::Air".to_owned(),
        2 => "MoveMode::Float".to_owned(),
        3 => "MoveMode::Hover".to_owned(),
        4 => "MoveMode::Submerged".to_owned(),
        5 => "MoveMode::Wall".to_owned(),
        6 => "MoveMode::Ceiling".to_owned(),
        _ => v.to_string(),
    }
}

fn format_target_kind(v: u8) -> String {
    match v {
        0 => "TargetKind::None".to_owned(),
        1 => "TargetKind::Player".to_owned(),
        2 => "TargetKind::Monster".to_owned(),
        _ => v.to_string(),
    }
}

fn format_quest_rank(v: u8) -> String {
    match v {
        0 => "QuestRank::Low".to_owned(),
        1 => "QuestRank::High".to_owned(),
        2 => "QuestRank::Arena".to_owned(),
        3 => "QuestRank::G".to_owned(),
        _ => v.to_string(),
    }
}

fn apply_cond_case(
    op: u8,
    case_args: &[u8],
    ctx: &EmcCond,
    guards: &[String],
) -> (EmcCond, Vec<String>) {
    let mut next_ctx = ctx.clone();
    let mut next_guards = guards.to_vec();
    match (op, case_args.first().copied()) {
        (0x6a, Some(rank)) => next_ctx.quest_rank_ge = Some(rank),
        (0x0b, Some(band)) => next_ctx.dist_band = Some(band),
        (0x16 | 0x58, Some(t)) => next_ctx.dist_max = Some(u16::from(t) * 100),
        (0x77, Some(0)) => next_ctx.state = Some(EmcState::Normal),
        (0x77, Some(1)) => next_ctx.state = Some(EmcState::Enraged),
        (0x77, Some(2)) => next_ctx.state = Some(EmcState::Fatigued),
        (0x6f, Some(val)) => next_ctx.extra_conds.push(format!("self.emc_mode == {val}")),
        (0x0c, Some(val)) => next_ctx.extra_conds.push(format!("self.move_mode == {}", format_move_mode(val))),
        (0x6d, Some(val)) => next_ctx.extra_conds.push(format!("self.target_kind == {}", format_target_kind(val))),
        (0x29, Some(val)) => next_ctx.extra_conds.push(format!("quest.map == {val}")),
        (0x73, Some(t)) => next_ctx.extra_conds.push(format!("self.target_dy() <= {}", u16::from(t) * 100)),
        (0x82, Some(t)) => next_ctx.extra_conds.push(format!("self.ground_height() <= {}", u16::from(t) * 100)),
        _ => next_guards.push(describe_unmapped_cond(op, &[], Some(case_args), false)),
    }
    (next_ctx, next_guards)
}

fn apply_cond_cases_else(
    op: u8,
    cases: &[(Vec<u8>, Vec<EmcNode>)],
    ctx: &EmcCond,
    guards: &[String],
) -> (EmcCond, Vec<String>) {
    let mut next_ctx = ctx.clone();
    let mut next_guards = guards.to_vec();
    let vals: Vec<u8> = cases
        .iter()
        .filter_map(|(args, _)| args.first().copied())
        .collect();
    match op {
        0x6a => {
            if let Some(&min_r) = vals.iter().min() {
                next_ctx.extra_conds.push(format!("quest.rank < {}", format_quest_rank(min_r)));
            }
        }
        0x0b => {
            if let Some(&max_b) = vals.iter().max() {
                let thresh = match max_b {
                    0 => 300,
                    1 => 650,
                    _ => 1200,
                };
                next_ctx.extra_conds.push(format!("self.target_distance() > {thresh}"));
            }
        }
        0x16 | 0x58 => {
            if let Some(&max_t) = vals.iter().max() {
                next_ctx.extra_conds.push(format!("self.target_distance() > {}", u16::from(max_t) * 100));
            }
        }
        0x73 => {
            if let Some(&max_t) = vals.iter().max() {
                next_ctx.extra_conds.push(format!("self.target_dy() > {}", u16::from(max_t) * 100));
            }
        }
        0x82 => {
            if let Some(&max_t) = vals.iter().max() {
                next_ctx.extra_conds.push(format!("self.ground_height() > {}", u16::from(max_t) * 100));
            }
        }
        0x0c => {
            for v in vals {
                next_ctx.extra_conds.push(format!("self.move_mode != {}", format_move_mode(v)));
            }
        }
        0x6f => {
            for v in vals {
                next_ctx.extra_conds.push(format!("self.emc_mode != {v}"));
            }
        }
        0x6d => {
            for v in vals {
                next_ctx.extra_conds.push(format!("self.target_kind != {}", format_target_kind(v)));
            }
        }
        0x29 => {
            for v in vals {
                next_ctx.extra_conds.push(format!("quest.map != {v}"));
            }
        }
        0x77 => {
            for v in vals {
                match v {
                    0 => next_ctx.extra_conds.push("self.enraged".to_owned()),
                    1 => next_ctx.extra_conds.push("!self.enraged".to_owned()),
                    2 => next_ctx.extra_conds.push("!self.fatigued".to_owned()),
                    _ => {}
                }
            }
        }
        _ => next_guards.push(format!("else_{op:02x}")),
    }
    (next_ctx, next_guards)
}

fn apply_cond_two_way(
    op: u8,
    header: &[u8],
    is_else: bool,
    ctx: &EmcCond,
    guards: &[String],
) -> (EmcCond, Vec<String>) {
    let mut next_ctx = ctx.clone();
    let mut next_guards = guards.to_vec();
    let prefix = if is_else { "!" } else { "" };
    match op {
        0x1c => {
            next_ctx.state = Some(if is_else {
                EmcState::Normal
            } else {
                EmcState::Fatigued
            });
        }
        0x24 => {
            next_ctx.state = Some(if is_else {
                EmcState::Normal
            } else {
                EmcState::Enraged
            });
        }
        0x11 => {
            let slot = header.first().copied().unwrap_or(0);
            if slot == 0 {
                next_ctx.extra_conds.push(format!("{prefix}self.has_target()"));
            } else if slot < 8 {
                next_ctx.extra_conds.push(format!("{prefix}self.has_target_slot({slot})"));
            } else {
                next_guards.push(describe_unmapped_cond(op, header, None, is_else));
            }
        }
        0x1d => {
            let slot = header.first().copied().unwrap_or(0);
            let raw_deg = header.get(1).copied().unwrap_or(0);
            let deg = ((u32::from(raw_deg) * 360 + 128) / 256).min(180);
            if slot == 0 {
                if is_else {
                    next_ctx.extra_conds.push(format!("self.target_angle() > {deg}"));
                } else {
                    next_ctx.extra_conds.push(format!("self.target_angle() <= {deg}"));
                }
            } else {
                next_guards.push(describe_unmapped_cond(op, header, None, is_else));
            }
        }
        0x75 => {
            let mask = header.first().copied().unwrap_or(0);
            if mask.count_ones() == 1 {
                let bit = mask.trailing_zeros();
                next_ctx.extra_conds.push(format!("{prefix}self.actor_flag({bit})"));
            } else {
                next_guards.push(describe_unmapped_cond(op, header, None, is_else));
            }
        }
        0x76 => {
            let mask = header.first().copied().unwrap_or(0);
            if mask.count_ones() == 1 {
                let bit = mask.trailing_zeros();
                next_ctx.extra_conds.push(format!("{prefix}self.status_flag({bit})"));
            } else {
                next_guards.push(describe_unmapped_cond(op, header, None, is_else));
            }
        }
        0x83 => {
            next_ctx.extra_conds.push(format!("{prefix}self.actor_flag(6)"));
        }
        _ => next_guards.push(describe_unmapped_cond(op, header, None, is_else)),
    }
    (next_ctx, next_guards)
}

fn collect_from_nodes(
    nodes: &[EmcNode],
    tbl_id: u8,
    state_idx: usize,
    tbl1: &[&[u8]],
    ctx: &EmcCond,
    guards: &[String],
    thinks: &mut BTreeSet<EmcThink>,
    combos: &mut BTreeSet<EmcCombo>,
) {
    for node in nodes {
        match node {
            EmcNode::Cond {
                op,
                header,
                cases,
                then_body,
                else_body,
            } => {
                if !then_body.is_empty() {
                    let (nctx, nguards) = apply_cond_two_way(*op, header, false, ctx, guards);
                    collect_from_nodes(then_body, tbl_id, state_idx, tbl1, &nctx, &nguards, thinks, combos);
                }
                for (args, body) in cases {
                    let (nctx, nguards) = apply_cond_case(*op, args, ctx, guards);
                    collect_from_nodes(body, tbl_id, state_idx, tbl1, &nctx, &nguards, thinks, combos);
                }
                if !else_body.is_empty() {
                    let (nctx, nguards) = if cases.is_empty() {
                        apply_cond_two_way(*op, header, true, ctx, guards)
                    } else {
                        apply_cond_cases_else(*op, cases, ctx, guards)
                    };
                    collect_from_nodes(else_body, tbl_id, state_idx, tbl1, &nctx, &nguards, thinks, combos);
                }
            }
            EmcNode::Choose { branches } => {
                let mut merged: Vec<(u8, Vec<ActionId>)> = Vec::new();
                let mut total_raw_w = 0u16;
                for (w, body) in branches {
                    if *w == 0 {
                        continue;
                    }
                    total_raw_w += u16::from(*w);
                    let mut seq = Vec::new();
                    collect_actions_in_branch(body, tbl1, 0, &mut seq);
                    if !seq.is_empty() {
                        if let Some(existing) = merged.iter_mut().find(|(_, s)| *s == seq) {
                            existing.0 = existing.0.saturating_add(*w);
                        } else {
                            merged.push((*w, seq));
                        }
                    }
                }
                if !merged.is_empty() {
                    let mut total_w = 0u16;
                    let mut choices = Vec::new();
                    for (w, seq) in merged {
                        if total_w + u16::from(w) <= 100 {
                            total_w += u16::from(w);
                            choices.push((w, seq));
                        }
                    }
                    let non_action_pct = total_raw_w.min(100).saturating_sub(total_w) as u8;
                    if !choices.is_empty() {
                        thinks.insert(EmcThink {
                            tbl_id,
                            state_idx,
                            cond: ctx.clone(),
                            unmapped_guards: guards.to_vec(),
                            choices,
                            non_action_pct,
                        });
                    }
                }
            }
            EmcNode::Action(act) => {
                if act.group > 0 && act.group < 32 {
                    thinks.insert(EmcThink {
                        tbl_id,
                        state_idx,
                        cond: ctx.clone(),
                        unmapped_guards: guards.to_vec(),
                        choices: vec![(100, vec![*act])],
                        non_action_pct: 0,
                    });
                }
            }
            EmcNode::Macro(idx) => {
                if !matches!(idx, 0x71 | 0x1e)
                    && let Some(&sub) = tbl1.get(usize::from(*idx))
                {
                    let mut i = 0;
                    let sub_nodes = parse_emc_block(sub, &mut i, None);
                    collect_from_nodes(&sub_nodes, tbl_id, state_idx, tbl1, ctx, guards, thinks, combos);
                }
            }
            EmcNode::Cmd => {}
        }
    }
}

fn collect_actions_in_branch(
    nodes: &[EmcNode],
    tbl1: &[&[u8]],
    depth: u8,
    out: &mut Vec<ActionId>,
) {
    if depth > 4 {
        return;
    }
    for node in nodes {
        match node {
            EmcNode::Action(act) => {
                if act.group > 0 && act.group < 32 {
                    out.push(*act);
                }
            }
            EmcNode::Macro(idx) => {
                if !matches!(idx, 0x71 | 0x1e)
                    && let Some(&sub) = tbl1.get(usize::from(*idx))
                {
                    let mut i = 0;
                    let sub_nodes = parse_emc_block(sub, &mut i, None);
                    collect_actions_in_branch(&sub_nodes, tbl1, depth + 1, out);
                }
            }
            EmcNode::Cond {
                then_body,
                cases,
                else_body,
                ..
            } => {
                collect_actions_in_branch(then_body, tbl1, depth + 1, out);
                for (_, body) in cases {
                    collect_actions_in_branch(body, tbl1, depth + 1, out);
                }
                collect_actions_in_branch(else_body, tbl1, depth + 1, out);
            }
            EmcNode::Choose { .. } | EmcNode::Cmd => {}
        }
    }
}

fn format_dist_band(band: u8) -> &'static str {
    match band {
        0 => "self.target_distance().between(0, 300)",
        1 => "self.target_distance().between(300, 650)",
        2 => "self.target_distance().between(650, 1200)",
        _ => "self.target_distance() > 1200",
    }
}

fn format_state(state: EmcState) -> &'static str {
    match state {
        EmcState::Normal => "!self.enraged",
        EmcState::Enraged => "self.enraged",
        EmcState::Fatigued => "self.fatigued",
    }
}

fn format_emc_cond(cond: &EmcCond) -> String {
    let mut parts = Vec::new();
    if let Some(r) = cond.quest_rank_ge {
        parts.push(format!("quest.rank >= {}", format_quest_rank(r)));
    }
    if let Some(band) = cond.dist_band {
        parts.push(format_dist_band(band).to_owned());
    }
    if let Some(max_d) = cond.dist_max {
        parts.push(format!("self.target_distance() <= {max_d}"));
    }
    if let Some(state) = cond.state {
        parts.push(format_state(state).to_owned());
    }
    for extra in &cond.extra_conds {
        parts.push(extra.clone());
    }
    parts.join(" && ")
}

fn push_indent(out: &mut String, depth: usize, commented: bool) {
    if commented {
        out.push_str("// ");
    }
    for _ in 0..depth {
        out.push_str("    ");
    }
}

fn format_think_body(out: &mut String, think: &EmcThink, base_depth: usize) {
    let mut depth = base_depth;
    let cond_str = format_emc_cond(&think.cond);
    if !cond_str.is_empty() {
        push_indent(out, depth, false);
        let _ = writeln!(out, "if {cond_str} {{");
        depth += 1;
    }
    if think.choices.len() == 1 && think.choices[0].0 == 100 {
        let (_, seq) = &think.choices[0];
        for act in seq {
            push_indent(out, depth, false);
            let _ = writeln!(out, "action[{}:{}]();", act.group, act.slot);
        }
    } else {
        push_indent(out, depth, false);
        out.push_str("choose {\n");
        for (w, seq) in &think.choices {
            push_indent(out, depth + 1, false);
            if seq.len() == 1 {
                let act = seq[0];
                let _ = writeln!(out, "{w:>2}% => action[{}:{}]();", act.group, act.slot);
            } else {
                let calls = seq
                    .iter()
                    .map(|a| format!("action[{}:{}]();", a.group, a.slot))
                    .collect::<Vec<_>>()
                    .join(" ");
                let _ = writeln!(out, "{w:>2}% => {{ {calls} }}");
            }
        }
        if think.non_action_pct > 0 {
            push_indent(out, depth + 1, false);
            let _ = writeln!(out, "{:>2}% => nop;", think.non_action_pct);
        }
        push_indent(out, depth, false);
        out.push_str("}\n");
    }
    if !cond_str.is_empty() {
        depth -= 1;
        push_indent(out, depth, false);
        out.push_str("}\n");
    }
}

pub fn format_emc_rules(thinks: &[EmcThink], _combos: &[EmcCombo]) -> String {
    let mut out = String::new();

    let mut by_main: BTreeMap<usize, Vec<&EmcThink>> = BTreeMap::new();
    let mut by_event: BTreeMap<(u8, usize), Vec<&EmcThink>> = BTreeMap::new();
    for t in thinks {
        if t.state_idx >= 255 {
            continue;
        }
        if t.tbl_id == 0 {
            by_main.entry(t.state_idx).or_default().push(t);
        } else {
            by_event.entry((t.tbl_id, t.state_idx)).or_default().push(t);
        }
    }

    if !by_main.is_empty() {
        out.push_str("think {\n");
        for (state_idx, tbl_thinks) in by_main {
            let _ = writeln!(out, "    state[{state_idx}] => {{");
            for think in tbl_thinks {
                format_think_body(&mut out, think, 2);
            }
            out.push_str("    }\n");
        }
        out.push_str("}\n\n");
    }

    if !by_event.is_empty() {
        out.push_str("events {\n");
        for ((tbl_id, state_idx), tbl_thinks) in by_event {
            if let Some(exact) = mhgu_monster_dsl::event_entry_name(tbl_id, state_idx as u8) {
                let _ = writeln!(out, "    {exact} => {{");
            } else {
                let name = mhgu_monster_dsl::event_table_name(tbl_id)
                    .map(ToOwned::to_owned)
                    .unwrap_or_else(|| format!("event[{tbl_id}]"));
                let _ = writeln!(out, "    {name}[{state_idx}] => {{");
            }
            for think in tbl_thinks {
                format_think_body(&mut out, think, 2);
            }
            out.push_str("    }\n");
        }
        out.push_str("}\n\n");
    }

    out
}
