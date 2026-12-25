//! Extract retail Elden Ring FXR effects (textures, curves, 3D FLVER meshes, and
//! lightning pillars) and fit them to the three weapon movesets.
mod ruins;
mod trail;
use crate::{asset, motion::BakedMotions, source::Player, template};
use anyhow::{Context, Result};
use eldenring_motion_port::{
    Profile,
    pack::{Effect, Files, Layer, Plan, Target, Templates},
};
use eldenring_resource::fxr::Fxr;
use mhgu_resource::{
    arc::{self, Asset},
    particle::{self, Key, Template},
};
use std::{fs, path::Path};

fn trail_texture(fx: &Fxr<'_>, config: usize) -> Result<u32> {
    let actions = fx.config_actions(fx.configs.get(config).context("missing trail config")?)?;
    let action = actions
        .iter()
        .find(|a| a.kind == 10012)
        .context("missing FXR trail renderer")?;
    let (props, _) = fx.action_properties(action)?;
    Ok(fx
        .curve(&props.first().context("missing trail texture")?.value)?
        .sample(0.)[0] as u32)
}

struct RouteSpec {
    fxr_id: u32,
    file: &'static str,
    configs: &'static [usize],
    scale: Option<f32>,
    duration: Option<f32>,
    textures: &'static [(&'static str, &'static str)],
}

struct BankSpec<'a> {
    namespace: &'a str,
    pel_path: &'a str,
    routes_file: &'a Path,
    specs: &'a [RouteSpec],
}

