//! 81D4DDFE selects the default-map bank's sixth entry for quest variant 9.
//! The actor owns the phase, target bearing and airborne state at decision time.
use anyhow::{Result, bail, ensure};
use mhfz_monster_port::behavior::{
    ACTION_GROUP, Action, Band,
    Condition::{Airborne, Enraged},
    Control::{Callback, Case, DefaultCase, Else, EndCallback, EndIf, If, Return},
    FIRST_SLOT, Program, Script, Source, Step,
};
use std::{collections::BTreeSet, fmt::Write};

fn ground(script: &mut Script<'_>) -> Result<[Band; 5]> {
    script
        .bands()?
        .try_into()
        .map_err(|_| anyhow::anyhow!("expected five ground distance bands"))
}

fn actions(steps: &[Step]) -> Result<Vec<Action>> {
    ensure!(!steps.is_empty(), "empty request sequence");
    steps
        .iter()
        .map(|step| match step {
            Step::Request(id) => Ok(*id),
            _ => bail!("unsupported ground macro step {step:?}"),
        })
        .collect()
}

pub(super) fn build(source: &Source<'_>) -> Result<Program> {
    let descriptor = source.map_descriptor(0)?;
    let vita = source.vita;
    let mut script = Script(vita.at(vita.ptr(0x82c75040 + 5 * 4)?)?);
    // 79 callback 1 branches on awakening. In both branches 09 handles
    // the airborne request before any ground selector. 35 tests rage.
    script.controls(&[Callback { cases: 1, query: 1 }, Case(1), If(Airborne)])?;
    let air = script.action()?;
    script.controls(&[Else(Airborne)])?;
    let awake = ground(&mut script)?;
    script.controls(&[EndIf(Airborne), DefaultCase, If(Airborne)])?;
    ensure!(
        script.action()? == air && air == (2, 1),
        "unexpected airborne request"
    );
    script.controls(&[Else(Airborne), If(Enraged)])?;
    let enraged = ground(&mut script)?;
    script.controls(&[Else(Enraged)])?;
    let calm = ground(&mut script)?;
    script.controls(&[EndIf(Enraged), EndIf(Airborne), EndCallback, Return(1)])?;

    let limits = source.distances(4)?;
    let phases = [calm, enraged, awake];
    let mut bindings = format!(
        "pub const DISTANCE_LIMITS: [f32; 4] = {limits:?};\npub const SELECTOR: [[[u8; 32]; 5]; 3] = {phases:?};\npub const AIR_REQUEST: (u8,u8) = {air:?};\n"
    );
    bindings.push_str(
        "pub fn requests(slot: u8, angle: u16) -> &'static [(u8, u8)] {\n    match slot {\n",
    );
    let used: BTreeSet<_> = phases.iter().flatten().flatten().copied().collect();
    for slot in used {
        let steps = source.action_script(descriptor, slot)?;
        if let [Step::IfAngle(degrees), body @ .., Step::End] = steps.as_slice() {
            let split = body
                .iter()
                .position(|s| *s == Step::Else)
                .ok_or_else(|| anyhow::anyhow!("missing angle alternative in macro {slot}"))?;
            let behind = actions(&body[..split])?;
            let ahead = actions(&body[split + 1..])?;
            // 816A9956 compares the folded angle with the rounded FZ threshold.
            let threshold = (u32::from(*degrees) * 65536 + 180) / 360;
            writeln!(
                bindings,
                "        {slot} if angle >= {threshold} => &{behind:?},"
            )?;
            writeln!(bindings, "        {slot} => &{ahead:?},")?;
        } else {
            writeln!(bindings, "        {slot} => &{:?},", actions(&steps)?)?;
        }
    }
    bindings.push_str("        _ => &[],\n    }\n}\n");
    let idle = vec![0, ACTION_GROUP, FIRST_SLOT, 0x20, 0, 255];
    Ok(Program {
        states: vec![idle.clone(), vec![255], vec![255], idle],
        bindings,
        ..Program::default()
    })
}
