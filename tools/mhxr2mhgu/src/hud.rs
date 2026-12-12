//! Render the meter's 160×64 cells when no custom atlas is supplied.
//! Frame indices and positions are shared with the plugin's gauge::artwork.
use anyhow::{Result, ensure};
use mhgu_resource::{
    arc::{self, Asset},
    tex,
};
use std::{fs, path::Path};

const WIDTH: usize = 1280;
const HEIGHT: usize = 1024;
type Color = [u8; 4];
const CLEAR: Color = [0; 4];
const INK: Color = [12, 17, 27, 252];
const STEEL: Color = [159, 181, 198, 255];
const EMPTY: Color = [36, 46, 56, 238];
const GOLD: Color = [255, 212, 75, 255];
const RED: Color = [255, 73, 46, 255];
const ICE: Color = [96, 231, 255, 255];

fn bevel(edge: f32, fill: Color) -> Color {
    if edge < 0. {
        CLEAR
    } else if edge < 1.6 {
        INK
    } else if edge < 2.8 {
        STEEL
    } else if edge < 4. {
        INK
    } else {
        fill
    }
}

fn pixel(frame: usize, x: f32, y: f32) -> Color {
    match frame {
        0..=52 => {
            let step = if frame >= 27 {
                frame - 27
            } else {
                frame.min(25)
            };
            let t = (x - 12.) / 140.;
            let dy = y - (29. + 24. * (t - 0.5).powi(2));
            let edge = (12. - dy.abs()).min(x - 8.).min(156. - x);
            let fill = if (t * 5.).fract() < 0.07 {
                INK
            } else if t * 25. > step as f32 {
                EMPTY
            } else if dy < -5. {
                [219, 255, 224, 255]
            } else if frame == 26 {
                [159, 255, 126, 255]
            } else if frame >= 27 {
                [82, 251, 200, 255]
            } else if dy > 3. {
                [32, 156, 63, 255]
            } else {
                [108, 241, 71, 255]
            };
            bevel(edge, fill)
        }
        53..=56 => {
            let x = (x - 23.).abs();
            let y = (y - 26.).abs();
            let d = (0.866 * x + 0.5 * y).max(y);
            let color = [ICE, GOLD, RED, [255, 156, 82, 255]][frame - 53];
            let fill = if d < 6. {
                [255, 252, 213, 255]
            } else if (9.0..12.0).contains(&d) {
                INK
            } else {
                color
            };
            bevel(19. - d, fill)
        }
        57..=62 => {
            let outer = frame >= 60;
            let fill = match frame {
                58 => ICE,
                61 => RED,
                62 => GOLD,
                _ => EMPTY,
            };
            let radius = if outer { 29. } else { 22. };
            let dy = y - 26.;
            let edge = (6. - (x - 13. + 0.013 * dy * dy).abs()).min(radius - dy.abs());
            bevel(edge, fill)
        }
        64..=105 => {
            let step = if frame >= 85 { frame - 85 } else { frame - 64 };
            let dx = x + (y - 8.) * 0.36;
            let edge = (7. - (y - 9.).abs()).min(dx - 3.).min(131. - dx);
            let fill = if dx > 7. + 6. * step as f32 {
                EMPTY
            } else if y < 8. {
                GOLD
            } else if frame >= 85 {
                RED
            } else {
                [255, 141, 33, 255]
            };
            bevel(edge, fill)
        }
        _ => CLEAR,
    }
}

fn render() -> Vec<u8> {
    let mut rgba = vec![0; WIDTH * HEIGHT * 4];
    for frame in 0..=105 {
        for y in 0..64 {
            for x in 0..160 {
                let i = 4 * ((frame / 8 * 64 + y) * WIDTH + frame % 8 * 160 + x);
                rgba[i..i + 4].copy_from_slice(&pixel(frame, x as f32 + 0.5, y as f32 + 0.5));
            }
        }
    }
    rgba
}

pub fn build(root: &Path) -> Result<Asset> {
    let path = root.join("hud_plan_d_atlas.rgba");
    let rgba = if path.is_file() {
        fs::read(path)?
    } else {
        render()
    };
    ensure!(
        rgba.len() == WIDTH * HEIGHT * 4,
        "expected a 1280x1024 RGBA8 HUD atlas"
    );
    Ok(Asset {
        name: r"GUI\xr_ax\gauge".to_owned(),
        kind: arc::TEXTURE,
        data: tex::rgba8_unmipped(WIDTH as u32, HEIGHT as u32, &rgba)?,
    })
}
