use crate::{archive, elf};
use mhgu_monster_dsl::{em, emcasm};
use serde_json::json;
use std::{
    fs,
    io::Write,
    path::{Path, PathBuf},
};

pub fn write(path: &Path, data: &[u8], overwrite: bool) -> Result<(), String> {
    if fs::read(path).is_ok_and(|old| old == data) {
        return Ok(());
    }
    use std::sync::atomic::{AtomicUsize, Ordering};
    static SERIAL: AtomicUsize = AtomicUsize::new(0);
    let serial = SERIAL.fetch_add(1, Ordering::Relaxed);
    let temp = path.with_file_name(format!(".em-export-{}-{serial}.tmp", std::process::id()));
    let mut f = fs::OpenOptions::new()
        .write(true)
        .create_new(true)
        .open(&temp)
        .map_err(|e| format!("{}: {e}", temp.display()))?;
    let result = (|| {
        f.write_all(data)?;
        drop(f);
        if overwrite {
            fs::rename(&temp, path)
        } else {
            fs::hard_link(&temp, path)
        }
    })();
    if !overwrite || result.is_err() {
        let _ = fs::remove_file(&temp);
    }
    result.map_err(|e| format!("{}: {e}", path.display()))
}

pub fn sources(kind: u16, bytes: &[u8], class: &str) -> Result<(String, String), String> {
    let source = em::decompile_class(kind, bytes, class).map_err(|e| e.to_string())?;
    let compiled = em::compile(&source).map_err(|e| e.to_string())?;
    let asm = emcasm::disassemble(kind, bytes).map_err(|e| e.to_string())?;
    let (asm_kind, result) = emcasm::assemble(&asm).map_err(|e| e.to_string())?;
    if compiled.kind != kind || asm_kind != kind || compiled.image != bytes || result != bytes {
        return Err("round trip changed the species ID or native image".into());
    }
    Ok((source, asm))
}

fn archives(dir: &Path, files: &mut Vec<PathBuf>) -> Result<(), String> {
    for entry in fs::read_dir(dir).map_err(|e| format!("{}: {e}", dir.display()))? {
        let entry = entry.map_err(|e| e.to_string())?;
        let ty = entry.file_type().map_err(|e| e.to_string())?;
        let p = entry.path();
        if ty.is_dir() {
            archives(&p, files)?;
        } else if ty.is_file() && p.extension().is_some_and(|x| x.eq_ignore_ascii_case("arc")) {
            files.push(p);
        }
    }
    Ok(())
}

pub fn all(
    romfs: &Path,
    output: Option<&Path>,
    asm: bool,
    overwrite: bool,
) -> Result<Vec<PathBuf>, String> {
    let root = romfs.join("nativeNX/arc");
    let mut files = Vec::new();
    archives(&root, &mut files)?;
    files.sort();
    let mut outputs = Vec::new();
    let mut manifest = Vec::new();
    let mut seen = std::collections::BTreeSet::new();
    for file in files {
        let family = file.strip_prefix(&root).unwrap().with_extension("");
        for (name, image) in archive::read_enemy_archive(&file)?.commands {
            let leaf = name.rsplit(['\\', '/']).next().unwrap();
            if leaf.is_empty() || leaf == "." || leaf == ".." {
                return Err(format!("invalid resource path {name}"));
            }
            let stem = if family.starts_with("enemy") {
                family.file_name().unwrap().to_str().unwrap_or("")
            } else {
                leaf
            };
            let id = stem
                .strip_prefix("ems")
                .or_else(|| stem.strip_prefix("em"))
                .and_then(|x| x.split('_').next())
                .and_then(|x| x.parse::<u16>().ok())
                .ok_or_else(|| format!("unknown species ID for {name} in {}", file.display()))?;
            let (source, listing) = sources(id, &image, stem)
                .map_err(|e| format!("{} / {name}: {e}", file.display()))?;
            let rel = family.join(leaf);
            if !seen.insert(rel.clone()) {
                return Err(format!("duplicate output {}", rel.display()));
            }
            if let Some(out) = output {
                let prefix = out.join(&rel);
                fs::create_dir_all(prefix.parent().unwrap()).map_err(|e| e.to_string())?;
                write(&prefix.with_extension("emc"), &image, overwrite)?;
                write(&prefix.with_extension("em"), source.as_bytes(), overwrite)?;
                if asm {
                    write(
                        &prefix.with_extension("emcasm"),
                        listing.as_bytes(),
                        overwrite,
                    )?;
                }
                let mut row = json!({"archive":file.strip_prefix(romfs).unwrap(),"entry":name,"emc":rel.with_extension("emc"),"em":rel.with_extension("em"),"monster_id":id,"bytes":image.len(),"sha256":elf::sha256_hex(&image)});
                if asm {
                    row["emcasm"] = json!(rel.with_extension("emcasm"));
                }
                manifest.push(row);
            }
            outputs.push(rel.with_extension("em"));
        }
    }
    if outputs.is_empty() {
        return Err("no native rEnemyCmd resources found".into());
    }
    if let Some(out) = output {
        let mut data = serde_json::to_vec_pretty(&manifest).map_err(|e| e.to_string())?;
        data.push(b'\n');
        write(&out.join("index.json"), &data, overwrite)?;
    }
    Ok(outputs)
}