// GU supplies the floor at the world anchor, while the source also applies
// emitter transforms and random motion. Bake deterministic representatives.
fn gravity_curves(layer: &mut Layer, keys: &mut Vec<Key>, motion: &BakedMotions) {
    // Launch the flash with the other six layers of Starcaller Cry.
    if (layer.id, layer.config) == (450553, 3) {
        layer.delay = 0;
    }

    // The two blade FXRs use indefinite action 300 emitters. One 12/36-frame
    // pass expires before the slam. Repeat their UV and tint keys through impact.
    if matches!(layer.id, 450552 | 450115) && layer.emissions < 0 {
        let end = if layer.id == 450552 {
            64
        } else {
            ruins::CHARGE as usize
        };
        let period = layer.frames as usize;
        if period > 0 && keys.len() == period + 1 {
            for i in period + 1..=end {
                let mut k = keys[(i - 1) % period + 1];
                k.frame = i as u32;
                keys.push(k);
            }
        }
        if layer.id == 450115 {
            // Keep the glow compact at the guard. The long electric strips
            // carry the charge to the tip, away from the hunter's face.
            for k in keys {
                let gain = (k.frame as f32 / 12.).min(1.);
                let size = k.scale[0].min(105.) * (0.48 + 0.28 * gain);
                k.scale = [size, size, 1.];
                k.color[3] = (k.color[3] as f32 * gain * 0.8) as u8;
            }
        }
        return;
    }

    if matches!(layer.id, 450861 | 450862) {
        // A short 8x8 splatter at the moving blade. Never inflate the round
        // s50001 drop into a substitute for a missing 10012 trail.
        let end = keys.len() - 1;
        let side = if layer.config == 5 { -1. } else { 1. };
        *keys = (0..=8)
            .map(|frame| {
                let mut k = keys[end * frame / 8];
                let life = frame as f32 / 8.;
                k.frame = frame as u32;
                k.position = [side * life * 16., 0., if side < 0. { 35. } else { 0. }];
                let size = 24. + 20. * life;
                k.scale = [size, size, 1.];
                k.color = [190, 12, 22, (210. * (1. - life)) as u8];
                k
            })
            .collect();
        return;
    }

    // Fit only horizontal rings to the baked hit radii. The core sprites
    // retain their own scale and do not fill the camera at close range.
    let radius = match (layer.id, layer.config) {
        (450551, 3 | 7) => Some(motion.gravity.pull),
        (450553, 5) => Some(motion.gravity.shock),
        _ => None,
    };
    if let Some(radius) = radius {
        let span = keys.iter().map(|k| k.scale[0]).fold(0., f32::max);
        for k in keys {
            let size = k.scale[0] * (2. * radius / span);
            k.scale = [size, 1., size];
        }
        return;
    }

    let scale = motion.scale;
    for k in keys {
        let life = k.frame as f32 / layer.frames as f32;
        match (layer.id, layer.config) {
            // One vertical bolt and one low arc reaching back toward the
            // preceding eruption. Change tiles on the source 2/4-frame clocks.
            (450116, cfg @ (2 | 3)) => {
                let ground = cfg == 3;
                let period = if ground { 4 } else { 2 };
                k.uv = [
                    0.,
                    ((k.frame / period + if ground { 8 } else { 0 }) % 16) as f32 / 16.,
                ];
                if ground {
                    k.rotation = [-std::f32::consts::FRAC_PI_2, 0., 0.];
                    k.position[1] = 12.;
                    k.scale = [36., 158. * (life * 9.).min(1.), 36.];
                }
                k.color = [190, 140, 255, k.color[3]];
            }
            (450116, 5) => {
                // Lift dust and dissolve it instead of leaving a stationary
                // half-buried billboard across all seven nodes.
                k.position[1] = 9. + 48. * life;
                let size = 66. + 84. * life;
                k.scale = [size, size * 0.7, 1.];
                k.color[3] = (165. * (1. - life).powi(2)) as u8;
            }
            (450116, 12) => {
                // Align the ground flash with the propagation direction.
                k.rotation = [0.; 3];
                k.scale[2] = 205. * (life * 6.).clamp(0.05, 1.);
            }
            (450116, 16) => {
                // Fast impact bloom. Avoid overlapping full-bright sprites.
                let size = 75. + life * 85.;
                k.scale = [size, size, 1.];
                k.position[1] = 32.;
                k.color[3] = (210. * (1. - life).powi(2)) as u8;
            }
            // The 450116 emitter at y=-0.75 would bury the entire dust sheet.
            (450116, 4) => k.position[1] = 0.,
            // Action 55 launches the two rubble sizes at 7.5 m/s. Split them
            // across the wave and return them to the floor before expiry.
            (450111 | 450116, 8 | 9) => {
                let side = if layer.config == 8 { -1. } else { 1. };
                let speed = 7.5;
                let t = k.frame as f32 / 60.;
                let flight = (2. * speed / 9.81_f32).min(layer.frames as f32 / 60.);
                let u = (t / flight).min(1.);
                k.position = [side * scale * u, scale * speed * t * (1. - u), 0.];
                // The lit shader's 0.15 gain would black out the unlit GU diffuse.
                k.color = [255, 255, 255, (255. * ((1. - u) * 5.).min(1.)) as u8];
            }
            // s84060 grows along local Y. Retain the FXR growth keys and fan
            // the side spires out instead of laying their long axes on the floor.
            (450111 | 450116, 10 | 11) => {
                let side = k.position[0].signum();
                let tilt = if layer.id == 450116 {
                    -side * 22.5_f32.to_radians()
                } else if layer.config == 10 {
                    22.5_f32.to_radians()
                } else {
                    0.
                };
                k.rotation = [0., 0., tilt];
                k.scale[1] *= ((1. - life) * 4.).min(1.);
            }
            // Hemorrhage proc blood burst (4080): dramatic radial crimson explosion at wound.
            (4080, cfg) => {
                let slot = match cfg {
                    1..=4 => cfg - 1,
                    18..=21 => cfg - 14,
                    _ => 0,
                };
                let angle = (slot as f32) * std::f32::consts::TAU / 8.;
                let radius = (45. + 115. * life) * if cfg >= 18 { 1.15 } else { 0.85 };
                let lift = (if slot % 2 == 0 { 55. } else { -20. }) * life;
                k.position = [radius * angle.cos(), lift, radius * angle.sin()];
                let grow = if cfg >= 18 {
                    0.7 + 0.9 * life
                } else {
                    0.9 + 1.1 * life
                };
                k.scale = [k.scale[0].max(115.) * grow, k.scale[1].max(115.) * grow, 1.];
                let alpha = (255. * ((1. - life) * 2.2).min(1.)) as u8;
                k.color = if cfg >= 18 {
                    [255, 42, 52, alpha]
                } else {
                    [195, 14, 24, alpha]
                };
            }
            _ => {}
        }
    }
}

