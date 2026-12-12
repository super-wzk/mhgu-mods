//! Trace native requests in caller order, then allocate shared GU motion slots.
use super::{ACTION_GROUP, Action, Binding, Source, Step, action_slot};
use anyhow::{Context, Result, bail, ensure};
use std::{
    collections::BTreeMap,
    io::Write,
    process::{Command, Stdio},
};

pub struct Actor<'a> {
    pub variant: u8,
    pub vtable: u32,
    pub initial: &'a [(u16, u8)],
}

/// A plugin can take over one known motion when the fixture cannot finish it.
/// A different stop reason, extra clip or emulator fault still fails the build.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Completion {
    End,
    TickLimit(u16),
    Repeating(u16),
}

pub struct TraceRequest {
    pub action: Action,
    pub both_sides: bool,
    pub retain_source: bool,
    pub completion: Completion,
}

pub struct Traces {
    pub motions: Vec<Binding>,
    sequences: BTreeMap<Action, Vec<u8>>,
}

impl Source<'_> {
    pub fn trace(&self, actor: Actor<'_>, requests: &[TraceRequest]) -> Result<Traces> {
        let table = self.vita.ptr(crate::body_descriptor(self.species) + 20)?;
        let mut cmd =
            Command::new(std::env::var_os("MHFZ_PYTHON").unwrap_or_else(|| "python3".into()));
        cmd.arg("-c")
            .arg(include_str!("../../trace_actions.py"))
            .arg(self.elf)
            .args(
                [
                    u32::from(self.species),
                    u32::from(actor.variant),
                    actor.vtable,
                    table,
                ]
                .map(|n| n.to_string()),
            );
        for req in requests {
            let (g, s) = req.action;
            cmd.arg(format!("{g}:{s}"));
        }
        for req in requests.iter().filter(|r| r.both_sides) {
            let (g, s) = req.action;
            cmd.arg("--directional").arg(format!("{g}:{s}"));
        }
        for (offset, value) in actor.initial {
            cmd.arg("--actor-byte").arg(format!("{offset}={value}"));
        }
        let mut child = cmd
            .stdin(Stdio::piped())
            .stdout(Stdio::piped())
            .spawn()
            .context("start Python with Unicorn 2")?;
        let sent = child
            .stdin
            .take()
            .context("trace stdin")?
            .write_all(self.emd);
        let result = child.wait_with_output()?;
        ensure!(result.status.success(), "Vita action trace failed");
        sent.context("send decoded EMD to action tracer")?;
        Traces::parse(requests, std::str::from_utf8(&result.stdout)?)
    }
}

fn parse_steps(request: &TraceRequest, line: &str) -> Result<Vec<Binding>> {
    let mut items = line.split_whitespace();
    let reason = items.next().context("missing trace completion")?;
    let mut steps = Vec::new();
    for item in items {
        let mut fields = item.split(':');
        let mut take = || fields.next().context("short motion record");
        let motion = (
            take()?.parse()?,
            take()?.parse()?,
            take()?.parse()?,
            take()?.parse()?,
        );
        let handoff = take()?.parse()?;
        ensure!(fields.next().is_none(), "invalid traced motion {item}");
        steps.push(Binding {
            motion,
            source: request.retain_source.then_some(request.action),
            handoff,
        });
    }
    ensure!(
        steps.last().is_some_and(|b| b.handoff == 0),
        "missing final motion"
    );
    let stop = match (reason, steps.as_slice()) {
        ("end", _) => Completion::End,
        ("repeat", [step]) => Completion::Repeating(step.motion.0),
        ("limit", [step]) => Completion::TickLimit(step.motion.0),
        _ => bail!("unresolved trace {line}"),
    };
    ensure!(
        stop == request.completion,
        "unexpected trace stop {stop:?}, expected {:?}",
        request.completion
    );
    Ok(steps)
}

