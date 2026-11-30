//! Weapon 11 Extreme HUD, taken from the quads at FZ 827AD00C. The two
//! small fill strips have independent amounts and share one GU texture.
use anyhow::Result;
use mhf_resource::{image, pac};
use std::path::Path;

const CELL: usize = 96;
const COLUMNS: usize = 5;
const WIDTH: usize = CELL * COLUMNS;
const CANVAS: usize = 144;
const HEIGHT: usize = 48;

struct Tile<'a> {
    source: &'a image::Image,
    pixels: Vec<u8>,
    origin: [i32; 2],
}

impl Tile<'_> {
    fn pixel(&mut self, x: i32, y: i32, rgba: [u8; 4]) {
        let (x, y) = (x - self.origin[0], y - self.origin[1]);
        if !(0..CANVAS as i32).contains(&x) || !(0..HEIGHT as i32).contains(&y) || rgba[3] == 0 {
            return;
        }
        let at = 4 * (y as usize * CANVAS + x as usize);
        let dst = &mut self.pixels[at..at + 4];
        let alpha = u32::from(rgba[3]);
        let back = u32::from(dst[3]) * (255 - alpha) / 255;
        for i in 0..3 {
            dst[i] =
                ((u32::from(rgba[i]) * alpha + u32::from(dst[i]) * back) / (alpha + back)) as u8;
        }
        dst[3] = (alpha + back) as u8;
    }

    fn quad(&mut self, x: i32, y: i32, u: usize, v: usize, width: usize, height: usize) {
        for dy in 0..height {
            for dx in 0..width {
                let i = 4 * ((v + dy) * self.source.width as usize + u + dx);
                self.pixel(
                    x + dx as i32,
                    y + dy as i32,
                    self.source.rgba[i..i + 4].try_into().unwrap(),
                );
            }
        }
    }

    fn base(&mut self, long: bool, timer: usize) {
        self.quad(
            105,
            50,
            182,
            if long { 173 } else { 198 },
            if long { 70 } else { 37 },
            24,
        );
        self.quad(186, 36, 136, 173, 27, 45);
        // 81ED4194 paints a sixteen-sector timer behind the dial cover.
        if timer != 0 {
            for y in -20i32..=20 {
                for x in -20i32..=20 {
                    let angle = f32::atan2(x as f32, -y as f32).rem_euclid(std::f32::consts::TAU);
                    if x * x + y * y <= 400 && angle < std::f32::consts::TAU * timer as f32 / 16. {
                        self.pixel(210 + x, 58 + y, [235, 235, 235, 255]);
                    }
                }
            }
        }
        self.quad(178, 36, 0, 132, 54, 45);
        for n in 0..4 {
            self.quad(211 + 24 * n, 65, 0, 178, 33, 16);
        }
        self.quad(308, 65, 55, 157, 40, 17);
        self.quad(218, 36, 0, 223, 31, 26);
        for n in 0..4 {
            self.quad(249 + 28 * n, 36, 31, 223, 28, 26);
        }
        self.quad(361, 37, 220, 199, 21, 19);
    }

    fn ex(&mut self, x: i32, width: usize, full: bool, color: [u8; 4]) {
        for dy in 1..11 {
            for dx in 0..width {
                self.pixel(x + dx as i32, dy, color);
            }
        }
        if full {
            self.quad(x, 0, 218, 235, 28, 12);
        }
    }
}

pub(super) fn texture(dat: &Path, color: [u8; 4]) -> Result<Vec<u8>> {
    let bundle = pac::decode(crate::read(&dat.join("mhf.bin"))?)?;
    let source = image::decode(&pac::member(&bundle, 4)?)?;
    let mut atlas = vec![0; WIDTH * 1024 * 4];
    let mut tile = Tile {
        source: &source,
        pixels: vec![0; CANVAS * HEIGHT * 4],
        origin: [0, 0],
    };
    for frame in 0..126 {
        tile.origin = [0, 0];
        tile.pixels.fill(0);
        match frame {
            0..=33 => {
                tile.origin = [105, 36];
                tile.base(frame >= 17, frame % 17);
            }
            34 => {
                tile.origin = [249, 36];
                tile.base(false, 0);
            }
            35..=39 => {
                for n in 0..frame - 34 {
                    tile.quad(24 * n as i32, 0, 115, 247, 19, 8);
                }
            }
            40..=63 => tile.quad(0, 0, 219, 247, frame - 39, 8),
            64..=68 => {
                for n in 0..frame - 63 {
                    tile.ex(28 * n as i32, 28, true, color);
                }
            }
            69..=96 => tile.ex(0, frame - 68, false, color),
            97..=101 => {
                for n in 0..frame - 96 {
                    tile.quad(24 * n as i32, 0, 231, 105, 23, 11);
                }
            }
            102..=125 => tile.quad(0, 0, 231, 105, frame - 101, 11),
            _ => continue,
        }
        for y in 0..32 {
            for x in 0..CELL {
                let src = 4 * ((y * 3 / 2) * CANVAS + x * 3 / 2);
                let dst = 4 * ((frame / COLUMNS * 32 + y) * WIDTH + frame % COLUMNS * CELL + x);
                atlas[dst..dst + 4].copy_from_slice(&tile.pixels[src..src + 4]);
            }
        }
    }
    mhgu_resource::tex::rgba8_unmipped(WIDTH as u32, 1024, &atlas)
}
