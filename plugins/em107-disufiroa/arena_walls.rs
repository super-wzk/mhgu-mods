// Host-side st360 conversion. The lower horizontal edge of each tall
// quad is wound with the playable side on its left. Follow that face from
// a shared endpoint. The first crossing ahead is the next inner corner;
// intersections farther along the discarded extensions are irrelevant.
fn trim_arena_walls(walls: &mut [StageCollisionTriangle]) -> Result<()> {
    use glam::DVec2;
    let xz = |p: [f32; 3]| DVec2::new(p[0] as f64, p[2] as f64);
    let top = walls.iter().flat_map(|t| t.v).map(|p| p[1]).fold(f32::MIN, f32::max);
    let mut edges = Vec::new();
    for tri in walls.iter().filter(|t| t.v.iter().any(|p| p[1] == top)) {
        for i in 0..3 {
            let a = tri.v[i];
            let b = tri.v[(i + 1) % 3];
            if a[1] == b[1] && a[1] < top {
                edges.push((xz(a), xz(b)));
            }
        }
    }
    ensure!(edges.len() == 53, "st360 inner walls changed");
    let start = edges.iter().position(|(a, _)| edges.iter().any(|(_, b)| a == b))
        .context("st360 missing shared corner")?;
    let mut visited = vec![false; edges.len()];
    let mut cuts = Vec::new();
    let mut current = start;
    let mut entry = 0.;
    for _ in 0..edges.len() {
        ensure!(!visited[current], "st360 short wall loop");
        visited[current] = true;
        let (a, b) = edges[current];
        let d = b - a;
        let mut end = 1.;
        let mut next = edges.iter().position(|&(c, _)| b == c).map(|j| (j, 0.));
        for (j, &(c, f)) in edges.iter().enumerate() {
            let e = f - c;
            let det = d.perp_dot(e);
            if det <= 0. {
                continue;
            }
            let t = (c - a).perp_dot(e) / det;
            let u = (c - a).perp_dot(d) / det;
            if entry < t && t < end && 0. < u && u < 1. {
                end = t;
                next = Some((j, u));
            }
        }
        let (j, u) = next.context("st360 open wall loop")?;
        if end < 1. {
            // Round the common corner once for both quads and both heights.
            let corner = (a + end * d).as_vec2();
            cuts.push((b, corner));
            cuts.push((edges[j].0, corner));
        }
        current = j;
        entry = u;
    }
    ensure!(current == start && entry == 0. && cuts.len() == 48, "st360 perimeter changed");
    for tri in walls.iter_mut().filter(|t| t.v.iter().any(|p| p[1] == top)) {
        for p in &mut tri.v {
            if let Some((_, corner)) = cuts.iter().find(|(old, _)| *old == xz(*p)) {
                p[0] = corner.x;
                p[2] = corner.y;
            }
        }
    }
    Ok(())
}
