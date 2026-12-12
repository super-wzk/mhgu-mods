//! Bind FZ sound events while allocating GU motion slots, before the ARC is encoded.
mod gs;
mod source;
mod wave;
use anyhow::{Context, Result, ensure};
use mhgu_resource::arc::Asset;
use source::Bank;
use std::{collections::BTreeSet, path::Path};

const REQUEST: u32 = 0x1bcc4966;
const BANK: u32 = 0x15d782fb;
const WAVE: u32 = 0x79c47b59;
// Outside vanilla request IDs and the 0..30 game-side material remap.
const REQUEST_BASE: u16 = 4096;
fn put(b: &mut [u8], p: usize, x: usize) {
    b[p..p + 4].copy_from_slice(&(x as u32).to_le_bytes());
}
fn asset(name: impl Into<String>, kind: u32, data: Vec<u8>) -> Asset {
    Asset {
        name: name.into(),
        kind,
        data,
    }
}
fn bank_assets(
    bank: &Bank,
    cues: BTreeSet<u8>,
    path: &str,
    group: u16,
    wave_path: impl Fn(usize) -> String,
) -> Result<Vec<Asset>> {
    let active: Vec<_> = cues
        .into_iter()
        .filter_map(|id| bank.voices.get(&id).map(|v| (id, v)))
        .collect();
    let mut assets = vec![];
    for i in active.iter().map(|(_, v)| v.wave).collect::<BTreeSet<_>>() {
        assets.push(asset(
            wave_path(i),
            WAVE,
            wave::encode(&bank.waves[i], bank.rate),
        ));
    }
    // SBKR: one note group; an explicit wave range for each active FZ cue.
    ensure!(active.len() < 128, "too many voices in private sound bank");
    let mut sb = b"SBKR\x04\0\0\0".to_vec();
    for n in [1u32, active.len() as u32, 0] {
        sb.extend(n.to_le_bytes());
    }
    sb.extend(group.to_le_bytes());
    sb.extend([(active.len() * 2) as u8, 8]);
    sb.extend([0; 8]); // first wave and mix index
    for (i, (_, v)) in active.iter().enumerate() {
        sb.extend(wave_path(v.wave).bytes());
        sb.push(0);
        let mut row = [0u8; 80]; // one spatial mono voice
        row[..4].copy_from_slice(&WAVE.to_le_bytes());
        row[5] = 87;
        row[9] = v.gain;
        // Neutral GU spatial playback range, also used by common quest waves.
        row[10..12].fill(127);
        row[13..15].copy_from_slice(&[0xc1, 0x3f]);
        row[16..18].copy_from_slice(&v.cents.to_le_bytes());
        row[25] = 127;
        row[27] = 127;
        row[28..32].copy_from_slice(&(1f32 / 3.).to_le_bytes());
        row[32..36].copy_from_slice(&(2f32 / 3.).to_le_bytes());
        row[42..44].copy_from_slice(&350u16.to_le_bytes());
        row[52] = 127;
        row[64..66].copy_from_slice(&u16::MAX.to_le_bytes());
        row[67] = 24;
        row[70..72].copy_from_slice(&2000u16.to_le_bytes());
        row[75..78].fill((i + 1) as u8);
        sb.extend(row);
    }
    assets.push(asset(path, BANK, sb));

    // SRQR: one private bank, no auxiliary paths. There are no inherited
    // request IDs; all motion events and the impact cue address FZ waves.
    let mut sr = vec![0; 52];
    sr[..8].copy_from_slice(b"SRQR\x05\0\0\0");
    put(&mut sr, 8, active.len());
    put(&mut sr, 28, 0x0291df77); // GU request format revision
    for (i, (cue, _)) in active.iter().enumerate() {
        let mut row = [0; 132];
        row[..2].copy_from_slice(&(REQUEST_BASE + u16::from(*cue)).to_le_bytes());
        row[2] = (i + 1) as u8;
        row[3] = 127;
        for (index, value) in [
            (8, 1),
            (16, 100),
            (18, 1),
            (20, 100),
            (21, 1),
            (24, 1),
            (104, 100),
        ] {
            row[index] = value;
        }
        row[28..30].fill(255);
        row[30..32].copy_from_slice(&group.to_le_bytes());
        row[32..34].fill(255);
        row[36..40].copy_from_slice(&(-2.1f32).to_le_bytes());
        row[40..44].copy_from_slice(&(-2.1f32).to_le_bytes());
        row[56] = 47;
        row[60] = 47;
        row[96..100].copy_from_slice(&(-96f32).to_le_bytes());
        row[100..104].fill(255);
        row[124..128].fill(255);
        sr.extend(row);
    }
    let table = sr.len();
    put(&mut sr, 32, table);
    sr.extend(((table + 4) as u32).to_le_bytes());
    sr.extend(path.bytes());
    sr.push(0);
    sr.resize(sr.len().next_multiple_of(4), 0);
    let end = sr.len();
    for at in (36..52).step_by(4) {
        put(&mut sr, at, end);
    }
    assets.push(asset(path, REQUEST, sr));
    Ok(assets)
}
/// Resolve the shared em999 request rows against a monster SNP's selected program.
/// Preserve the request number as the private GU cue (SRQR ID 4096 + cue).
pub fn monster(
    snp: &[u8],
    requests: &[u8],
    program: u8,
    last_request: u8,
    path: &str,
) -> Result<Vec<Asset>> {
    let cues: Vec<_> = (0..=last_request).collect();
    let bank = Bank::monster(snp, requests, program, &cues)?;
    ensure!(!bank.voices.is_empty(), "no playable requests in monster program {program}");
    bank_assets(&bank, bank.voices.keys().copied().collect(), path, 1, |i| {
        format!(r"{path}\w{i:02}")
    })
}