fn bake_bank(
    source: &Player,
    particle_template: Template,
    motion: &BakedMotions,
    bank: &BankSpec<'_>,
    assets: &mut Vec<Asset>,
) -> Result<()> {
    let mut files = Files::default();
    for (name, data) in &source.sfx {
        files.insert(name, data)?;
    }
    let effects = bank
        .specs
        .iter()
        .map(|spec| Effect {
            file: spec.file.into(),
            duration: spec.duration,
            max_texture_dim: Some(1024),
            scale: spec.scale,
            textures: spec
                .textures
                .iter()
                .map(|&(k, v)| (k.to_owned(), v.to_owned()))
                .collect(),
            configs: spec.configs.to_vec(),
        })
        .collect();
    let plan = Plan {
        name: bank.namespace.into(),
        scale: Some(motion.scale),
        model: None,
        effects,
        sounds: vec![],
        timelines: vec![],
        combat: None,
    };
    let templates = Templates {
        skin: vec![],
        normal: vec![],
        particles: Some(particle_template),
    };
    let (bytes, index) = plan.build_with_particles(
        &files,
        Target {
            hunter: None,
            profile: &Profile::default(),
            templates: &templates,
            motion: None,
        },
        |layer, keys| gravity_curves(layer, keys, motion),
    )?;
    for entry in arc::entries(&bytes)? {
        if entry.kind != particle::PEL {
            assets.push(asset(entry.name, entry.kind, entry.unpack()?));
        }
    }
    let template = templates
        .particles
        .as_ref()
        .context("missing PEL template")?;
    let mut paths = Vec::new();

    // Build contiguous (first_selector, layer_count) route table in spec order.
    let mut routes = Vec::new();
    let mut cursor = 0usize;
    for spec in bank.specs {
        let count = index.effects[cursor..]
            .iter()
            .take_while(|layer| layer.id == spec.fxr_id)
            .count();
        anyhow::ensure!(
            count == spec.configs.len(),
            "FXR {} produced an unexpected layer count in {}",
            spec.fxr_id,
            bank.namespace
        );
        let first = paths.len();
        paths.extend(
            index.effects[cursor..cursor + count]
                .iter()
                .map(|layer| layer.path.clone()),
        );
        if spec.fxr_id == 450115 {
            // The blade and the ground lightning use the same s33025_a atlas.
            let fx = Fxr::parse(&source.sfx[spec.file])?;
            let texture = trail_texture(&fx, 3)?;
            let atlas = &index
                .effects
                .iter()
                .find(|fx| fx.id == 450116 && fx.texture == texture)
                .context("missing Ruins lightning atlas")?
                .atlas;
            paths.push(ruins::blade_arc(motion.ruins_arc, atlas, template, assets)?);
        }
        routes.extend((first as u16).to_le_bytes());
        routes.extend(((paths.len() - first) as u16).to_le_bytes());
        cursor += count;
    }
    anyhow::ensure!(
        cursor == index.effects.len(),
        "unassigned FXR layers in {}",
        bank.namespace
    );
    if bank.namespace == "tarnished_fx_rivers" {
        trail::append(source, motion, template, assets, &mut paths, &mut routes)?;
    }
    assets.push(asset(bank.pel_path, particle::PEL, template.list(&paths)?));
    println!(
        "{} · {} GU layers across {} routes",
        bank.pel_path,
        paths.len(),
        routes.len() / 4
    );
    fs::write(bank.routes_file, routes)?;
    Ok(())
}

