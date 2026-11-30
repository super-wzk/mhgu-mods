mod hud;
use crate::{hunter, motion, package, read, save, sound};
use anyhow::{Context, Result, ensure};
use mhf_resource::{motion::MotionArchive, pac, rig::Rig};
use mhgu_resource::{
    arc::{self, Asset},
    hts::ShapeGroups,
    lmt::{Track, Usage, Writer},
};
use std::{fs, path::Path};

const MODEL: &str = r"weapon\frontier\tonfa\wk007";

// 8173208A wraps after the last inclusive 30 Hz pose. GU evaluates the
// intervening half tick too. Keep the original poses at both ends.
pub(super) fn finish_loop(tracks: &mut [Track], restart: u32, frames: u32) -> Result<()> {
    ensure!(frames >= 3 && restart <= frames - 3, "w11 loop point exceeds the source motion");
    let last = frames as usize - 3;
    let restart = restart as usize;
    for track in tracks.iter_mut().filter(|t| t.samples.len() > 1) {
        let keys = &mut track.samples;
        ensure!(keys.len() == frames as usize, "incomplete w11 loop track");
        let end = keys[last];
        let mut next = keys[restart];
        let middle = match track.usage {
            Usage::Rotation => {
                if end.dot(next) < 0. {
                    next = -next;
                }
                (end + next).normalize()
            }
            Usage::RootTranslation => {
                // FZ 81732754/81007BCE and GU 53A5BC subtract the previous
                // sample at the current rate, even on the restarted frame.
                // Supply the portion GU will not take on its next half tick.
                let to = restart.max(2).min(last);
                let full = keys[to] - keys[restart.saturating_sub(2)];
                let half = keys[restart.max(1).min(last)] - keys[restart.saturating_sub(1)];
                next = end + full;
                next - half
            }
            _ => (end + next) * 0.5,
        };
        keys[last + 1] = middle;
        keys[last + 2] = next;
    }
    Ok(())
}

pub fn build(dat: &Path, material: &Path, gu_weapon: &Path, output: &Path) -> Result<()> {
    fs::create_dir_all(output)?;
    let file = dat.join("extend/wk000.abn");
    let archive = read(&file)?;
    let model = pac::decode(pac::mha_member(&archive, "wk007.bin")?.to_vec())?;
    let rig = Rig::parse(&pac::member(&model, 1)?)?;
    let mesh = pac::member(&model, 0)?;
    ensure!(
        rig.roots.len() == 2,
        "expected a separate root for each tonfa"
    );
    let mut assets = package::material_assets(&mesh, &pac::member(&model, 2)?, MODEL, material)?;
    let secondary = format!("{MODEL}_off");
    let mrl = assets
        .iter()
        .find(|a| a.kind == arc::MATERIAL)
        .context("missing tonfa material")?;
    assets.push(Asset {
        name: secondary.clone(),
        kind: arc::MATERIAL,
        data: mrl.data.clone(),
    });
    for (name, root) in [MODEL.to_owned(), secondary].into_iter().zip(&rig.roots) {
        assets.push(Asset {
            name,
            kind: arc::MODEL,
            data: crate::model::convert_part(
                &mesh,
                &rig,
                crate::model::TextureV::Source,
                Some(*root),
            )?,
        });
    }
    assets.extend(hunter::motion_assets(dat, hunter::Weapon::Tonfa)?);
    // Both forearms have their own root, grip tracks (tags 0/2) and piston
    // tracks (tags 1/3). Preserve the source slot numbers and sparse tracks.
    for (file, tag) in [("w11w", 0), ("w11t1", 1)] {
        let bytes = pac::decode(read(&dat.join(format!("motion/{file}.mot")))?)?;
        let motions = MotionArchive::from_directory(&bytes)?;
        for (group, pair) in motions.groups.chunks_exact(2).enumerate() {
            ensure!(
                pair[0].motion_offsets.len() == pair[1].motion_offsets.len(),
                "unpaired w11 part groups"
            );
            let mut writer = Writer::new(pair[0].motion_offsets.len())?;
            for slot in 0..pair[0].motion_offsets.len() {
                let mut frames = 0;
                let mut tracks = Vec::new();
                let mut loop_frame = None;
                for side in 0..2 {
                    let Some(clip) = motions.motion(2 * group + side, slot)? else {
                        continue;
                    };
                    let (end, layer) =
                        motion::bake(&clip, &rig, Some(tag + 2 * side as u16), Some(side))
                            .with_context(|| {
                                format!("{file} group {group} side {side} slot {slot}")
                            })?;
                    frames = frames.max(end);
                    if clip.metadata_present != 0 {
                        loop_frame = Some(f32::from_bits(clip.metadata) as u32);
                    }
                    let first = tracks.is_empty();
                    tracks.extend(layer.into_iter().filter(|t| t.bone != 255 || first));
                }
                if frames == 0 {
                    continue;
                }
                let frames = frames + 2 * u32::from(loop_frame.is_some());
                for track in tracks.iter_mut().filter(|t| t.samples.len() > 1) {
                    track
                        .samples
                        .resize(frames as usize, *track.samples.last().unwrap());
                }
                if let Some(restart) = loop_frame {
                    finish_loop(&mut tracks, restart, frames)?;
                }
                writer.clip_with_loop(slot, frames, &tracks, loop_frame)?;
            }
            assets.push(Asset {
                name: format!(r"weapon\frontier\tonfa\{file}\{group}"),
                kind: arc::MOTION,
                data: writer.finish(),
            });
        }
    }
    let sdt = pac::decode(read(&dat.join("mhfsdt.bin"))?)?;
    let word = |at| -> Result<usize> {
        Ok(u32::from_le_bytes(sdt.get(at..at + 4).context("short SDT")?.try_into()?) as usize)
    };
    let bank = 5 * 28;
    ensure!(
        word(bank)? == 100 << 16 && word(bank + 4)? == (12 << 16 | 117),
        "unknown w11 contact bank"
    );
    let dir = word(bank + 16)?;
    for id in 1..12 {
        let mut groups = Vec::new();
        for reach in 0..3 {
            let at = word(dir + 32 * id + 4 * reach)?;
            let mut shapes = Vec::new();
            for row in sdt.get(at..).context("short w11 shapes")?.chunks_exact(40) {
                if row[..2] == [255, 255] {
                    break;
                }
                let joint = match (row[8], row[0]) {
                    (8, n) => {
                        (if usize::from(n) < rig.roots[1] {
                            0x4000
                        } else {
                            0x4100
                        }) | u16::from(n)
                    }
                    (0, n) => u16::from(
                        *hunter::BONES
                            .get(usize::from(n) - 2)
                            .context("unknown hunter joint")?,
                    ),
                    _ => anyhow::bail!("unknown w11 shape anchor"),
                };
                let mut shape = [0; 48];
                shape[..2].copy_from_slice(&joint.to_le_bytes());
                shape[4] = row[2];
                shape[12..28].copy_from_slice(&row[12..28]);
                shape[32..44].copy_from_slice(&row[28..40]);
                shapes.push(shape);
            }
            ensure!(!shapes.is_empty(), "empty w11 contact {id}");
            groups.push(shapes);
        }
        assets.push(Asset {
            name: format!(r"player\hit\frontier_tf\melee_{id}"),
            kind: 0x5653c1b0,
            data: ShapeGroups::new(groups).encode()?,
        });
    }
    dragon_data(dat, &sdt, &output.join("dragon.bin"))?;
    save(&output.join("icon.tex"), crate::weapon_icon(dat, 93)?)?;
    let (sounds, timeline) = sound::tonfa(dat)?;
    assets.extend(sounds);
    assets.extend(crate::hunter_fx::tonfa(
        dat,
        &output.join("effects"),
        gu_weapon,
    )?);
    let actions = hunter::actions(dat, hunter::Weapon::Tonfa)?;
    let at = actions.len() - 152 + (1452 - 1400);
    let [b, g, r, a] = actions[at..at + 4].try_into().unwrap();
    assets.push(Asset {
        name: r"GUI\frontier_tf\gauge".into(),
        kind: arc::TEXTURE,
        data: hud::texture(dat, [r, g, b, a])?,
    });
    save(&output.join("tonfa.arc"), arc::encode(&assets)?)?;
    save(&output.join("tonfa.ftfa"), actions)?;
    save(&output.join("frontier_tf_sound.flse"), timeline)
}