// FZ 825B8108 stores peak in eighths and length in 30 Hz ticks. GU's
// rVibration type 2 owns an HD wave for its full duration (B6D9F8/C098F0).
fn pad_bank(namespace: &str) -> Asset {
    let presets = [(2u32, 10u32), (3, 10), (3, 15)];
    let mut rows = vec![0; presets.len() * 16];
    for (slot, (peak, ticks)) in presets.into_iter().enumerate() {
        let length = (ticks * 200).div_ceil(30);
        let offset = rows.len();
        put(&mut rows, slot * 16, (offset << 8) | 2);
        rows.resize(offset + 24, 0);
        // Manager time is converted to the resource base rate. 60 kHz gives
        // integral ticks for each 200 Hz sample and for 30/60/120 Hz updates.
        put(&mut rows, offset + 20, (length * 300) as usize);
        for word in [4u32, (200 << 16) | 3, length * 4] {
            rows.extend(word.to_le_bytes());
        }
        let peak = 65535 * peak / 8;
        let decrement = peak / (2 * ticks);
        for i in 0..length {
            let level = peak - decrement * (i * 60 / 200);
            let amp = ((level * 255 + 32767) / 65535) as u8;
            rows.extend([amp, 0x8a, amp, 0xaa]);
        }
    }
    let mut file = b"VIB\0".to_vec();
    file.extend(538313479u32.to_le_bytes());
    file.extend((rows.len() as u32).to_le_bytes());
    file.extend(60000u16.to_le_bytes());
    file.extend((presets.len() as u16).to_le_bytes());
    file.extend(rows);
    asset(format!(r"sound\se\pl\{namespace}\feedback"), 0x358012e8, file)
}

pub fn great_sword(dat: &Path) -> Result<(Vec<Asset>, Vec<u8>)> {
    let mut assets = vec![pad_bank("frontier_gs")];
    let (timeline, [_, common, _]) = gs::timeline(dat, 0)?;
    for (name, bank) in [
        ("blade", Bank::player(&dat.join("sound/we00.snd"), 0..35)?),
        (
            "common",
            Bank::player(&dat.join("sound/common01.snd"), common)?,
        ),
        ("iron", gs::iron(dat)?),
    ] {
        let path = format!(r"sound\se\pl\frontier_gs\{name}");
        assets.extend(bank_assets(
            &bank,
            bank.voices.keys().copied().collect(),
            &path,
            1,
            |i| format!(r"{path}\w{i:02}"),
        )?);
    }
    Ok((assets, timeline))
}

pub fn gunlance(dat: &Path) -> Result<(Vec<Asset>, Vec<u8>)> {
    hunter_banks(dat, 9, "frontier_gl", "wi000snd.abn", b"wi010.snd\0")
}

pub fn sword_shield(dat: &Path) -> Result<(Vec<Asset>, Vec<u8>)> {
    hunter_banks(dat, 4, "frontier_sns", "wd000snd.abn", b"wd000.snd\0")
}

pub fn dual_blades(dat: &Path) -> Result<(Vec<Asset>, Vec<u8>)> {
    hunter_banks(dat, 6, "frontier_db", "wh000snd.abn", b"wh006.snd\0")
}

pub fn switch_axe(dat: &Path) -> Result<(Vec<Asset>, Vec<u8>)> {
    hunter_banks(dat, 12, "frontier_sa", "wk000snd.abn", b"wk000.snd\0")
}

pub fn long_sword(dat: &Path) -> Result<(Vec<Asset>, Vec<u8>)> {
    hunter_banks(dat, 7, "frontier_ls", "we000snd.abn", b"we000.snd\0")
}

pub fn tonfa(dat: &Path) -> Result<(Vec<Asset>, Vec<u8>)> {
    // 81845A28, mhfdat[0x724][6007] maps this model to its own sound bank.
    model_voice_banks(dat, 11, "frontier_tf", "wk007.snd", "wi000snd.abn", "wi010.snd")
}

pub fn magnet_spike(dat: &Path) -> Result<(Vec<Asset>, Vec<u8>)> {
    model_voice_banks(dat, 13, "frontier_ms", "wk416.snd", "wk000snd.abn", "wk400.snd")
}