pub fn bake(
    source: &Player,
    root: &Path,
    output: &Path,
    motion: &BakedMotions,
    assets: &mut Vec<Asset>,
) -> Result<()> {
    let name = r"effect\pl\w00\w00_000";
    let pel = template(
        root,
        "player/quest/w00.arc",
        particle::PEL,
        r"effect\pel\pl\w00_000",
    )?;
    let efl = template(root, "player/quest/w00.arc", particle::EFL, name)?;
    let base_sc = Template::read(&pel, name, &efl)?;
    let base_ruins = Template::read(&pel, name, &efl)?;
    let base_rivers = Template::read(&pel, name, &efl)?;

    // Starscourge Greatsword retail FXRs:
    // Route 0: 450552 (blade purple gravity lightning attachment)
    // Route 1: 450550 (Starcaller Cry gather vortex)
    // Route 2: 450551 (Starcaller Cry release & contracting pull ring)
    // Route 3: 450553 (Starcaller Cry follow-up shockwave + 3D s83041 dome)
    let starscourge_specs = [
        RouteSpec {
            fxr_id: 450552,
            file: "f000450552.fxr",
            configs: &[3, 5, 6],
            scale: Some(0.55),
            duration: Some(0.5),
            textures: &[],
        },
        RouteSpec {
            fxr_id: 450550,
            file: "f000450550.fxr",
            configs: &[4, 5, 8],
            scale: Some(1.0),
            duration: Some(0.6),
            textures: &[],
        },
        RouteSpec {
            fxr_id: 450551,
            file: "f000450551.fxr",
            configs: &[3, 4, 7, 12, 13, 18],
            scale: Some(2.6),
            duration: Some(0.6),
            textures: &[],
        },
        RouteSpec {
            fxr_id: 450553,
            file: "f000450553.fxr",
            configs: &[3, 4, 5, 6, 7, 8, 9],
            scale: Some(1.5),
            duration: Some(0.8),
            textures: &[],
        },
    ];
    bake_bank(
        source,
        base_sc,
        motion,
        &BankSpec {
            namespace: "tarnished_fx_sc",
            pel_path: r"effect\pel\tarnished\starscourge",
            routes_file: &output.join("starscourge_routes.bin"),
            specs: &starscourge_specs,
        },
        assets,
    )?;

    // Ruins Greatsword retail FXRs:
    // Route 0: 450115 (Wave of Destruction sword gravity charge)
    // Route 1: 450111 (Charged Heavy: lightning, ground dust and erupting stones)
    // Route 2: 450116 (Wave of Destruction: paired spires, debris, lightning and dust)
    let ruins_specs = [
        RouteSpec {
            fxr_id: 450115,
            file: "f000450115.fxr",
            configs: &[2, 4, 5],
            scale: Some(0.7),
            duration: Some(0.6),
            textures: &[],
        },
        RouteSpec {
            fxr_id: 450111,
            file: "f000450111.fxr",
            configs: &[2, 3, 4, 8, 9, 10, 11],
            scale: Some(0.85),
            duration: Some(0.6),
            textures: &[],
        },
        RouteSpec {
            fxr_id: 450116,
            file: "f000450116.fxr",
            configs: &[2, 3, 4, 5, 8, 9, 10, 11, 12, 16],
            scale: Some(1.15),
            duration: Some(0.75),
            textures: &[],
        },
    ];
    bake_bank(
        source,
        base_ruins,
        motion,
        &BankSpec {
            namespace: "tarnished_fx_ruins",
            pel_path: r"effect\pel\tarnished\ruins",
            routes_file: &output.join("ruins_routes.bin"),
            specs: &ruins_specs,
        },
        assets,
    )?;

    // Rivers of Blood retail FXRs:
    // Route 0: 450861 (blade spray); routes 3..8 carry the six blade sweeps.
    // Route 1: 450862 (Corpse Piler blood burst finisher)
    // Route 2: 4080   (Hemorrhage / blood loss proc burst on monster)
    let rivers_specs = [
        RouteSpec {
            fxr_id: 450861,
            file: "f000450861.fxr",
            configs: &[2, 5],
            scale: Some(1.2),
            duration: Some(0.45),
            textures: &[("51002", "s51001_a")],
        },
        RouteSpec {
            fxr_id: 450862,
            file: "f000450862.fxr",
            configs: &[1],
            scale: Some(1.2),
            duration: Some(0.45),
            textures: &[("51002", "s51001_a")],
        },
        RouteSpec {
            fxr_id: 4080,
            file: "f000004080.fxr",
            configs: &[1, 2, 3, 4, 18, 19, 20, 21],
            scale: Some(1.5),
            duration: Some(0.7),
            textures: &[("51012", "s51011_a")],
        },
    ];
    bake_bank(
        source,
        base_rivers,
        motion,
        &BankSpec {
            namespace: "tarnished_fx_rivers",
            pel_path: r"effect\pel\tarnished\rivers",
            routes_file: &output.join("rivers_routes.bin"),
            specs: &rivers_specs,
        },
        assets,
    )?;
    Ok(())
}
