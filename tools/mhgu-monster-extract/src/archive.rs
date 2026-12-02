//! GU enemy ARC resources and RomFS discovery.
use flate2::read::ZlibDecoder;
use std::{
    fs,
    io::Read,
    path::{Path, PathBuf},
};

/// Resolve `MHGU_ROMFS` from CLI flag, environment variable, or `.env` in `cwd`.
pub fn resolve_romfs(cli: Option<&Path>, cwd: &Path) -> Option<PathBuf> {
    if let Some(p) = cli {
        return Some(cwd.join(p));
    }
    if let Some(val) = std::env::var_os("MHGU_ROMFS")
        && !val.is_empty()
    {
        return Some(PathBuf::from(val));
    }
    let env_file = cwd.join(".env");
    if let Ok(text) = fs::read_to_string(env_file) {
        for line in text.lines() {
            let line = line.trim();
            if line.starts_with('#') || line.is_empty() {
                continue;
            }
            if let Some(rest) = line.strip_prefix("MHGU_ROMFS=") {
                let val = rest.trim().trim_matches('"').trim_matches('\'');
                if !val.is_empty() {
                    return Some(PathBuf::from(val));
                }
            }
        }
    }
    None
}

pub struct EnemyArchive {
    pub members: Vec<(u32, String)>,
    pub commands: Vec<(String, Vec<u8>)>,
}

pub fn read_enemy_archive(arc_path: &Path) -> Result<EnemyArchive, String> {
    use std::io::{Seek, SeekFrom};
    let mut f = fs::File::open(arc_path).map_err(|e| format!("{}: {e}", arc_path.display()))?;
    let err = |e: std::io::Error| format!("{}: {e}", arc_path.display());
    let mut header = [0u8; 12];
    f.read_exact(&mut header).map_err(err)?;
    if !header.starts_with(b"ARC\0\x11\0") {
        return Err(format!("{}: expected GU ARC v17", arc_path.display()));
    }
    let count = u16::from_le_bytes([header[6], header[7]]) as usize;
    let mut directory = vec![0; 80 * count];
    f.read_exact(&mut directory).map_err(err)?;
    let mut members = Vec::new();
    let mut entries = Vec::new();
    for row in directory.chunks_exact(80) {
        let word = |at: usize| u32::from_le_bytes(row[at..at + 4].try_into().unwrap());
        let name =
            String::from_utf8_lossy(&row[..row[..64].iter().position(|&b| b == 0).unwrap_or(64)])
                .into_owned();
        let ty = word(64);
        if ty == 0x3aabba02 {
            let size = word(72) & 0x1fff_ffff;
            f.seek(SeekFrom::Start(word(76).into())).map_err(err)?;
            let mut packed = Vec::new();
            (&mut f)
                .take(word(68).into())
                .read_to_end(&mut packed)
                .map_err(err)?;
            if packed.len() != word(68) as usize {
                return Err(format!("{name}: truncated ARC member"));
            }
            let bytes = if packed.starts_with(b"EMC\0") {
                packed
            } else {
                let mut data = Vec::new();
                ZlibDecoder::new(packed.as_slice())
                    .take(u64::from(size) + 1)
                    .read_to_end(&mut data)
                    .map_err(err)?;
                data
            };
            if bytes.len() != size as usize || !bytes.starts_with(b"EMC\0") {
                return Err(format!("{name}: invalid rEnemyCmd payload"));
            }
            entries.push((name.clone(), bytes));
        }
        members.push((ty, name));
    }
    Ok(EnemyArchive {
        members,
        commands: entries,
    })
}