fn model_voice_banks(dat: &Path, weapon: usize, namespace: &str, member: &str, trial_archive: &str, trial_member: &str) -> Result<(Vec<Asset>, Vec<u8>)> {
    let (timeline, [blade, common, model]) = gs::timeline(dat, weapon)?;
    let archive = std::fs::read(dat.join("extend/wk000snd.abn"))?;
    let file = mhf_resource::pac::mha_member(&archive, member)?;
    let other;
    let trial = if trial_archive == "wk000snd.abn" {
        &archive
    } else {
        other = std::fs::read(dat.join("extend").join(trial_archive))?;
        &other
    };
    let effects = |data: &[u8]| Bank::player_bytes(data, model.iter().copied().filter(|&cue| cue < 32));
    let voice = |name: &str| Bank::model_voice(&dat.join("sound").join(name), file,
        model.iter().copied().filter(|&cue| cue >= 32));
    let mut assets = Vec::new();
    if weapon == 13 {
        assets.push(pad_bank(namespace));
    }
    for (name, bank) in [
        ("blade", Bank::player(&dat.join(format!("sound/we{weapon:02}.snd")), blade)?),
        ("common", Bank::player(&dat.join("sound/common01.snd"), common)?),
        ("weapon", effects(file)?),
        ("trial", effects(mhf_resource::pac::mha_member(trial, trial_member)?)?),
        ("voice_m", voice("vom00.snd")?),
        ("voice_f", voice("vof00.snd")?),
    ] {
        let path = format!(r"sound\se\pl\{namespace}\{name}");
        assets.extend(bank_assets(
            &bank,
            bank.voices.keys().copied().collect(),
            &path,
            1,
            |i| format!(r"{path}\w{i:02}"),
        )?);
    }
    Ok((assets, timeline))
}

fn hunter_banks(
    dat: &Path,
    id: usize,
    namespace: &str,
    archive: &str,
    model: &[u8],
) -> Result<(Vec<Asset>, Vec<u8>)> {
    let (timeline, [blade, common, weapon]) = gs::timeline(dat, id)?;
    let mut model_bank = gs::model_bank(
        dat,
        archive,
        model,
        weapon.iter().copied().filter(|&id| id < 32),
    )?;
    if id == 9 {
        // wi010 lacks zones for 20/28 and points 3/12/13 to a silent placeholder.
        for (model, cues) in [
            (b"wi037.snd\0", &[20, 28][..]),
            (b"wi011.snd\0", &[3, 12, 13][..]),
        ] {
            let mut alternate = gs::model_bank(dat, archive, model, cues.iter().copied())?;
            ensure!(
                alternate.rate == model_bank.rate,
                "gunlance weapon banks differ in sample rate"
            );
            for &cue in cues {
                let mut voice = alternate
                    .voices
                    .remove(&cue)
                    .with_context(|| format!("missing gunlance weapon cue {cue}"))?;
                let wave = &alternate.waves[voice.wave];
                ensure!(
                    voice.gain != 0 && wave.iter().any(|s| s.unsigned_abs() > 256),
                    "silent gunlance weapon cue {cue}"
                );
                voice.wave = model_bank.waves.len();
                model_bank.waves.push(wave.clone());
                model_bank.voices.insert(cue, voice);
            }
        }
    }
    let mut assets = vec![pad_bank(namespace)];
    if id == 9 {
        let bytes = std::fs::read(dat.join("extend").join(archive))?;
        let name = std::ffi::CStr::from_bytes_with_nul(model)?.to_str()?;
        let member = mhf_resource::pac::mha_member(&bytes, name)?;
        for (name, file) in [("voice_m", "vom00.snd"), ("voice_f", "vof00.snd")] {
            let cues = weapon.iter().copied().filter(|&cue| cue >= 32);
            let bank = Bank::model_voice(&dat.join("sound").join(file), member, cues.clone())?;
            ensure!(
                cues.clone().all(|cue| bank.voices.contains_key(&cue)),
                "missing w09 voice zone"
            );
            let path = format!(r"sound\se\pl\{namespace}\{name}");
            assets.extend(bank_assets(&bank, cues.collect(), &path, 1, |i| format!(r"{path}\w{i:02}"))?);
        }
    }

    for (name, bank) in [
        (
            "blade",
            Bank::player(&dat.join(format!("sound/we{id:02}.snd")), blade)?,
        ),
        (
            "common",
            Bank::player(&dat.join("sound/common01.snd"), common)?,
        ),
        ("weapon", model_bank),
    ] {
        if bank.voices.is_empty() {
            continue;
        }
        let path = format!(r"sound\se\pl\{namespace}\{name}");
        assets.extend(bank_assets(
            &bank,
            bank.voices.keys().copied().collect(),
            &path,
            1,
            |i| format!(r"{path}\w{i:02}"),
        )?);
    }
    Ok((assets, timeline))
}
