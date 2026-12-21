// Included by the species-private particle compiler. Keep the original
// PEL selectors in place. Only the re-entry path uses the extra routes.
fn resume_layer(source: &Layer, age: u16) -> Option<Layer> {
    let mut layer = source.clone();
    let elapsed = age.saturating_sub(layer.delay);
    if elapsed >= layer.life {
        return None;
    }
    layer.delay = layer.delay.saturating_sub(age);
    if elapsed == 0 {
        return Some(layer);
    }
    let t = u32::from(elapsed);
    let shift = |keys: &mut Keys| {
        if keys.is_empty() {
            return;
        }
        let initial = sample(keys, t);
        keys.retain_mut(|(k, _)| {
            if *k > t {
                *k -= t;
                true
            } else {
                false
            }
        });
        keys.insert(0, (0, initial));
    };
    shift(&mut layer.scale);
    shift(&mut layer.rotation);
    shift(&mut layer.movement);
    shift(&mut layer.camera_depth);
    // GU integrates successive position differences after birth.
    for (p, d) in layer.position.iter_mut().zip(layer.movement[0].1) {
        *p += d;
    }
    if !layer.wide_spread.is_empty() {
        // These are cumulative displacements, not per-step velocities.
        layer.wide_spread.drain(..usize::from(elapsed / 2));
    }
    for (uv, speed) in layer.uv_origin.iter_mut().zip(layer.uv_speed) {
        *uv += speed * t as f32;
    }
    let idx = layer.color.partition_point(|&(k, _)| k <= t);
    let (k, a) = layer.color[idx.saturating_sub(1)];
    let initial = if let Some(&(end, b)) = layer.color.get(idx) {
        let f = t.saturating_sub(k) as f32 / (end - k) as f32;
        core::array::from_fn(|i| (a[i] as f32 + f * (b[i] as f32 - a[i] as f32)).round() as u8)
    } else {
        a
    };
    layer.color.retain_mut(|(key, _)| {
        if *key > t {
            *key -= t;
            true
        } else {
            false
        }
    });
    layer.color.insert(0, (0, initial));
    layer.life -= elapsed;
    Some(layer)
}
impl Compiler {
    pub fn finish_history(&mut self) -> Result<String> {
        use std::fmt::Write;
        let mut code = String::from(
            "pub fn resume_route(route:usize, age:u16)->usize { if age<2{return route;} match route {",
        );
        let old_delay = self.native_delay;
        self.native_delay = true;
        for (route, layers) in core::mem::take(&mut self.history) {
            let base = self.routes.len() / 4;
            // 6000-frame crystal parents hold their last transform and
            // colour. ChildClock and the owning Parent enforce the true end.
            let end = layers
                .iter()
                .map(|l| {
                    if l.life == 6000 {
                        [
                            l.scale.last().unwrap().0,
                            l.rotation.last().unwrap().0,
                            l.color.last().unwrap().0,
                        ]
                        .into_iter()
                        .max()
                        .unwrap() as u16
                    } else {
                        l.delay + l.life - 1
                    }
                })
                .max()
                .unwrap()
                / 2;
            for i in 1..=end {
                let first = self.count;
                for mut l in layers.iter().filter_map(|l| resume_layer(l, i * 2)) {
                    if let Some((_, index, count)) = l.window {
                        // The frozen pair has the same lifetime on both layers.
                        ensure!(layers.len() == usize::from(count) && self.count == first + index);
                        l.window = Some((first, index, count));
                    }
                    self.layer(l, None)?;
                }
                ensure!(self.count > first);
                self.route(first);
            }
            writeln!(
                code,
                "{route}=>{}+usize::from((age/2).min({end})),",
                base - 1
            )?;
        }
        self.native_delay = old_delay;
        code.push_str("_=>route,}}\n");
        // 146 at 538. Keep the native delayed units, tracking each wide
        // layer independently until birth. No duplicated EFL resources.
        let (first, count) = self.fan.context("missing 1078:14")?;
        writeln!(code, "pub const FAN_BASE:usize={};", self.routes.len() / 4)?;
        for i in 0..count {
            self.routes.extend((first + i).to_le_bytes());
            self.routes.extend(1u16.to_le_bytes());
        }
        // st360 NSO 566, sub 14. Both event lists start scale track 2.
        // GU runs the three authored keys continuously. The extra starts
        // are only for a hunter returning to the area while it is changing.
        writeln!(code, "pub const SKY_DISC:usize={};", self.routes.len() / 4)?;
        for start in 0..=41u16 {
            let first = self.count;
            let mut l = Layer::legacy(0x5003, u16::MAX);
            // NSO 566 mesh 3 uses (SRCALPHA, ONE, ADD). Its atlas has
            // opaque black borders, which must contribute zero light.
            l.blend = Blend::Additive;
            l.facing = Facing::Camera;
            l.scale = vec![(0, [0.8; 3])];
            if start != 0 {
                l.scale.extend([(600, [0.8; 3]), (1200, [0.8 * 1.3; 3])]);
                l = resume_layer(&l, (start - 1) * 30).unwrap();
            }
            self.layer(l, None)?;
            self.route(first);
        }
        Ok(code)
    }
}
