use super::{SELECTORS, Tables, encoding, layout};
use crate::{
    Error,
    emc::{ImageLayout, hex, instruction_width},
};
use alloc::{collections::BTreeMap, format, string::String, vec::Vec};
use core::{fmt::Write, ops::Range};
use mhgu_sdk::monster::emc::is_block_op;

struct Block {
    start: usize,
    arms: Vec<usize>,
    close: usize,
}

// Pair markers by opcode and nesting. Unpaired or irregular markers remain
// individual native instructions so the writer cannot invent control flow.
fn blocks(script: &[u8]) -> BTreeMap<usize, Block> {
    let mut result = BTreeMap::new();
    let mut stack: Vec<Block> = Vec::new();
    let mut pc = 0;
    while pc < script.len() {
        let op = script[pc];
        if is_block_op(op) {
            match script[pc + 1] {
                0 => stack.push(Block {
                    start: pc,
                    arms: Vec::new(),
                    close: 0,
                }),
                1 | 2 | 255 if stack.last().is_some_and(|b| script[b.start] == op) => {
                    if script[pc + 1] == 255 {
                        let mut block = stack.pop().unwrap();
                        block.close = pc;
                        result.insert(block.start, block);
                    } else {
                        stack.last_mut().unwrap().arms.push(pc);
                    }
                }
                _ => {}
            }
        }
        pc += instruction_width(&script[pc..]).unwrap();
    }
    result
}

fn indent(out: &mut String, depth: usize) {
    for _ in 0..depth {
        out.push_str("    ");
    }
}
fn args(out: &mut String, bytes: &[u8]) {
    out.push('(');
    for (i, b) in bytes.iter().enumerate() {
        if i > 0 {
            out.push_str(", ");
        }
        write!(out, "{b}").unwrap();
    }
    out.push(')');
}
fn case_value(
    out: &mut String,
    start: &[u8],
    value: u8,
    query: Option<super::SpeciesQueries>,
    function_count: usize,
) {
    let op = start[0];
    if op == 0x6e && usize::from(value) < function_count {
        write!(out, "func_{value}").unwrap();
    } else if op == 0x5f {
        write!(out, "{value}%").unwrap();
    } else if super::distance_units(op) {
        write!(out, "{}", 100 * u32::from(value)).unwrap();
    } else {
        enum_byte(out, super::case_enum(start, query), value);
    }
}
fn enum_byte(out: &mut String, domain: Option<super::Enum>, value: u8) {
    if let Some(domain) = domain
        && let Some((_, name)) = domain.values.iter().find(|(v, _)| *v == value)
    {
        if domain.name != "bool" {
            write!(out, "{}::", domain.name).unwrap();
        }
        out.push_str(name);
    } else {
        write!(out, "{value}").unwrap();
    }
}
fn named_args(out: &mut String, op: u8, bytes: &[u8]) {
    out.push('(');
    for (i, &b) in bytes.iter().enumerate() {
        if i > 0 {
            out.push_str(", ");
        }
        enum_byte(out, super::operand_enum(op, i), b);
    }
    out.push(')');
}
fn selector(op: u8, params: &[u8]) -> String {
    let mut text = String::new();
    if let Some((_, name)) = SELECTORS.iter().find(|(code, _)| *code == op) {
        text.push_str(name);
        if op == 0x5b {
            write!(text, "[{}]", params[0]).unwrap();
        } else if !super::is_property(op) {
            named_args(&mut text, op, params);
        }
    } else {
        if super::SCRIPT_CONDITIONS.contains(&op) {
            write!(text, "script.condition({op}").unwrap();
        } else if super::DISABLED_BLOCKS.contains(&op) {
            write!(text, "script.disabled({op}").unwrap();
        } else {
            write!(text, "native(0x{op:02x}").unwrap();
        }
        for b in params {
            write!(text, ", {b}").unwrap();
        }
        text.push(')');
    }
    text
}