impl Traces {
    fn parse(requests: &[TraceRequest], output: &str) -> Result<Self> {
        let mut lines = BTreeMap::new();
        for line in output.lines() {
            let (key, record) = line.split_once(' ').context("invalid action trace")?;
            ensure!(
                lines.insert(key, record).is_none(),
                "duplicate action trace {key}"
            );
        }
        let mut traces = Vec::new();
        let mut motions = Vec::new();
        // Allocate the first use of each pose before its alternative handoffs.
        for opposite in [false, true] {
            for request in requests.iter().filter(|r| !opposite || r.both_sides) {
                let (g, s) = request.action;
                let side = if opposite { "right/" } else { "" };
                let key = format!("{side}{g}:{s}");
                let line = lines
                    .remove(key.as_str())
                    .with_context(|| format!("missing trace {key}"))?;
                let steps =
                    parse_steps(request, line).with_context(|| format!("Vita action {key}"))?;
                for binding in &steps {
                    if !motions
                        .iter()
                        .any(|m: &Binding| m.motion == binding.motion && m.source == binding.source)
                    {
                        motions.push(binding.clone());
                    }
                }
                traces.push((request.action, opposite, steps));
            }
        }
        ensure!(lines.is_empty(), "unexpected action trace");
        let mut sequences = BTreeMap::new();
        for (id, opposite, steps) in traces {
            let mut code = Vec::new();
            for binding in steps {
                let index = motions
                    .iter()
                    .position(|m| m == &binding)
                    .unwrap_or_else(|| {
                        motions.push(binding);
                        motions.len() - 1
                    });
                code.extend([0, ACTION_GROUP, action_slot(index)?]);
            }
            if opposite {
                let left: &mut Vec<u8> = sequences
                    .get_mut(&id)
                    .context("missing directional trace")?;
                if *left != code {
                    let mut branches = vec![0x2e, 0, 0];
                    branches.extend(code);
                    branches.extend([0x2e, 2]);
                    branches.append(left);
                    branches.extend([0x2e, 255]);
                    *left = branches;
                }
            } else {
                sequences.insert(id, code);
            }
        }
        Ok(Self { motions, sequences })
    }

    pub fn sequence(&self, id: Action) -> Result<&[u8]> {
        self.sequences
            .get(&id)
            .map(Vec::as_slice)
            .with_context(|| format!("untraced action {id:?}"))
    }

    pub fn emc_macro(&self, steps: &[Step]) -> Result<Vec<u8>> {
        let mut out = Vec::new();
        for step in steps {
            match *step {
                Step::Request(id) => out.extend(self.sequence(id)?),
                Step::IfDistance(n) => out.extend([0x58, 0, 0, 0x58, 1, n]),
                Step::Else => out.extend([0x58, 2]),
                Step::End => out.extend([0x58, 255]),
                Step::IfAngle(_) => bail!("angle branch requires a target bearing"),
            }
        }
        out.push(255);
        Ok(out)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn partial_motion_requires_the_declared_action_clip_and_stop() {
        let requests = [
            TraceRequest {
                action: (2, 4),
                both_sides: false,
                retain_source: false,
                completion: Completion::TickLimit(7),
            },
            TraceRequest {
                action: (2, 5),
                both_sides: false,
                retain_source: false,
                completion: Completion::Repeating(8),
            },
            TraceRequest {
                action: (2, 6),
                both_sides: false,
                retain_source: false,
                completion: Completion::End,
            },
        ];
        let records = "2:4 limit 7:0:0:0:0\n2:5 repeat 8:0:0:0:0\n2:6 end 9:0:0:0:0\n";
        assert!(Traces::parse(&requests, records).is_ok());
        for (from, to) in [
            ("limit", "repeat"),
            ("repeat 8", "repeat 7"),
            ("end", "limit"),
            ("limit 7", "limit 6:0:0:0:0 7"),
            ("2:5", "2:4"),
            ("2:6", "2:7"),
        ] {
            assert!(Traces::parse(&requests, &records.replace(from, to)).is_err());
        }
    }

    #[test]
    fn directional_trace_requires_both_sides_and_retains_distinct_handoffs() {
        let requests = [TraceRequest {
            action: (3, 2),
            both_sides: true,
            retain_source: true,
            completion: Completion::End,
        }];
        let left = "3:2 end 4:0:0:0:0\n";
        assert!(Traces::parse(&requests, left).is_err());
        let output = format!("{left}right/3:2 end 4:0:0:0:5 6:0:0:0:0");
        let traces = Traces::parse(&requests, &output).unwrap();
        assert_eq!(traces.motions.len(), 3);
        assert_eq!(traces.motions[2].handoff, 5);
        assert!(traces.motions.iter().all(|b| b.source == Some((3, 2))));
        assert_eq!(
            traces.sequence((3, 2)).unwrap(),
            [
                0x2e, 0, 0, 0, 3, 130, 0, 3, 129, 0x2e, 2, 0, 3, 128, 0x2e, 255
            ]
        );
        assert!(action_slot(128).is_err());
    }
}
