//! Switch MHGU `rCollision` (`SBC\xff`, version `2015021600`) codec.
//!
//! Emits and decodes the retail stage layout (`v59 = 0` top-level `BVHC`,
//! `v60 = 2` per-object `grco` flat 2D XZ grid + per-pair AABBs), supporting
//! multiple `StageAttr` material rows (`face.stage_index` at `+18`) and all 5
//! stage collision roles (`-a-g00`, `-a-w00`, `-a-g00-shell`, `-a-w00-shell`, `-a-cam`).
use anyhow::{Context, Result, ensure};
use std::collections::HashMap;

/// Unconditional walkable stone ground (`m16a00d-a-g00` / `m02` permanent floor).
pub const GROUND_STAGE_STONE: [u32; 8] = [0x0200_0000, 0x0100_0001, 1, 0, 0, 0, 0, 0];
/// Unconditional walkable dirt/soil ground (`m02` dirt floor).
pub const GROUND_STAGE_DIRT: [u32; 8] = [0x0200_0000, 0x0100_0002, 1, 0, 0, 0, 0, 0];
/// Unconditional walkable grass ground (`m02` grass floor).
pub const GROUND_STAGE_GRASS: [u32; 8] = [0x0200_0000, 0x0100_0004, 1, 0, 0, 0, 0, 0];
/// Unconditional walkable wood/tent ground (`m16a00d-a-g00` stage[0]).
pub const GROUND_STAGE_WOOD: [u32; 8] = [0x0200_0000, 0x0100_000a, 1, 0, 0, 0, 0, 0];
/// Default permanent ground stage row (stone).
pub const GROUND_STAGE: [u32; 8] = GROUND_STAGE_STONE;

/// Blocking wall collision stage row (`-a-w00`).
pub const WALL_STAGE: [u32; 8] = [0x0200_0051, 0, 1, 0, 0, 0, 0, 0];
/// Projectile/shell ground collision stage row (`-a-g00-shell`).
pub const SHELL_GROUND_STAGE: [u32; 8] = [0x0200_0000, 0x0100_0001, 1, 0, 0, 0, 0, 0];
/// Projectile/shell wall collision stage row (`-a-w00-shell`).
pub const SHELL_WALL_STAGE: [u32; 8] = [0x0200_003f, 0, 1, 0, 0, 0, 0, 0];
/// Camera floor/wall collision stage row (`-a-cam`).
pub const CAMERA_STAGE: [u32; 8] = [0x0200_0000, 0, 1, 0, 0, 0, 0, 0];