struct Script<'a> {
    bytes: &'a [u8],
    blocks: BTreeMap<usize, Block>,
    table: usize,
    function_count: usize,
    query: Option<super::SpeciesQueries>,
}
impl Script<'_> {
    fn insn(&self, pc: usize) -> &[u8] {
        let s = &self.bytes[pc..];
        &s[..instruction_width(s).unwrap()]
    }
    fn command(&self, pc: usize, in_repeat: bool, out: &mut String) {
        let b = self.insn(pc);
        let op = b[0];
        match b {
            [0, g, s] => write!(out, "action[{g}:{s}]()").unwrap(),
            [0xff] if self.table == 1 => out.push_str("return"),
            [0xff] => out.push_str("end"),
            [0x14, slot] => write!(out, "func_{slot}()").unwrap(),
            [0x20, slot] if self.table == 0 => write!(out, "run state[{slot}]").unwrap(),
            [0x20, operand] => write!(out, "advance {operand}").unwrap(),
            [0x3c, value] => write!(out, "script.state_parameter = {value}").unwrap(),
            [0x5a, index, value] => write!(out, "self.script_vars[{index}] = {value}").unwrap(),
            [0x60, value] => write!(out, "script.repeat_counter = {value}").unwrap(),
            [0x64, value] => write!(out, "script.local_value = {value}").unwrap(),
            [0x9e, 0, 0] => out.push_str("run area_route"),
            [0x9e, a, b] => write!(out, "run area_route {a} {b}").unwrap(),
            [0x31, 3] if in_repeat => out.push_str("break"),
            _ if super::NOPS.contains(&op) => {
                out.push_str("nop");
                if op != 0x39 {
                    write!(out, "[0x{op:02x}]").unwrap();
                }
                if b.len() > 1 {
                    args(out, &b[1..]);
                }
            }
            _ if let Some(&(_, name)) = super::CONTROLS.iter().find(|p| p.0 == op) => {
                out.push_str(name);
                for operand in &b[1..] {
                    write!(out, " {operand}").unwrap();
                }
            }
            _ if let Some(&(_, name)) = super::COMMANDS.iter().find(|&&(code, _)| code == op) => {
                out.push_str(name);
                named_args(out, op, &b[1..]);
            }
            _ => {
                if super::SCRIPT_COMMANDS.contains(&op) {
                    write!(out, "script.command({op}").unwrap();
                } else {
                    write!(out, "native(0x{op:02x}").unwrap();
                }
                for n in &b[1..] {
                    write!(out, ", {n}").unwrap();
                }
                out.push(')');
            }
        }
        out.push_str(";\n");
    }

    fn body(
        &self,
        mut pc: usize,
        end: usize,
        depth: usize,
        in_repeat: bool,
        out: &mut String,
        omitted: &mut Vec<Range<usize>>,
    ) {
        while pc < end {
            if let Some(b) = self.blocks.get(&pc)
                && b.close < end
                && depth < 110
                && self.structured(b, depth, in_repeat, out, omitted)
            {
                pc = b.close + 2;
            } else {
                indent(out, depth);
                self.command(pc, in_repeat, out);
                pc += self.insn(pc).len();
            }
        }
    }

    fn structured(
        &self,
        b: &Block,
        depth: usize,
        in_repeat: bool,
        out: &mut String,
        omitted: &mut Vec<Range<usize>>,
    ) -> bool {
        let start = self.insn(b.start);
        let op = start[0];
        let body = b.start + start.len();
        if op == 5 && b.arms.is_empty() {
            indent(out, depth);
            out.push_str("area_transfer {\n");
            self.body(body, b.close, depth + 1, in_repeat, out, omitted);
            indent(out, depth);
            out.push_str("}\n");
            return true;
        }
        if op == 0x31 {
            if !b.arms.is_empty() {
                return false;
            }
            indent(out, depth);
            out.push_str("repeat ");
            enum_byte(out, Some(super::REPEAT), start[2]);
            writeln!(out, " {} {{", start[3]).unwrap();
            self.body(body, b.close, depth + 1, true, out, omitted);
            indent(out, depth);
            out.push_str("}\n");
            return true;
        }
        let first = b.arms.first().copied().unwrap_or(b.close);
        let cases = b
            .arms
            .iter()
            .take_while(|&&pc| self.bytes[pc + 1] == 1)
            .count();
        let has_else = cases != b.arms.len();
        let simple_arms = !has_else || b.arms.len() == cases + 1;
        let cond = selector(op, &start[2..]);
        let compare = cases == 1 && body == first && super::comparison(op).is_some();
        // A bare query condition encodes an explicit case 1. Keep a block
        // without a case in match form, including any code before its labels.
        let query_test = op == 0x6f && compare && self.insn(first)[2] == 1;
        if simple_arms && ((cases == 0 && !matches!(op, 2 | 0x4a | 0x6f)) || compare) {
            let yes = if compare {
                first + self.insn(first).len()
            } else {
                body
            };
            let stop = if has_else { b.arms[cases] } else { b.close };
            let invert = has_else && yes == stop && (!compare || query_test);
            indent(out, depth);
            write!(out, "if {}{cond}", if invert { "!" } else { "" }).unwrap();
            if compare && !query_test {
                write!(out, " {} ", super::comparison(op).unwrap()).unwrap();
                case_value(
                    out,
                    start,
                    self.insn(first)[2],
                    self.query,
                    self.function_count,
                );
            }
            out.push_str(" {");
            let (begin, end) = if invert {
                (stop + 2, b.close)
            } else {
                (yes, stop)
            };
            if begin < end {
                out.push('\n');
                self.body(begin, end, depth + 1, in_repeat, out, omitted);
                indent(out, depth);
            }
            out.push('}');
            if has_else && !invert {
                out.push_str(" else {");
                if stop + 2 < b.close {
                    out.push('\n');
                    self.body(stop + 2, b.close, depth + 1, in_repeat, out, omitted);
                    indent(out, depth);
                }
                out.push('}');
            }
            out.push('\n');
            return true;
        }
        indent(out, depth);
        if matches!(op, 2 | 0x4a) {
            out.push_str(if op == 2 {
                "random {\n"
            } else {
                "random saved_roll {\n"
            });
        } else {
            writeln!(out, "match {cond} {{").unwrap();
        }
        if body < first {
            indent(out, depth + 1);
            out.push_str("before_cases {\n");
            self.body(body, first, depth + 2, in_repeat, out, omitted);
            indent(out, depth + 1);
            out.push_str("}\n");
        }
        for (i, &pc) in b.arms.iter().enumerate() {
            let marker = self.insn(pc);
            indent(out, depth + 1);
            if marker[1] == 2 {
                out.push_str("else");
            } else {
                if let Some(cmp @ ("<=" | ">=")) = super::comparison(op) {
                    out.push_str(cmp);
                    out.push(' ');
                }
                if op == 0x79 && marker.len() == 4 {
                    write!(
                        out,
                        "mask(0x{:04x})",
                        u16::from_be_bytes([marker[2], marker[3]])
                    )
                    .unwrap();
                } else if marker.len() == 3 {
                    case_value(out, start, marker[2], self.query, self.function_count);
                } else {
                    args(out, &marker[2..]);
                }
                if matches!(op, 2 | 0x4a) {
                    out.push('%');
                }
            }
            let from = pc + marker.len();
            let to = b.arms.get(i + 1).copied().unwrap_or(b.close);
            if marker[1] == 2 && encoding::only_nops(&self.bytes[from..to]) {
                if from < to {
                    omitted.push(from..to);
                }
                out.push_str(" => {}\n");
                continue;
            }
            if from < to && from + self.insn(from).len() == to && !is_block_op(self.bytes[from]) {
                out.push_str(" => ");
                self.command(from, in_repeat, out);
            } else {
                out.push_str(" => {\n");
                self.body(from, to, depth + 2, in_repeat, out, omitted);
                indent(out, depth + 1);
                out.push_str("}\n");
            }
        }
        indent(out, depth);
        out.push_str("}\n");
        true
    }
}

