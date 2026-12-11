//! Lower the Vita distance/weighted-selector family and its action macros to GU EMC.
use anyhow::{Context, Result, bail, ensure};
use std::{
    collections::{BTreeMap, BTreeSet},
    io::Write,
    path::Path,
    process::Command,
};

pub(super) const ACTION_GROUP: u8 = 3;
pub(super) const FIRST_SLOT: u8 = 128;

fn word(data: &[u8], i: usize) -> Result<u32> {
    Ok(u32::from_le_bytes(
        data.get(i..)
            .and_then(|s| s.get(..4))
            .context("truncated word")?
            .try_into()?,
    ))
}

pub(super) struct Vita<'a>(Vec<(u32, &'a [u8])>);
impl<'a> Vita<'a> {
    pub(super) fn new(elf: &'a [u8]) -> Result<Self> {
        ensure!(elf.starts_with(b"\x7fELF\x01\x01"), "expected Vita ELF32");
        let short = |at| -> Result<usize> {
            Ok(u16::from_le_bytes(elf.get(at..at + 2).context("ELF header")?.try_into()?) as usize)
        };
        let mut segments = Vec::new();
        for i in 0..short(44)? {
            let row = word(elf, 28)? as usize + i * short(42)?;
            if word(elf, row)? != 1 {
                continue;
            }
            let off = word(elf, row + 4)? as usize;
            segments.push((
                word(elf, row + 8)?,
                elf.get(off..off + word(elf, row + 16)? as usize)
                    .context("ELF segment")?,
            ));
        }
        Ok(Self(segments))
    }
    pub(super) fn at(&self, addr: u32) -> Result<&'a [u8]> {
        self.0
            .iter()
            .find_map(|(base, s)| {
                s.get(addr.checked_sub(*base)? as usize..)
                    .filter(|p| !p.is_empty())
            })
            .context("address outside Vita image")
    }
    pub(super) fn ptr(&self, addr: u32) -> Result<u32> {
        word(self.at(addr)?, 0)
    }
}

fn take(s: &mut &[u8]) -> Result<u8> {
    let (&b, tail) = s.split_first().context("truncated FZ script")?;
    *s = tail;
    Ok(b)
}
fn expect(s: &mut &[u8], bytes: &[u8]) -> Result<()> {
    *s = s.strip_prefix(bytes).with_context(|| {
        format!(
            "expected FZ bytes {bytes:02x?}, found {:02x?}",
            &s[..s.len().min(bytes.len())]
        )
    })?;
    Ok(())
}

// Reserve private GU group-3 slots for the FZ requests handled by the content plugin.
fn leaf(mut s: &[u8], mut emit: impl FnMut(u8, u8, &mut Vec<u8>) -> Result<()>) -> Result<Vec<u8>> {
    let mut out = Vec::new();
    loop {
        match take(&mut s)? {
            5 => {
                let group = take(&mut s)?;
                let slot = take(&mut s)?;
                expect(&mut s, &[0])?;
                emit(group, slot, &mut out)?;
            }
            0x22 => match take(&mut s)? {
                0 => out.extend([0x58, 0, 0, 0x58, 1, take(&mut s)?]),
                1 => out.extend([0x58, 2]),
                2 => out.extend([0x58, 255]),
                x => bail!("unknown FZ distance case {x}"),
            },
            255 => {
                expect(&mut s, &[2])?;
                out.push(255);
                return Ok(out);
            }
            op => bail!("unmapped FZ leaf opcode {op:02x}"),
        }
    }
}

pub(super) fn encode(groups: &[Vec<Vec<u8>>]) -> Result<Vec<u8>> {
    fn write(data: &mut [u8], off: usize, n: usize) -> Result<()> {
        data[off..off + 4].copy_from_slice(&u32::try_from(n)?.to_le_bytes());
        Ok(())
    }
    let mut data = vec![0; 16 + 21 * 16];
    data[..8].copy_from_slice(b"EMC\0\x04\x08\x12\x20");
    write(&mut data, 8, 21)?;
    for (i, group) in groups.iter().enumerate() {
        let table = data.len();
        write(&mut data, 16 + i * 16, group.len())?;
        write(&mut data, 20 + i * 16, table)?;
        data.resize(table + 16 * group.len(), 0);
        for (j, script) in group.iter().enumerate() {
            let start = data.len();
            write(&mut data, table + j * 16, script.len())?;
            write(&mut data, table + j * 16 + 4, start)?;
            data.extend(script);
            data.resize(data.len().next_multiple_of(16), 0);
        }
    }
    Ok(data)
}

pub(super) type Motion = (u16, u32, u8, u8);
#[derive(Clone, PartialEq, Eq)]
pub(super) struct Binding {
    pub motion: Motion,
    pub source: Option<(u8, u8)>,
    pub handoff: u32,
}