// 816F96BA takes buildup from family 100's 16-byte auxiliary rows.
// 816B1736/816B17DC use nine part groups per species in mhfemd.
fn dragon_data(dat: &Path, sdt: &[u8], output: &Path) -> Result<()> {
    fn pointer(b: &[u8], at: usize) -> Result<usize> {
        Ok(
            u32::from_le_bytes(b.get(at..at + 4).context("short tonfa table")?.try_into()?)
                as usize,
        )
    }
    let em = pac::decode(read(&dat.join("mhfemd.bin"))?)?;
    let tiers = pointer(&em, 40)?;
    let groups = pointer(&em, 44)?;
    let damage = pointer(&em, 48)?;
    let aux = pointer(sdt, 5 * 28 + 12)?;
    let parameters = pointer(sdt, 5 * 28 + 20)?;
    let mut out = Vec::new();
    for i in 0..117 {
        let row = aux + i * 16;
        out.push(u8::try_from(pointer(sdt, row + 4)?)?);
        out.push(u8::try_from(pointer(sdt, row)?)?);
    }
    // The five ordinary Extreme combo tiers use SDT row 130.
    for i in 0..5 {
        let at = parameters + 130 * 32 + i * 4;
        let bits = pointer(sdt, at)? as u32;
        let percent = if i < 4 {
            f32::from_bits(bits) as u32
        } else {
            bits
        };
        out.push(u8::try_from(percent)?);
    }
    // 81DE1934 reads parameter row 95, word 4.
    out.extend(u16::try_from(pointer(sdt, parameters + 95 * 32 + 16)?)?.to_le_bytes());
    for species in 0..177 {
        let at = groups + 18 * species;
        for part in 0..9 {
            let group = i16::from_le_bytes(em[at + 2 * part..at + 2 * part + 2].try_into()?);
            out.push(group as u8);
        }
        let at = damage + 36 * species;
        out.extend(&em[at..at + 36]);
        for rank in [0, 1, 2] {
            let base = pointer(&em, tiers + 4 * rank)? + 90 * species;
            for part in 0..9 {
                for field in [0, 18] {
                    let at = base + field + 2 * part;
                    out.extend(&em[at..at + 2]);
                }
                out.push(u8::try_from(u16::from_le_bytes(
                    em[base + 72 + 2 * part..base + 74 + 2 * part].try_into()?,
                ))?);
            }
        }
    }
    // 8168D472 returns the 52-byte species row used by aerial rebound checks.
    let species_rows = pointer(&em, 8)?;
    for id in 0..177 {
        out.push(*em.get(species_rows + 52 * id + 50).context("missing w11 rebound flags")?);
    }
    save(output, out)
}
