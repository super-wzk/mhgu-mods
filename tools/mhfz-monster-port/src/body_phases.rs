//! Bake per-instance texture banks and Vita material switches into GU draw groups.
use super::{appearance, behavior::Vita};
use anyhow::{Context, Result, bail, ensure};
use mhf_resource::fmod::{self, Component, Fmod};
use mhgu_resource::{
    model::{MeshGroup, SkinLayers, StageVertex},
    mrl::{Material, SkinBlend},
};
use std::{
    collections::{BTreeMap, BTreeSet},
    fmt::Write,
};

#[derive(serde::Deserialize)]
#[serde(deny_unknown_fields)]
pub(super) struct Profile {
    enraged: Vec<usize>,
    awakened: Vec<usize>,
    pub inverse_image: usize,
    overlay_object: usize,
    visibility_directory: u32,
    /// Each pair of consecutive tables applies with the bit clear / set.
    break_bits: Vec<u8>,
}

#[derive(Default)]
pub(super) struct Layout {
    pub draws: BTreeMap<(usize, u32), u16>,
    pub layers: SkinLayers,
    pub blends: BTreeMap<u32, SkinBlend>,
    pub bindings: String,
}

impl Profile {
    fn conditions(&self, vita: &Vita<'_>) -> Result<BTreeMap<(usize, usize), (u16, u16)>> {
        let mut conditions = BTreeMap::new();
        let mut used = 0u16;
        for (pair, &bit) in self.break_bits.iter().enumerate() {
            ensure!(
                bit < 16 && used & (1 << bit) == 0,
                "invalid body break bit {bit}"
            );
            used |= 1 << bit;
            for state in 0..2 {
                let index = (pair * 2 + state).try_into()?;
                for (key, visible) in appearance::table(vita, self.visibility_directory, index)? {
                    ensure!(!visible, "expected hide-only body visibility table {index}");
                    let (required, forbidden) = conditions.entry(key).or_insert((0, 0));
                    if state == 0 {
                        *required |= 1 << bit
                    } else {
                        *forbidden |= 1 << bit
                    }
                }
            }
        }
        Ok(conditions)
    }

    pub fn build(
        &self,
        vita: &Vita<'_>,
        fmod: &Fmod<'_>,
        detached: &[usize],
        groups: &mut [MeshGroup],
        materials: &mut Vec<Material>,
        alpha: &[bool],
    ) -> Result<Layout> {
        let conditions = self.conditions(vita)?;
        let mut layout = Layout::default();
        let mut group_ids = BTreeMap::new();
        let mut used_materials = BTreeSet::new();
        let group_count = groups.len();
        ensure!(
            fmod.objects().count() == group_count + detached.len(),
            "phase layout lost a source object"
        );
        ensure!(
            self.inverse_image < alpha.len()
                && self.enraged.get(self.inverse_image) == Some(&self.inverse_image)
                && self.awakened.get(self.inverse_image) == Some(&self.inverse_image),
            "overlay must use its own texture in every bank"
        );
        let sources = fmod
            .objects()
            .enumerate()
            .filter(|(i, _)| !detached.contains(i));
        for ((source, obj), (body, group)) in sources.zip(groups.iter_mut().enumerate()) {
            let palette = obj
                .components
                .iter()
                .find_map(|c| match c {
                    Component::MaterialList(list) => Some(&list.values),
                    _ => None,
                })
                .context("missing phase material palette")?;
            let render = obj.components.iter().find_map(|c| match c {
                Component::Rendering(r) => Some(&r.words),
                _ => None,
            });
            let blend = match render.map(|r| {
                (
                    r[fmod::SRC_BLEND_WORD],
                    r[fmod::DEST_BLEND_WORD],
                    r[fmod::BLEND_OP_WORD],
                )
            }) {
                None => None,
                Some((2, 3, 0)) => Some(SkinBlend::Alpha),
                Some((0, 7, 0)) if source == self.overlay_object => {
                    Some(SkinBlend::InverseSourceColor)
                }
                Some(state) => bail!("unsupported body blend {state:?} on object {source}"),
            };
            let overlay = source == self.overlay_object;
            if overlay {
                ensure!(
                    blend == Some(SkinBlend::InverseSourceColor),
                    "expected an inverse-color overlay"
                );
                // GU draws (1 - texture) * intensity with vertex alpha = intensity.
                let mut colors = Vec::new();
                for &[r, g, b, a] in &obj.colors().context("missing overlay colors")?.values {
                    ensure!(
                        r == g && g == b && a == 255.,
                        "expected grayscale overlay intensity"
                    );
                    colors.push(StageVertex::encode_rgba([r / 255.; 4]));
                }
                layout.layers.colors.insert(body, colors);
            }
            for (base_id, strip) in std::mem::take(&mut group.strips) {
                let slot = palette
                    .iter()
                    .position(|&id| id == base_id)
                    .context("missing body material")?;
                ensure!(
                    used_materials.insert(base_id) && !palette[slot + 1..].contains(&base_id),
                    "ambiguous phase material {base_id} on object {source}"
                );
                let base = materials
                    .get(base_id as usize)
                    .context("missing phase base material")?;
                let base_name = base.name.clone();
                let image = base.albedo;
                ensure!(
                    overlay == (image == self.inverse_image),
                    "inverse texture used on the wrong body layer"
                );
                let rage = *self
                    .enraged
                    .get(image)
                    .context("missing rage texture mapping")?;
                let awake = *self
                    .awakened
                    .get(image)
                    .context("missing awakened texture mapping")?;
                let mut banks = BTreeMap::<usize, u8>::new();
                for (phase, texture) in [(1, image), (2, rage), (4, awake)] {
                    if !overlay || phase == 4 {
                        *banks.entry(texture).or_default() |= phase;
                    }
                }
                let (required, forbidden) =
                    conditions.get(&(source, slot)).copied().unwrap_or_default();
                for (texture, phases) in banks {
                    ensure!(
                        overlay == (texture == self.inverse_image),
                        "phase bank crosses the inverse layer"
                    );
                    let mat = if texture == image {
                        base_id
                    } else {
                        let id = u32::try_from(materials.len())?;
                        materials.push(Material {
                            name: format!("{base_name}_t{texture}"),
                            albedo: texture,
                            cutout: *alpha.get(texture).context("missing phase texture")?,
                        });
                        id
                    };
                    group.strips.insert(mat, strip.clone());
                    let next = u16::try_from(group_count + group_ids.len())?;
                    let group_id = *group_ids
                        .entry((phases, required, forbidden))
                        .or_insert(next);
                    layout.draws.insert((body, mat), group_id);
                    if let Some(mode) = blend {
                        layout.blends.insert(mat, mode);
                        layout
                            .layers
                            .sort_keys
                            .insert(mat, if overlay { 0x90 } else { 0x10 });
                    }
                }
            }
        }
        ensure!(!layout.layers.colors.is_empty(), "missing body overlay");
        layout
            .bindings
            .push_str("pub const BODY_GROUPS: &[(u16,u8,u16,u16)] = &[\n");
        for ((phases, required, forbidden), group) in group_ids {
            writeln!(
                layout.bindings,
                "    ({group}, {phases}, {required}, {forbidden}),"
            )?;
        }
        layout.bindings.push_str("];\n");
        Ok(layout)
    }
}