// GU 85814 takes a fresh u16 modulo 100. Residues 0..35 have 656
// preimages apiece, residues 36..99 have 655. Divide each uniform range
// independently. At the root the four leftover residues each select a group
// of eight FZ buckets. The only further splits are 8 -> 2 -> direct call.
fn weighted_selector(out: &mut Vec<u8>, buckets: &[u8]) {
    if buckets.iter().all(|slot| *slot == buckets[0]) {
        out.extend([0x14, buckets[0]]);
        return;
    }
    out.extend([0x02, 0]);
    for residues in [36, 64] {
        let per_bucket = residues / buckets.len();
        for equal in buckets.chunk_by(|a, b| a == b) {
            out.extend([0x02, 1, (per_bucket * equal.len()) as u8, 0x14, equal[0]]);
        }
        let remainder = residues % buckets.len();
        if remainder != 0 {
            for subset in buckets.chunks_exact(buckets.len() / remainder) {
                out.extend([0x02, 1, 1]);
                weighted_selector(out, subset);
            }
        }
    }
    out.extend([0x02, 255]);
}

pub(super) fn convert(
    emd: &[u8],
    elf: &Path,
    python: &Path,
    profile: &super::Behavior,
    source_macros: &mut Vec<u8>,
) -> Result<(Vec<u8>, Vec<Binding>)> {
    let bytes = std::fs::read(elf)?;
    let vita = Vita::new(&bytes)?;
    let ai = word(emd, 36)? as usize;
    let a = word(emd, ai + 4 * profile.selector)? as usize;
    let mut script = emd.get(a..).context("invalid EMD selector offset")?;
    let mut groups = vec![Vec::new(); 21];
    groups[0] = vec![vec![255]; 4];
    let mut macros = BTreeMap::new();
    // 816ABB2E reads +2740, populated by the XYZ norm in 8100612E.
    let mut body = vec![0x16, 0, 0];
    expect(&mut script, &[0x83, 0])?;
    let bands = take(&mut script)?;
    ensure!(
        (1..=4).contains(&bands),
        "unsupported number of distance thresholds"
    );
    let distances = vita.at(profile.distances)?;
    for band in 1..=bands + 1 {
        expect(&mut script, &[0x83, band, 0x80, 0])?;
        if band <= bands {
            let distance = f32::from_bits(word(distances, 4 * usize::from(band - 1))?);
            ensure!(
                distance > 0. && distance <= 25500. && distance % 100. == 0.,
                "unrepresentable FZ distance"
            );
            body.extend([0x16, 1, (distance / 100.) as u8]);
        } else {
            body.extend([0x16, 2]);
        }
        // FZ refreshes +1096 on local action changes (8182BB80). This
        // selector reads it once per decision. GU 02 draws on each visit;
        // 4A would reuse the area/pursuit roll across whole combat macros.
        let choices = take(&mut script)?;
        let mut buckets = Vec::with_capacity(32);
        for choice in 1..=choices {
            expect(&mut script, &[0x80, choice])?;
            let weight = usize::from(take(&mut script)?);
            ensure!(buckets.len() + weight <= 32, "unsupported FZ weight");
            expect(&mut script, &[0x82, 3])?;
            let slot = take(&mut script)?;
            let next = macros.len();
            let gu_slot = *macros.entry(slot).or_insert_with(|| next);
            buckets.resize(buckets.len() + weight, u8::try_from(gu_slot)?);
        }
        ensure!(buckets.len() == 32, "incomplete FZ weight band");
        expect(&mut script, &[0x80, 255])?;
        weighted_selector(&mut body, &buckets);
    }
    expect(&mut script, &[0x83, 255, 255, 1])?;
    body.extend([0x16, 255, 255]);
    ensure!(groups[0].len() > 3, "missing GU state 3");
    groups[0][3] = body;
    let table = vita.ptr(profile.ai_descriptor + 18 * 4)?;
    let mut leaves = BTreeMap::new();
    let mut requests = BTreeSet::from([(0u8, 0u8)]);
    if let Some(priority) = profile.selector_action {
        requests.insert(priority);
    }
    for &slot in macros.keys() {
        let source = vita.at(vita.ptr(table + 4 * u32::from(slot))?)?;
        leaf(source, |g, s, _| {
            requests.insert((g, s));
            Ok(())
        })
        .with_context(|| format!("action script {slot}"))?;
        leaves.insert(slot, source);
    }
    let mut cmd = Command::new(python);
    cmd.arg("-c")
        .arg(include_str!("../trace_actions.py"))
        .arg(elf)
        .args(
            [
                u32::from(profile.source),
                u32::from(profile.variant),
                profile.actor_vtable,
                profile.motion_table,
            ]
            .map(|n| n.to_string()),
        );
    cmd.args(requests.iter().map(|(g, s)| format!("{g}:{s}")));
    for (g, s) in &profile.directional_actions {
        ensure!(requests.contains(&(*g, *s)), "unused directional action");
        cmd.arg("--directional").arg(format!("{g}:{s}"));
    }
    for (offset, value) in &profile.initial_actor_bytes {
        cmd.arg("--actor-byte").arg(format!("{offset}={value}"));
    }
    if profile.allow_partial_traces {
        cmd.arg("--allow-partial");
    }
    let mut child = cmd
        .stdin(std::process::Stdio::piped())
        .stdout(std::process::Stdio::piped())
        .stderr(std::process::Stdio::inherit())
        .spawn()
        .context("start Python with Unicorn 2")?;
    // The fixture relocates the EMD parameter tables read by the Vita handlers.
    let sent = child.stdin.take().context("trace stdin")?.write_all(emd);
    let result = child.wait_with_output()?;
    ensure!(result.status.success(), "Vita action trace failed");
    sent.context("send decoded EMD to action tracer")?;
    let mut sequence = BTreeMap::new();
    let mut motions = Vec::new();
    let mut lines: Vec<_> = std::str::from_utf8(&result.stdout)?.lines().collect();
    if let Some(priority) = profile.selector_action {
        let key = format!("{}:{} ", priority.0, priority.1);
        lines.sort_by_key(|line| line.starts_with(&key));
    }
    lines.sort_by_key(|s| s.starts_with("right/"));
    let mut traces = Vec::new();
    for line in lines {
        let right = line.strip_prefix("right/");
        let line = right.unwrap_or(line);
        let mut items = line.split_whitespace();
        let (g, s) = items
            .next()
            .context("empty trace")?
            .split_once(':')
            .context("invalid action")?;
        let id = (g.parse::<u8>()?, s.parse::<u8>()?);
        let source = profile.runtime_actions.contains(&id).then_some(id);
        let mut steps = Vec::new();
        for item in items {
            let fields = item.split(':').collect::<Vec<_>>();
            let [clip, start, incoming, outgoing, handoff] = fields.as_slice() else {
                bail!("invalid traced motion {item}");
            };
            let pair = (
                clip.parse()?,
                start.parse()?,
                incoming.parse()?,
                outgoing.parse()?,
            );
            let binding = Binding {
                motion: pair,
                source,
                handoff: handoff.parse()?,
            };
            // Keep the original private slots for the first use of each pose.
            // Additional continuations for the same pose get their own slots.
            if !motions
                .iter()
                .any(|m: &Binding| m.motion == pair && m.source == source)
            {
                motions.push(binding.clone());
            }
            steps.push(binding);
        }
        ensure!(
            steps.last().is_some_and(|b| b.handoff == 0),
            "missing continuation"
        );
        traces.push((id, right.is_some(), steps));
    }
    for (id, right, steps) in traces {
        let mut code = Vec::new();
        for binding in steps {
            let slot = motions
                .iter()
                .position(|m| m == &binding)
                .unwrap_or_else(|| {
                    motions.push(binding);
                    motions.len() - 1
                });
            code.extend([
                0,
                ACTION_GROUP,
                FIRST_SLOT
                    .checked_add(u8::try_from(slot)?)
                    .context("private action slots exhausted")?,
            ]);
        }
        if right {
            let left: &mut Vec<u8> = sequence
                .get_mut(&id)
                .context("missing first directional trace")?;
            if *left != code {
                let mut branches = vec![0x2e, 0, 0];
                branches.extend(code);
                branches.extend([0x2e, 2]);
                branches.append(left);
                branches.extend([0x2e, 255]);
                *left = branches;
            }
        } else {
            sequence.insert(id, code);
        }
    }
    ensure!(
        sequence.keys().copied().collect::<BTreeSet<_>>() == requests,
        "incomplete action trace"
    );
    for id in &profile.runtime_actions {
        ensure!(sequence.contains_key(id), "unused runtime action {id:?}");
    }
    if let Some(priority) = profile.selector_action {
        let mut check = sequence[&priority].clone();
        ensure!(check.len() == 3, "selector action must trace to one motion");
        check.append(&mut groups[0][3]);
        groups[0][3] = check;
    }
    let mut entry = vec![1, 0, 0, 0, 0, 0x11, 0, 0, 0x20, 3, 0x11, 2];
    entry.extend(&sequence[&(0, 0)]);
    entry.extend([0x11, 255, 255]);
    if let Some(opening) = &profile.opening {
        ensure!(
            !requests.contains(&opening.action),
            "opening already registered"
        );
        let slot = FIRST_SLOT
            .checked_add(u8::try_from(motions.len())?)
            .context("no opening slot")?;
        motions.push(Binding {
            motion: (opening.wait_clip, 0, 0, 0),
            source: Some(opening.action),
            handoff: 0,
        });
        groups[0][0] = vec![0, ACTION_GROUP, slot, 0x20, 1, 255];
        // Wait and combat return to the repeatable selector after the one-time opening.
        for script in [&mut entry, &mut groups[0][3]] {
            ensure!(script.pop() == Some(255), "missing state end");
            script.extend([0x20, 1, 255]);
        }
        groups[0][1] = entry;
    } else {
        groups[0][0] = entry;
    }
    ensure!(!leaves.is_empty(), "empty selector");
    groups[1].resize(leaves.len(), vec![]);
    source_macros.resize(leaves.len(), 0);
    for (slot, source) in leaves {
        source_macros[macros[&slot]] = slot;
        groups[1][macros[&slot]] = leaf(source, |g, s, code| {
            code.extend(&sequence[&(g, s)]);
            Ok(())
        })?;
    }
    Ok((encode(&groups)?, motions))
}
