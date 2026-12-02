use super::{Program, SELECTORS, Tables, encoding, layout};
use crate::{
    Error,
    emc::{decode_hex, instruction_width},
    error::Span,
};
use alloc::{collections::BTreeMap, format, string::String, vec::Vec};

// Borrow tokens directly from the source. A full species can contain tens of
// thousands of statements; the Switch loader only needs one lookahead token.
#[derive(Clone, Copy)]
struct Reader<'a, 'f> {
    functions: &'f BTreeMap<&'a str, u8>,
    states: &'f BTreeMap<&'a str, u8>,
    source: &'a str,
    rest: &'a str,
    query: Option<super::SpeciesQueries>,
    in_repeat: bool,
}

fn is_identifier(name: &str) -> bool {
    name.starts_with(|c: char| c.is_ascii_alphabetic() || c == '_')
        && name.bytes().all(|b| b.is_ascii_alphanumeric() || b == b'_')
}

fn is_state_ref(token: &str) -> bool {
    token == "state" || token.starts_with("state.")
}

impl<'a> Reader<'a, '_> {
    fn next(&mut self) -> &'a str {
        loop {
            self.rest = self.rest.trim_start();
            if self.rest.starts_with("//") {
                self.rest = self.rest.split_once('\n').map_or("", |(_, tail)| tail);
            } else {
                break;
            }
        }
        let s = self.rest;
        let Some(c) = s.chars().next() else { return "" };
        let len = if c.is_ascii_alphanumeric() || c == '_' {
            s.bytes()
                .take_while(|b| b.is_ascii_alphanumeric() || *b == b'_' || *b == b'.')
                .count()
        } else if ["=>", "==", ">=", "<=", "::"]
            .iter()
            .any(|p| s.starts_with(p))
        {
            2
        } else {
            c.len_utf8()
        };
        let (word, rest) = s.split_at(len);
        self.rest = rest;
        word
    }
    fn peek(&self) -> &'a str {
        let mut copy = *self;
        copy.next()
    }
    fn eat(&mut self, token: &str) -> bool {
        let mut next = *self;
        if next.next() != token {
            return false;
        }
        *self = next;
        true
    }
    fn span(&self) -> Span {
        let consumed = &self.source[..self.source.len() - self.rest.len()];
        Span {
            line: consumed.bytes().filter(|&b| b == b'\n').count() + 1,
            column: consumed.rsplit('\n').next().unwrap_or("").len() + 1,
        }
    }
    fn error(&self, message: impl Into<String>) -> Error {
        Error::at(self.span(), message)
    }
    fn expect(&mut self, token: &str) -> Result<(), Error> {
        if self.eat(token) {
            Ok(())
        } else {
            Err(self.error(format!("expected '{token}', found '{}'", self.peek())))
        }
    }
    fn number(&mut self) -> Result<u32, Error> {
        let s = self.next();
        if let Some(n) = s.strip_prefix("0x") {
            u32::from_str_radix(n, 16)
        } else {
            s.parse()
        }
        .map_err(|_| self.error(format!("expected integer, found '{s}'")))
    }
    fn byte(&mut self) -> Result<u8, Error> {
        u8::try_from(self.number()?).map_err(|_| self.error("operand exceeds one byte"))
    }
    fn enum_byte(&mut self, domain: Option<super::Enum>) -> Result<u8, Error> {
        if domain.is_some_and(|e| e.name == "bool") {
            if self.eat("true") {
                return Ok(1);
            }
            if self.eat("false") {
                return Ok(0);
            }
        }
        if let Some(domain) = domain
            && self.eat(domain.name)
        {
            self.expect("::")?;
            let name = self.next();
            return domain
                .values
                .iter()
                .find(|(_, n)| *n == name)
                .map(|pair| pair.0)
                .ok_or_else(|| self.error(format!("unknown {}::{name}", domain.name)));
        }
        self.byte()
    }
    fn function_header(&mut self, tag: &str) -> Result<(&'a str, Option<u8>), Error> {
        let slot = if tag == "@" {
            self.expect("slot")?;
            self.expect("(")?;
            if self.eat("table") {
                self.expect("=")?;
                if self.byte()? != 1 {
                    return Err(self.error("GU functions use table 1"));
                }
                self.expect(",")?;
                self.expect("index")?;
                self.expect("=")?;
            }
            let slot = self.byte()?;
            self.expect(")")?;
            self.expect("fn")?;
            Some(slot)
        } else {
            None
        };
        let name = self.next();
        if !is_identifier(name)
            || matches!(
                name,
                "fn" | "if"
                    | "else"
                    | "match"
                    | "random"
                    | "repeat"
                    | "break"
                    | "run"
                    | "return"
                    | "end"
                    | "advance"
                    | "native"
                    | "nop"
                    | "area_transfer"
                    | "action"
                    | "state"
                    | "before_cases"
                    | "think"
                    | "events"
                    | "actions"
                    | "self"
                    | "script"
            )
            || super::CONTROLS.iter().any(|(_, keyword)| *keyword == name)
        {
            return Err(self.error(format!("invalid function name '{name}'")));
        }
        self.expect("(")?;
        self.expect(")")?;
        Ok((name, slot))
    }

    // Index top-level declarations without tokenizing every statement twice.
    fn skip_body(&mut self) -> Result<(), Error> {
        let mut depth = 1;
        let mut comment = false;
        let bytes = self.rest.as_bytes();
        for (i, byte) in bytes.iter().enumerate() {
            if comment {
                comment = *byte != b'\n';
                continue;
            }
            match byte {
                b'/' => comment = bytes.get(i + 1) == Some(&b'/'),
                b'{' => depth += 1,
                b'}' => {
                    depth -= 1;
                    if depth == 0 {
                        self.rest = &self.rest[i + 1..];
                        return Ok(());
                    }
                }
                _ => {}
            }
        }
        Err(self.error("unterminated block"))
    }

    fn index_declarations(
        mut self,
        states: &mut BTreeMap<&'a str, u8>,
    ) -> Result<BTreeMap<&'a str, u8>, Error> {
        let mut functions = BTreeMap::new();
        let mut automatic = Vec::new();
        let mut used = [false; 256];
        loop {
            match self.next() {
                "" => break,
                "{" => self.skip_body()?,
                "state" if self.eat("{") => {
                    while !self.eat("}") {
                        let name = self.next();
                        if !is_identifier(name) {
                            return Err(self.error(format!("invalid state alias '{name}'")));
                        }
                        self.expect("=")?;
                        let index = self.byte()?;
                        self.expect(";")?;
                        if states.insert(name, index).is_some() {
                            return Err(self.error(format!("duplicate state alias '{name}'")));
                        }
                    }
                }
                tag @ ("fn" | "@") => {
                    let (name, slot) = self.function_header(tag)?;
                    if functions.insert(name, slot.unwrap_or(0)).is_some() {
                        return Err(self.error(format!("duplicate function '{name}'")));
                    }
                    if functions.len() > used.len() {
                        return Err(self.error("GU supports at most 256 functions"));
                    }
                    if let Some(index) = slot {
                        if core::mem::replace(&mut used[usize::from(index)], true) {
                            return Err(self.error(format!("duplicate function slot {index}")));
                        }
                    } else {
                        automatic.push(name);
                    }
                    self.expect("{")?;
                    self.skip_body()?;
                }
                _ => {}
            }
        }
        let free = (0..=u8::MAX).filter(|i| !used[usize::from(*i)]);
        for (name, slot) in automatic.into_iter().zip(free) {
            functions.insert(name, slot);
        }
        Ok(functions)
    }

    // GU stores this threshold as one integer percent. Work in decimal so a
    // ratio can never silently round into a different native branch.
    fn health_threshold(&mut self) -> Result<u8, Error> {
        let literal = self.next();
        let places = if self.eat("%") { 0 } else { 2 };
        let (whole, fraction) = literal.split_once('.').unwrap_or((literal, ""));
        let invalid =
            || self.error("expected a health ratio encodable in whole percent, e.g. 0.4 or 40%");
        let mut value = whole.parse::<u8>().map_err(|_| invalid())?;
        let fraction = fraction.trim_end_matches('0');
        if fraction.len() > places || !fraction.bytes().all(|digit| digit.is_ascii_digit()) {
            return Err(invalid());
        }
        for digit in fraction
            .bytes()
            .chain(core::iter::repeat(b'0'))
            .take(places)
        {
            value = value
                .checked_mul(10)
                .and_then(|n| n.checked_add(digit - b'0'))
                .ok_or_else(invalid)?;
        }
        Ok(value)
    }
    fn case_value(&mut self, start: &[u8]) -> Result<u8, Error> {
        let op = start[0];
        if op == 0x5f {
            return self.health_threshold();
        }
        if op == 0x6e
            && let Some(&slot) = self.functions.get(self.peek())
        {
            self.next();
            return Ok(slot);
        }
        if super::distance_units(op) {
            let distance = self.number()?;
            if distance % 100 != 0 || distance > 25500 {
                return Err(self.error("native distance must be a multiple of 100 in 0..=25500"));
            }
            return Ok((distance / 100) as u8);
        }
        self.enum_byte(super::case_enum(start, self.query))
    }
    fn state_index(&mut self, token: &str) -> Result<usize, Error> {
        if token == "state" {
            return self.index();
        }
        let name = token
            .strip_prefix("state.")
            .ok_or_else(|| self.error("expected state[N] or state.name"))?;
        self.states
            .get(name)
            .copied()
            .map(usize::from)
            .ok_or_else(|| self.error(format!("unknown state alias '{name}'")))
    }
    fn index(&mut self) -> Result<usize, Error> {
        self.expect("[")?;
        let n = self.byte()?;
        self.expect("]")?;
        Ok(n as usize)
    }
    fn arguments(&mut self, bytes: &mut Vec<u8>, selector: Option<u8>) -> Result<(), Error> {
        self.expect("(")?;
        if !self.eat(")") {
            let start = bytes.len();
            loop {
                let domain = selector.and_then(|op| super::operand_enum(op, bytes.len() - start));
                bytes.push(self.enum_byte(domain)?);
                if self.eat(")") {
                    break;
                }
                self.expect(",")?;
            }
        }
        Ok(())
    }
    fn action(&mut self) -> Result<(u8, u8), Error> {
        let g = self.byte()?;
        self.expect(":")?;
        Ok((g, self.byte()?))
    }

    fn instruction(&self, out: &mut Vec<u8>, bytes: &[u8]) -> Result<(), Error> {
        if instruction_width(bytes) != Some(bytes.len()) {
            return Err(self.error("wrong operand count or unknown native opcode"));
        }
        out.extend(bytes);
        Ok(())
    }
    fn selector(&mut self) -> Result<Vec<u8>, Error> {
        let word = self.next();
        let mut args = Vec::new();
        let op = if matches!(word, "native" | "script.condition" | "script.disabled") {
            self.arguments(&mut args, None)?;
            if args.is_empty() {
                return Err(self.error("native selector requires an opcode"));
            }
            let op = args.remove(0);
            if (word == "script.condition" && !super::SCRIPT_CONDITIONS.contains(&op))
                || (word == "script.disabled" && !super::DISABLED_BLOCKS.contains(&op))
            {
                return Err(self.error(format!("invalid {word} ID {op}")));
            }
            op
        } else {
            let op = SELECTORS
                .iter()
                .find(|(_, name)| *name == word)
                .map(|v| v.0)
                .ok_or_else(|| self.error(format!("unknown EMC selector '{word}'")))?;
            if op == 0x5b {
                args.push(self.index()? as u8);
            } else if !super::is_property(op) {
                self.arguments(&mut args, Some(op))?;
            }
            op
        };
        if !mhgu_sdk::monster::emc::is_block_op(op) || op > 0xa6 {
            return Err(self.error("expected a native block opcode"));
        }
        let mut start = alloc::vec![op, 0];
        start.extend(args);
        if instruction_width(&start) != Some(start.len()) {
            return Err(self.error("wrong selector operands"));
        }
        Ok(start)
    }

    fn statements(
        &mut self,
        table: usize,
        aliases: &BTreeMap<&str, (u8, u8)>,
        depth: usize,
        out: &mut Vec<u8>,
    ) -> Result<(), Error> {
        self.expect("{")?;
        if depth > 128 {
            return Err(self.error("EM block nesting exceeds 128"));
        }
        while !self.eat("}") {
            let name = self.next();
            match name {
                "if" => {
                    let invert = self.eat("!");
                    let query_test = self.peek() == "self.query";
                    let start = self.selector()?;
                    let op = start[0];
                    out.extend_from_slice(&start);
                    if matches!(self.peek(), "==" | ">=" | "<=") {
                        if Some(self.next()) != super::comparison(op) {
                            return Err(self.error("comparison has no exact native EMC encoding"));
                        }
                        out.extend([op, 1, self.case_value(&start)?]);
                    } else if query_test {
                        out.extend([op, 1, 1]);
                    }
                    let body = out.len();
                    self.statements(table, aliases, depth + 1, out)?;
                    if invert {
                        let negative = out.split_off(body);
                        if self.eat("else") {
                            self.statements(table, aliases, depth + 1, out)?;
                        }
                        out.extend([op, 2]);
                        out.extend(negative);
                    } else if self.eat("else") {
                        out.extend([op, 2]);
                        self.statements(table, aliases, depth + 1, out)?;
                    }
                    out.extend([op, 0xff]);
                }
                "area_transfer" => {
                    out.extend([5, 0]);
                    self.statements(table, aliases, depth + 1, out)?;
                    out.extend([5, 0xff]);
                }
                "repeat" => {
                    let mode = self.enum_byte(Some(super::REPEAT))?;
                    let count = self.byte()?;
                    out.extend([0x31, 0, mode, count]);
                    let outer = self.in_repeat;
                    self.in_repeat = true;
                    self.statements(table, aliases, depth + 1, out)?;
                    self.in_repeat = outer;
                    out.extend([0x31, 0xff]);
                }
                "random" | "match" => {
                    let start = if name == "random" {
                        alloc::vec![if self.eat("saved_roll") { 0x4a } else { 2 }, 0]
                    } else {
                        self.selector()?
                    };
                    let op = start[0];
                    out.extend_from_slice(&start);
                    self.expect("{")?;
                    if self.eat("before_cases") {
                        self.statements(table, aliases, depth + 1, out)?;
                    }
                    while !self.eat("}") {
                        if self.eat("else") {
                            out.extend([op, 2]);
                        } else {
                            if let Some(cmp @ ("<=" | ">=")) = super::comparison(op) {
                                self.expect(cmp)?;
                            }
                            let mut arm = alloc::vec![op, 1];
                            if op == 0x79 && self.eat("mask") {
                                self.expect("(")?;
                                let mask = u16::try_from(self.number()?)
                                    .map_err(|_| self.error("expected 16-bit mask"))?;
                                self.expect(")")?;
                                arm.extend(mask.to_be_bytes());
                            } else if self.peek() == "(" {
                                self.arguments(&mut arm, None)?;
                            } else {
                                arm.push(self.case_value(&start)?);
                            }
                            if matches!(op, 2 | 0x4a) {
                                self.expect("%")?;
                            }
                            self.instruction(out, &arm)?;
                        }
                        self.expect("=>")?;
                        if self.peek() == "{" {
                            self.statements(table, aliases, depth + 1, out)?;
                        } else {
                            let cmd = self.next();
                            self.command(cmd, table, aliases, out)?;
                        }
                    }
                    out.extend([op, 0xff]);
                }
                "" => return Err(self.error("unterminated EM script")),
                _ => self.command(name, table, aliases, out)?,
            }
        }
        Ok(())
    }

    fn command(
        &mut self,
        name: &str,
        table: usize,
        aliases: &BTreeMap<&str, (u8, u8)>,
        out: &mut Vec<u8>,
    ) -> Result<(), Error> {
        match name {
            "action" => {
                self.expect("[")?;
                let (g, s) = self.action()?;
                self.expect("]")?;
                self.expect("(")?;
                self.expect(")")?;
                out.extend([0, g, s]);
            }
            _ if name.starts_with("actions.") => {
                let &(g, s) = aliases
                    .get(&name[8..])
                    .ok_or_else(|| self.error("unknown action alias"))?;
                self.expect("(")?;
                self.expect(")")?;
                out.extend([0, g, s]);
            }
            "run" => match self.next() {
                target if is_state_ref(target) => {
                    if table != 0 {
                        return Err(self.error("run state is only available in think states"));
                    }
                    out.extend([0x20, self.state_index(target)? as u8]);
                }
                "area_route" if self.peek() == ";" => out.extend([0x9e, 0, 0]),
                "area_route" => out.extend([0x9e, self.byte()?, self.byte()?]),
                _ => return Err(self.error("expected state or area_route after run")),
            },
            "self.script_vars" => {
                let index = self.index()? as u8;
                self.expect("=")?;
                out.extend([0x5a, index, self.byte()?]);
            }
            "script.state_parameter" | "script.repeat_counter" | "script.local_value" => {
                let op = match name {
                    "script.state_parameter" => 0x3c,
                    "script.repeat_counter" => 0x60,
                    _ => 0x64,
                };
                self.expect("=")?;
                out.extend([op, self.byte()?]);
            }
            "advance" if table != 0 => out.extend([0x20, self.byte()?]),
            "break" if self.in_repeat => out.extend([0x31, 3]),
            "break" => return Err(self.error("break requires an enclosing repeat block")),
            "nop" => {
                let op = if self.peek() == "[" {
                    self.index()? as u8
                } else {
                    0x39
                };
                if !super::NOPS.contains(&op) {
                    return Err(self.error("expected a GU no-op encoding"));
                }
                let start = out.len();
                out.push(op);
                if self.peek() == "(" {
                    self.arguments(out, None)?;
                }
                if instruction_width(&out[start..]) != Some(out.len() - start) {
                    return Err(self.error("wrong no-op operands"));
                }
            }
            _ if let Some(&(op, _)) = super::CONTROLS.iter().find(|p| p.1 == name) => {
                out.push(op);
                for _ in 0..crate::emc::operands(op) {
                    out.push(self.byte()?);
                }
            }
            "return" if table == 1 => out.push(0xff),
            "end" => out.push(0xff),
            _ if let Some(&slot) = self.functions.get(name) => {
                self.expect("(")?;
                self.expect(")")?;
                out.extend([0x14, slot]);
            }
            _ => {
                let start = out.len();
                if !matches!(name, "native" | "script.command") {
                    let op = super::COMMANDS
                        .iter()
                        .find(|&&(_, n)| n == name)
                        .map(|p| p.0)
                        .ok_or_else(|| {
                            self.error(format!("unknown command '{name}' for table {table}"))
                        })?;
                    out.push(op);
                }
                let opcode = out.get(start).copied();
                self.arguments(out, opcode)?;
                if name == "script.command"
                    && !out
                        .get(start)
                        .is_some_and(|op| super::SCRIPT_COMMANDS.contains(op))
                {
                    return Err(self.error("unknown script.command ID"));
                }
                if instruction_width(&out[start..]) != Some(out.len() - start) {
                    return Err(self.error("wrong operand count or unknown native opcode"));
                }
            }
        }
        self.expect(";")
    }
}