pub(super) fn decompile(
    kind: u16,
    image: &[u8],
    query: Option<super::SpeciesQueries>,
) -> Result<String, Error> {
    let dir = ImageLayout::read(image)?;
    let tables: Tables = core::array::from_fn(|id| {
        dir.slots[id]
            .iter()
            .map(|range| image[range.clone()].to_vec())
            .collect()
    });
    let mut out = format!("version 1;\nspecies {kind};\n");
    let mut encodings = String::new();
    for (id, slots) in tables.iter().enumerate() {
        if slots.is_empty() {
            continue;
        }
        out.push('\n');
        if id != 1 {
            out.push_str(if id == 0 { "think {\n" } else { "events {\n" });
        }
        for (idx, bytes) in slots.iter().enumerate() {
            let depth = usize::from(id != 1);
            if id == 1 {
                writeln!(out, "@slot({idx})").unwrap();
                write!(out, "fn func_{idx}() {{").unwrap();
            } else {
                let tag = if id == 0 {
                    "state"
                } else {
                    crate::event_table_name(id as u8).unwrap()
                };
                indent(&mut out, depth);
                write!(out, "{tag}[{idx}] {{").unwrap();
            }
            if bytes.len() > 1 {
                out.push('\n');
                let script = Script {
                    bytes,
                    blocks: blocks(bytes),
                    table: id,
                    function_count: tables[1].len(),
                    query,
                };
                let mut omitted = Vec::new();
                script.body(0, bytes.len() - 1, depth + 1, false, &mut out, &mut omitted);
                if !omitted.is_empty() {
                    let mut compact = Vec::with_capacity(bytes.len());
                    let mut runs = String::new();
                    let mut last = 0;
                    for range in omitted {
                        compact.extend_from_slice(&bytes[last..range.start]);
                        writeln!(
                            runs,
                            "        {} {};",
                            compact.len(),
                            hex(&bytes[range.clone()])
                        )
                        .unwrap();
                        last = range.end;
                    }
                    compact.extend_from_slice(&bytes[last..]);
                    writeln!(
                        encodings,
                        "    else_nops {id} {idx} 0x{:08x} {{",
                        encoding::fingerprint(&compact)
                    )
                    .unwrap();
                    encodings.push_str(&runs);
                    encodings.push_str("    }\n");
                }
                indent(&mut out, depth);
            }
            out.push_str("}\n");
        }
        if id != 1 {
            out.push_str("}\n");
        }
    }
    if !encodings.is_empty() {
        out.push_str("\nencoding {\n");
        out.push_str(&encodings);
        out.push_str("}\n");
    }
    // Stock files use canonical packing. For custom directories keep reserved
    // words, shared ranges and padding without embedding a second script copy.
    if layout::pack(&tables)? != image {
        let mut template = image.to_vec();
        for range in dir.slots.iter().flatten() {
            template[range.clone()].fill(0);
        }
        template[..352].copy_from_slice(&image[..352]);
        for (i, slots) in dir.slots.iter().enumerate() {
            let start = dir.directories[i];
            let rows = start..start + slots.len() * 16;
            template[rows.clone()].copy_from_slice(&image[rows]);
        }
        out.push_str("\nlayout {\n");
        let mut pos = 0;
        while pos < template.len() {
            let zeros = template[pos..].iter().take_while(|&&b| b == 0).count();
            if zeros >= 8 {
                writeln!(out, "    zeros {zeros};").unwrap();
                pos += zeros;
            } else {
                let start = pos;
                while pos < template.len()
                    && pos - start < 64
                    && !template[pos..].starts_with(&[0; 8])
                {
                    pos += 1;
                }
                writeln!(out, "    bytes {};", &hex(&template[start..pos])).unwrap();
            }
        }
        out.push_str("}\n");
    }
    Ok(out)
}
