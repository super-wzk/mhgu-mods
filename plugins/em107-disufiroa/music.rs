// Host-side adapter, compiled by music.py.
#[allow(dead_code)]
mod opus;
use anyhow::{Result, ensure};
use mh4u_resource::audio::DecodedPcm;
use mhfz_resource::crypto::Exf;
use std::{env, fs, path::PathBuf, process::Command};
fn main() -> Result<()> {
    let mut args = env::args_os().skip(1).map(PathBuf::from);
    let template = fs::read(args.next().unwrap().join("sound/bgm/battle/bgm_bt.stqr"))?;
    let dest = args.next().unwrap();
    fs::create_dir_all(dest.join("sound/bgm/em/wav"))?;
    let mut bank = Vec::new();
    let mut map = Vec::new();
    for row in fs::read_to_string("tracks.txt")?.lines() {
        let mut fields = row.split_whitespace();
        let id = fields.next().unwrap().parse::<u16>()?;
        let name = fields.next().unwrap();
        let loop_start = fields.next().unwrap().parse::<u32>()?;
        let loop_end = fields.next().unwrap().parse::<u32>()?;
        let input = fs::read(name)?;
        let exf = Exf::parse(&input)?;
        exf.validate_filename(name.as_bytes())?;
        let ogg = exf.decode()?.into_inner();
        ensure!(
            ogg.starts_with(b"OggS")
                && &ogg[29..35] == b"vorbis"
                && ogg[39] == 2
                && ogg[40..44] == 48000u32.to_le_bytes()
        );
        let path = format!("{id}.ogg");
        fs::write(&path, &ogg)?;
        let pcm = Command::new(env::var_os("MUSIC_FFMPEG").unwrap())
            .args([
                "-v", "error", "-i", &path, "-f", "s16le", "-ac", "2", "-ar", "48000", "pipe:1",
            ])
            .output()?;
        ensure!(pcm.status.success() && pcm.stdout.len() % 4 == 0);
        let sample_count = (pcm.stdout.len() / 4) as u32;
        println!("{id} samples {sample_count} loop {loop_start}..{loop_end}");
        ensure!(loop_end <= sample_count && (loop_end > loop_start || id == 540));
        let samples = pcm
            .stdout
            .chunks_exact(2)
            .map(|x| i16::from_le_bytes([x[0], x[1]]))
            .collect();
        let (wave, meta) = opus::convert_pcm(DecodedPcm {
            channels: 2,
            sample_rate: 48000,
            sample_count,
            loop_start,
            loop_end,
            samples,
        })?;
        if matches!(id, 556 | 557) {
            ensure!(id == 556 + map.len() as u16);
            let key = format!("sound/bgm/map/m72d/wav/m72a0{}d.opus", map.len());
            fs::write(dest.join(key), wave)?;
            map.push(meta);
            continue;
        }
        let key = format!("sound/bgm/em/wav/bgm_em107_{id}");
        fs::write(dest.join(format!("{key}.opus")), wave)?;
        bank.push((id, key.replace('/', "\\"), meta));
    }
    let mut stage = fs::read("stage.stqr")?;
    ensure!(map.len() == 2);
    opus::patch_stage_stqr_v8(&mut stage, &[map[0], map[1]])?;
    fs::write("ready.stqr", stage)?;
    let rows: Vec<_> = bank
        .iter()
        .map(|(id, path, m)| (*id, path.as_str(), *m))
        .collect();
    fs::write(
        dest.join("sound/bgm/em/bgm_em107_00.stqr"),
        opus::build_battle_stqr_v8(&template, &rows)?,
    )?;
    Ok(())
}