/// Default surface edge attribute for walkable ground faces.
pub const GROUND_SURFACE_ATTR: u32 = 0x0000_0101;
/// Default surface edge attribute for blocking wall faces.
pub const WALL_SURFACE_ATTR: u32 = 0x0001_0002;
/// Default surface attribute for camera collision faces (`m16a00d-a-cam` / `m16a01d-a-cam`).
pub const CAMERA_SURFACE_ATTR: u32 = 0x0000_0100;

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct CollisionTriangle {
    pub v: [[f32; 3]; 3],
    pub surface_attr: u32,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct StageCollisionTriangle {
    pub v: [[f32; 3]; 3],
    pub stage_index: u16,
    pub surface_attr: u32,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Aabb {
    pub min: [f32; 3],
    pub max: [f32; 3],
}

impl Aabb {
    fn empty() -> Self {
        Self {
            min: [f32::INFINITY; 3],
            max: [f32::NEG_INFINITY; 3],
        }
    }
    fn include_point(&mut self, p: [f32; 3]) {
        for k in 0..3 {
            self.min[k] = self.min[k].min(p[k]);
            self.max[k] = self.max[k].max(p[k]);
        }
    }
    fn from_tri(v: &[[f32; 3]; 3]) -> Self {
        let mut b = Self::empty();
        for &p in v {
            b.include_point(p);
        }
        for k in 0..3 {
            if (b.max[k] - b.min[k]).abs() < 1.0 {
                b.min[k] -= 0.5;
                b.max[k] += 0.5;
            }
        }
        b
    }
}

/// 112-byte 4-way QBVH node (`BVHC` type 1).
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct QbvhNode {
    pub child_types: [u8; 4],
    pub child_indices: [u16; 4],
    pub pad: u32,
    pub min_x: [f32; 4],
    pub min_y: [f32; 4],
    pub min_z: [f32; 4],
    pub max_x: [f32; 4],
    pub max_y: [f32; 4],
    pub max_z: [f32; 4],
}

impl QbvhNode {
    fn write(&self, out: &mut Vec<u8>) {
        out.extend_from_slice(&self.child_types);
        for &idx in &self.child_indices {
            out.extend_from_slice(&idx.to_le_bytes());
        }
        out.extend_from_slice(&self.pad.to_le_bytes());
        for arr in [
            &self.min_x,
            &self.min_y,
            &self.min_z,
            &self.max_x,
            &self.max_y,
            &self.max_z,
        ] {
            for &f in arr {
                out.extend_from_slice(&f.to_le_bytes());
            }
        }
    }
}

fn write_bvhc(out: &mut Vec<u8>, bbox: Aabb, nodes: &[QbvhNode]) {
    out.extend_from_slice(b"BVHC");
    out.extend_from_slice(&2008_1201_00u32.to_le_bytes());
    out.extend_from_slice(&1u32.to_le_bytes());
    out.extend_from_slice(&0u32.to_le_bytes());
    for f in [bbox.min[0], bbox.min[1], bbox.min[2], 0.0] {
        out.extend_from_slice(&f.to_le_bytes());
    }
    for f in [bbox.max[0], bbox.max[1], bbox.max[2], 0.0] {
        out.extend_from_slice(&f.to_le_bytes());
    }
    out.extend_from_slice(&(nodes.len() as u32).to_le_bytes());
    out.extend_from_slice(&[0u8; 12]);
    for node in nodes {
        node.write(out);
    }
}

/// Build an MHGU `SBC\xff` (`rCollision`, version `2015021600`) binary with one `StageAttr` row.
pub fn build_sbc(triangles: &[CollisionTriangle], stage_row: [u32; 8]) -> Result<Vec<u8>> {
    let converted: Vec<StageCollisionTriangle> = triangles
        .iter()
        .map(|t| StageCollisionTriangle {
            v: t.v,
            stage_index: 0,
            surface_attr: t.surface_attr,
        })
        .collect();
    build_sbc_multi(&converted, &[stage_row])
}

/// Build an MHGU `SBC\xff` (`rCollision`, version `2015021600`) binary with multiple `StageAttr` rows.
pub fn build_sbc_multi(
    triangles: &[StageCollisionTriangle],
    stage_rows: &[[u32; 8]],
) -> Result<Vec<u8>> {
    ensure!(!triangles.is_empty(), "SBC requires at least one triangle");
    ensure!(!stage_rows.is_empty(), "SBC requires at least one StageAttr row");
    ensure!(
        triangles.len() <= u16::MAX as usize,
        "SBC supports at most 65535 triangles per object"
    );
    ensure!(
        stage_rows.len() <= u16::MAX as usize,
        "SBC supports at most 65535 StageAttr rows"
    );

    let mut verts: Vec<[f32; 3]> = Vec::new();
    let mut vmap: HashMap<(i32, i32, i32), u16> = HashMap::new();
    let mut face_verts: Vec<[u16; 3]> = Vec::with_capacity(triangles.len());
    let mut face_normals: Vec<[f32; 3]> = Vec::with_capacity(triangles.len());
    let mut prim_boxes: Vec<Aabb> = Vec::with_capacity(triangles.len());
    let mut total_box = Aabb::empty();

    for (ti, tri) in triangles.iter().enumerate() {
        ensure!(
            (tri.stage_index as usize) < stage_rows.len(),
            "triangle {ti} references out-of-range stage_index {}",
            tri.stage_index
        );
        let mut idx = [0u16; 3];
        for (k, &p) in tri.v.iter().enumerate() {
            let key = (
                (p[0] * 10.0).round() as i32,
                (p[1] * 10.0).round() as i32,
                (p[2] * 10.0).round() as i32,
            );
            let vi = if let Some(&existing) = vmap.get(&key) {
                existing
            } else {
                ensure!(verts.len() < u16::MAX as usize, "SBC vertex limit exceeded");
                let id = verts.len() as u16;
                verts.push(p);
                vmap.insert(key, id);
                id
            };
            idx[k] = vi;
            total_box.include_point(p);
        }
        let e1 = [
            tri.v[1][0] - tri.v[0][0],
            tri.v[1][1] - tri.v[0][1],
            tri.v[1][2] - tri.v[0][2],
        ];
        let e2 = [
            tri.v[2][0] - tri.v[0][0],
            tri.v[2][1] - tri.v[0][1],
            tri.v[2][2] - tri.v[0][2],
        ];
        let mut n = [
            e1[1] * e2[2] - e1[2] * e2[1],
            e1[2] * e2[0] - e1[0] * e2[2],
            e1[0] * e2[1] - e1[1] * e2[0],
        ];
        let len = (n[0] * n[0] + n[1] * n[1] + n[2] * n[2]).sqrt();
        if len > 1e-6 {
            n[0] /= len;
            n[1] /= len;
            n[2] /= len;
        } else {
            n = [0.0, 1.0, 0.0];
        }
        face_verts.push(idx);
        face_normals.push(n);
        prim_boxes.push(Aabb::from_tri(&tri.v));
    }

    for k in 0..3 {
        total_box.min[k] -= 1.0;
        total_box.max[k] += 1.0;
    }

    // Build flat 2D XZ `grco` grid over all pairs (1 pair per triangle).
    let span_x = (total_box.max[0] - total_box.min[0]).max(1.0);
    let span_z = (total_box.max[2] - total_box.min[2]).max(1.0);
    let nx = ((span_x / 250.0).ceil() as usize).clamp(4, 64);
    let nz = ((span_z / 250.0).ceil() as usize).clamp(4, 64);
    let inv_dx = nx as f32 / span_x;
    let inv_dz = nz as f32 / span_z;

    let mut grid_cells: Vec<Vec<u16>> = vec![Vec::new(); nx * nz];
    for (pi, b) in prim_boxes.iter().enumerate() {
        let x0 = (((b.min[0] - total_box.min[0]) * inv_dx).floor() as isize)
            .clamp(0, nx as isize - 1) as usize;
        let x1 = (((b.max[0] - total_box.min[0]) * inv_dx).floor() as isize)
            .clamp(0, nx as isize - 1) as usize;
        let z0 = (((b.min[2] - total_box.min[2]) * inv_dz).floor() as isize)
            .clamp(0, nz as isize - 1) as usize;
        let z1 = (((b.max[2] - total_box.min[2]) * inv_dz).floor() as isize)
            .clamp(0, nz as isize - 1) as usize;
        for iz in z0..=z1 {
            for ix in x0..=x1 {
                grid_cells[ix + nx * iz].push(pi as u16);
            }
        }
    }

    let mut cell_headers: Vec<(u32, u32)> = Vec::with_capacity(nx * nz);
    let mut flat_indices: Vec<u16> = Vec::new();
    for cell in &grid_cells {
        let start = flat_indices.len() as u32;
        let count = cell.len() as u32;
        cell_headers.push((count, start));
        flat_indices.extend_from_slice(cell);
    }

    let top_node = QbvhNode {
        child_types: [0x10; 4],
        child_indices: [0; 4],
        pad: 0,
        min_x: [total_box.min[0]; 4],
        min_y: [total_box.min[1]; 4],
        min_z: [total_box.min[2]; 4],
        max_x: [total_box.max[0]; 4],
        max_y: [total_box.max[1]; 4],
        max_z: [total_box.max[2]; 4],
    };

    let num_objects: u16 = 1;
    let num_stages = stage_rows.len() as u16;
    let num_pairs = triangles.len() as u32;
    let num_faces = triangles.len() as u32;
    let num_verts = verts.len() as u32;
    let extra_bytes: u32 = 112 + (nx * nz * 8) as u32 + (flat_indices.len() * 2) as u32;

    let mut out = Vec::with_capacity(
        extra_bytes as usize
            + 28 * num_pairs as usize
            + 32 * num_faces as usize
            + 16 * num_verts as usize
            + 32 * stage_rows.len()
            + 10 * num_pairs as usize
            + 512,
    );

    // 1. Header (80 bytes)
    out.extend_from_slice(b"SBC\xff");
    out.extend_from_slice(&2015_0216_00u32.to_le_bytes());
    out.extend_from_slice(&0u32.to_le_bytes()); // v59 = 0 (top BVHC)
    out.extend_from_slice(&2u32.to_le_bytes()); // v60 = 2 (per-object grco grid)
    out.extend_from_slice(&num_objects.to_le_bytes());
    out.extend_from_slice(&num_stages.to_le_bytes());
    out.extend_from_slice(&num_pairs.to_le_bytes());
    out.extend_from_slice(&num_faces.to_le_bytes());
    out.extend_from_slice(&num_verts.to_le_bytes());
    out.extend_from_slice(&[0u8; 16]);
    for f in [total_box.min[0], total_box.min[1], total_box.min[2], 0.0] {
        out.extend_from_slice(&f.to_le_bytes());
    }
    for f in [total_box.max[0], total_box.max[1], total_box.max[2], 0.0] {
        out.extend_from_slice(&f.to_le_bytes());
    }
    debug_assert_eq!(out.len(), 80);

    // 2. Extra allocation byte count (4 bytes)
    out.extend_from_slice(&extra_bytes.to_le_bytes());

    // 3. SBCInfo[0] (80 bytes)
    for f in [total_box.min[0], total_box.min[1], total_box.min[2], 0.0] {
        out.extend_from_slice(&f.to_le_bytes());
    }
    for f in [total_box.max[0], total_box.max[1], total_box.max[2], 0.0] {
        out.extend_from_slice(&f.to_le_bytes());
    }
    out.extend_from_slice(&[0u8; 12]);
    out.extend_from_slice(&0u32.to_le_bytes());
    out.extend_from_slice(&num_pairs.to_le_bytes());
    out.extend_from_slice(&0u32.to_le_bytes());
    out.extend_from_slice(&num_faces.to_le_bytes());
    out.extend_from_slice(&0u32.to_le_bytes());
    out.extend_from_slice(&num_verts.to_le_bytes());
    out.extend_from_slice(&0u32.to_le_bytes());
    out.extend_from_slice(&[0u8; 8]);

    // 4. Per-pair AABBs for v60 == 2 (28 bytes each)
    for b in &prim_boxes {
        for f in [b.min[0], b.min[1], b.min[2], 0.0, b.max[0], b.max[1], b.max[2]] {
            out.extend_from_slice(&f.to_le_bytes());
        }
    }

    // 5. Top-level BVHC (v59 == 0)
    write_bvhc(&mut out, total_box, &[top_node]);

    // 6. Faces (32 bytes each)
    for (i, tri) in triangles.iter().enumerate() {
        for f in face_normals[i] {
            out.extend_from_slice(&f.to_le_bytes());
        }
        for vi in face_verts[i] {
            out.extend_from_slice(&vi.to_le_bytes());
        }
        out.extend_from_slice(&tri.stage_index.to_le_bytes());
        out.extend_from_slice(&0u32.to_le_bytes()); // special_attr
        out.extend_from_slice(&tri.surface_attr.to_le_bytes());
        out.extend_from_slice(&0u32.to_le_bytes()); // reserved
    }

    // 7. Vertices (16 bytes each)
    for v in &verts {
        for f in [v[0], v[1], v[2], 0.0] {
            out.extend_from_slice(&f.to_le_bytes());
        }
    }

    // 8. StageAttr rows (32 bytes each)
    for row in stage_rows {
        for w in row {
            out.extend_from_slice(&w.to_le_bytes());
        }
    }

    // 9. Pairs (10 bytes each)
    for i in 0..triangles.len() as u16 {
        out.extend_from_slice(&i.to_le_bytes());
        out.extend_from_slice(&0xffffu16.to_le_bytes());
        out.extend_from_slice(&0xffffu16.to_le_bytes());
        out.extend_from_slice(&0xffffu16.to_le_bytes());
        out.extend_from_slice(&0u16.to_le_bytes());
    }

    // 10. Per-object `grco` flat 2D XZ grid
    out.extend_from_slice(b"grco");
    out.extend_from_slice(&2009_1117_00u32.to_le_bytes());
    for f in [total_box.min[0], total_box.min[1], total_box.min[2], 0.0] {
        out.extend_from_slice(&f.to_le_bytes());
    }
    for f in [total_box.max[0], total_box.max[1], total_box.max[2], 0.0] {
        out.extend_from_slice(&f.to_le_bytes());
    }
    out.extend_from_slice(&(nx as u16).to_le_bytes());
    out.extend_from_slice(&(nz as u16).to_le_bytes());
    out.push(1);
    out.push(1);
    for &(count, start) in &cell_headers {
        out.extend_from_slice(&count.to_le_bytes());
        out.extend_from_slice(&start.to_le_bytes());
    }
    out.extend_from_slice(&(flat_indices.len() as u32).to_le_bytes());
    for &pi in &flat_indices {
        out.extend_from_slice(&pi.to_le_bytes());
    }

    Ok(out)
}

#[derive(Clone, Debug, PartialEq)]
pub struct DecodedFace {
    pub normal: [f32; 3],
    pub vertex_indices: [u16; 3],
    pub stage_index: u16,
    pub special_attr: u32,
    pub surface_attr: u32,
}

#[derive(Clone, Debug, PartialEq)]
pub struct DecodedSbc {
    pub version: u32,
    pub top_accel_kind: u32,
    pub obj_accel_kind: u32,
    pub num_objects: u16,
    pub bbox: Aabb,
    pub faces: Vec<DecodedFace>,
    pub vertices: Vec<[f32; 3]>,
    pub stage_rows: Vec<[u32; 8]>,
    pub grid_dims: Option<(u16, u16)>,
}

fn u16_at(b: &[u8], o: usize) -> Result<u16> {
    Ok(u16::from_le_bytes(b.get(o..o + 2).context("truncated SBC u16")?.try_into()?))
}
fn u32_at(b: &[u8], o: usize) -> Result<u32> {
    Ok(u32::from_le_bytes(b.get(o..o + 4).context("truncated SBC u32")?.try_into()?))
}
fn f32_at(b: &[u8], o: usize) -> Result<f32> {
    Ok(f32::from_bits(u32_at(b, o)?))
}

/// Decode and validate an MHGU `SBC\xff` (`rCollision`) binary.
pub fn decode_sbc(bytes: &[u8]) -> Result<DecodedSbc> {
    ensure!(bytes.len() >= 84 && &bytes[..4] == b"SBC\xff", "invalid SBC header");
    let version = u32_at(bytes, 4)?;
    ensure!(version == 2015_0216_00, "unexpected SBC version {version}");
    let top_accel_kind = u32_at(bytes, 8)?;
    let obj_accel_kind = u32_at(bytes, 12)?;
    let num_objects = u16_at(bytes, 16)?;
    let num_stages = u16_at(bytes, 18)? as usize;
    let num_pairs = u32_at(bytes, 20)? as usize;
    let num_faces = u32_at(bytes, 24)? as usize;
    let num_verts = u32_at(bytes, 28)? as usize;
    let bbox = Aabb {
        min: [f32_at(bytes, 48)?, f32_at(bytes, 52)?, f32_at(bytes, 56)?],
        max: [f32_at(bytes, 64)?, f32_at(bytes, 68)?, f32_at(bytes, 72)?],
    };

    let mut cur = 84 + (num_objects as usize) * 80;
    if obj_accel_kind == 2 {
        cur += num_pairs * 28;
    }
    if top_accel_kind == 0 {
        ensure!(
            bytes.get(cur..cur + 4) == Some(b"BVHC"),
            "missing top-level BVHC at {cur:#x}"
        );
        let bvh_nodes = u32_at(bytes, cur + 48)? as usize;
        cur += 64 + bvh_nodes * 112;
    }

    let mut faces = Vec::with_capacity(num_faces);
    for i in 0..num_faces {
        let r = cur + i * 32;
        let stage_index = u16_at(bytes, r + 18)?;
        ensure!(
            (stage_index as usize) < num_stages,
            "SBC face {i} stage_index {stage_index} >= {num_stages}"
        );
        faces.push(DecodedFace {
            normal: [f32_at(bytes, r)?, f32_at(bytes, r + 4)?, f32_at(bytes, r + 8)?],
            vertex_indices: [
                u16_at(bytes, r + 12)?,
                u16_at(bytes, r + 14)?,
                u16_at(bytes, r + 16)?,
            ],
            stage_index,
            special_attr: u32_at(bytes, r + 20)?,
            surface_attr: u32_at(bytes, r + 24)?,
        });
    }
    cur += num_faces * 32;

    let mut vertices = Vec::with_capacity(num_verts);
    for i in 0..num_verts {
        let r = cur + i * 16;
        vertices.push([f32_at(bytes, r)?, f32_at(bytes, r + 4)?, f32_at(bytes, r + 8)?]);
    }
    cur += num_verts * 16;

    let mut stage_rows = Vec::with_capacity(num_stages);
    for i in 0..num_stages {
        let r = cur + i * 32;
        let mut row = [0u32; 8];
        for (k, slot) in row.iter_mut().enumerate() {
            *slot = u32_at(bytes, r + k * 4)?;
        }
        stage_rows.push(row);
    }
    cur += num_stages * 32 + num_pairs * 10;

    let grid_dims = if obj_accel_kind == 2 && num_objects >= 1 {
        ensure!(
            bytes.get(cur..cur + 4) == Some(b"grco"),
            "missing grco header at {cur:#x}"
        );
        let nx = u16_at(bytes, cur + 40)?;
        let nz = u16_at(bytes, cur + 42)?;
        Some((nx, nz))
    } else {
        None
    };

    Ok(DecodedSbc {
        version,
        top_accel_kind,
        obj_accel_kind,
        num_objects,
        bbox,
        faces,
        vertices,
        stage_rows,
        grid_dims,
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn grco_grid_and_multi_stage_roundtrip() {
        let rows = [GROUND_STAGE_STONE, GROUND_STAGE_DIRT, GROUND_STAGE_GRASS];
        let mut tris = Vec::new();
        for i in 0..25 {
            let x = (i as f32) * 100.0;
            tris.push(StageCollisionTriangle {
                v: [[x, 0.0, 0.0], [x + 50.0, 0.0, 0.0], [x, 0.0, 50.0]],
                stage_index: (i % 3) as u16,
                surface_attr: GROUND_SURFACE_ATTR,
            });
        }
        let sbc = build_sbc_multi(&tris, &rows).unwrap();
        let dec = decode_sbc(&sbc).unwrap();
        assert_eq!(dec.stage_rows, rows);
        assert_eq!(dec.faces.len(), 25);
        assert_eq!(dec.faces[0].stage_index, 0);
        assert_eq!(dec.faces[1].stage_index, 1);
        assert_eq!(dec.faces[2].stage_index, 2);
        // Ensure unconditional permanent bit (`0x0200_0000`, NOT Sanctuary's `0x0200_0004`).
        assert_eq!(GROUND_STAGE[0], 0x0200_0000);
        assert!(dec.grid_dims.is_some());
    }
}