pub(super) fn compile(source: &str) -> Result<Program, Error> {
    let mut r = Reader {
        functions: &BTreeMap::new(),
        states: &BTreeMap::new(),
        source,
        rest: source,
        query: None,
        in_repeat: false,
    };
    r.expect("version")?;
    r.expect("1")?;
    r.expect(";")?;
    r.expect("species")?;
    let kind = u16::try_from(r.number()?).map_err(|_| r.error("species ID exceeds u16"))?;
    r.expect(";")?;
    r.query = super::species_queries(kind);
    let mut states = BTreeMap::new();
    let functions = r.index_declarations(&mut states)?;
    let mut r = Reader {
        functions: &functions,
        states: &states,
        ..r
    };
    let mut aliases = BTreeMap::new();
    let mut slots = BTreeMap::new();
    let mut template = None;
    let mut encodings = BTreeMap::new();
    while r.peek() != "" {
        let tag = r.next();
        match tag {
            "fn" | "@" => {
                let (name, _) = r.function_header(tag)?;
                let mut script = Vec::new();
                r.statements(1, &aliases, 0, &mut script)?;
                script.push(0xff);
                let slot = functions
                    .get(name)
                    .ok_or_else(|| r.error("unindexed function declaration"))?;
                slots.insert((1, usize::from(*slot)), script);
            }
            "state" if r.eat("{") => r.skip_body()?,
            tag if matches!(tag, "think" | "events") || is_state_ref(tag) => {
                let block = matches!(tag, "think" | "events");
                if block {
                    r.expect("{")?;
                }
                loop {
                    if block && r.eat("}") {
                        break;
                    }
                    let entry = if block { r.next() } else { tag };
                    let (table, index) = if tag == "events" {
                        let (table, default) = crate::event_entry_id(entry)
                            .ok_or_else(|| r.error(format!("unknown event '{entry}'")))?;
                        let index = if r.peek() == "[" {
                            r.index()?
                        } else {
                            usize::from(default)
                        };
                        (table, index)
                    } else {
                        (0, r.state_index(entry)?)
                    };
                    r.eat("=>");
                    let mut script = Vec::new();
                    r.statements(table as usize, &aliases, 0, &mut script)?;
                    script.push(0xff);
                    if slots.insert((table, index), script).is_some() {
                        return Err(r.error("duplicate script slot"));
                    }
                    if !block {
                        break;
                    }
                }
            }
            "actions" => {
                r.expect("{")?;
                while !r.eat("}") {
                    let name = r.next();
                    r.expect("=")?;
                    let id = r.action()?;
                    r.expect(";")?;
                    if aliases.insert(name, id).is_some() {
                        return Err(r.error("duplicate action alias"));
                    }
                }
            }
            "encoding" => {
                r.expect("{")?;
                while !r.eat("}") {
                    r.expect("else_nops")?;
                    let key = (r.byte()?, usize::from(r.byte()?));
                    if key.0 >= 21 {
                        return Err(r.error("invalid script table"));
                    }
                    let fingerprint = r.number()?;
                    let mut runs = Vec::new();
                    r.expect("{")?;
                    while !r.eat("}") {
                        let offset = r.number()? as usize;
                        let mut bytes = Vec::new();
                        decode_hex(r.next(), &mut bytes)?;
                        if bytes.is_empty() || !encoding::only_nops(&bytes) {
                            return Err(r.error("expected complete no-op instructions"));
                        }
                        if runs.last().is_some_and(|(last, _)| *last >= offset) {
                            return Err(r.error("expected increasing else encoding offsets"));
                        }
                        runs.push((offset, bytes));
                        r.expect(";")?;
                    }
                    if encodings
                        .insert(key, encoding::ElseEncoding { fingerprint, runs })
                        .is_some()
                    {
                        return Err(r.error("duplicate else encoding for script slot"));
                    }
                }
            }
            "layout" => {
                if template.is_some() {
                    return Err(r.error("duplicate layout"));
                }
                let mut bytes = Vec::new();
                r.expect("{")?;
                while !r.eat("}") {
                    match r.next() {
                        "bytes" => decode_hex(r.next(), &mut bytes)?,
                        "zeros" => {
                            let n = r.number()? as usize;
                            let end = bytes
                                .len()
                                .checked_add(n)
                                .ok_or_else(|| r.error("invalid layout size"))?;
                            if end > 16 * 1024 * 1024 {
                                return Err(r.error("layout exceeds 16 MiB"));
                            }
                            bytes.resize(end, 0);
                        }
                        _ => return Err(r.error("expected layout bytes or zeros")),
                    }
                    r.expect(";")?;
                }
                template = Some(bytes);
            }
            _ => return Err(r.error(format!("unexpected top-level '{tag}'"))),
        }
    }
    let mut tables: Tables = Default::default();
    for ((table, index), mut bytes) in slots {
        if let Some(encoding) = encodings.remove(&(table, index)) {
            encoding.restore(&mut bytes)?;
        }
        if table == 1 {
            tables[1].resize_with(index, || alloc::vec![0xff]);
        }
        let table = &mut tables[usize::from(table)];
        if table.len() != index {
            return Err(
                r.error("missing script slot; declare an empty block for a native end-only slot")
            );
        }
        table.push(bytes);
    }
    let image = match template {
        Some(bytes) => layout::restore(bytes, &tables)?,
        None => layout::pack(&tables)?,
    };
    Ok(Program { kind, image })
}
