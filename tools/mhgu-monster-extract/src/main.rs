mod elf;
mod emc;
mod lifter;
mod profile;

use clap::Parser;
use mhgu_sdk::monster::MonsterKind;
use std::{
    env, fs,
    path::{Path, PathBuf},
    process::ExitCode,
};

#[derive(Debug, Default, Parser)]
#[command(
    version,
    about = "Export MHGU monster behavior metadata and rule skeleton without starting the game"
)]
struct Args {
    /// Path to MHGU 1.4 main.elf (default: mhgu/main.elf)
    #[arg(long = "elf", value_name = "FILE")]
    elf_path: Option<PathBuf>,
    /// Path to MHGU RomFS root (default: MHGU_ROMFS env var or .env)
    #[arg(long = "romfs", value_name = "DIRECTORY")]
    romfs_dir: Option<PathBuf>,
    /// Output root directory (default: monster-export)
    #[arg(short = 'o', long = "out", value_name = "DIRECTORY")]
    out_dir: Option<PathBuf>,
    /// Optional quest map ID for scoped export
    #[arg(long)]
    map: Option<u16>,
    /// Overwrite generated files in an existing export directory
    #[arg(long)]
    overwrite: bool,
    /// Export all mapped GU monsters (large and small)
    #[arg(long)]
    all: bool,
    /// Monster kind ID (e.g. 1 for uEm001_00); required unless --all is set
    kind: Option<u16>,
}

fn enemy_stem(class_name: &str) -> String {
    class_name
        .strip_prefix('u')
        .unwrap_or(class_name)
        .to_ascii_lowercase()
}

fn export_dir(out_root: &Path, class_name: &str) -> PathBuf {
    out_root.join("enemy").join(enemy_stem(class_name))
}

fn format_profile(extracted: &profile::ExtractedMonster, map: Option<u16>) -> String {
    let mut out = format!(
        "// MHGU Monster Behavior Skeleton\n// class = \"{}\"\n",
        extracted.class_name,
    );
    if let Some(map_id) = map {
        out.push_str(&format!("// map = {map_id}\n"));
    }
    out.push_str("\n// Overridden uEnemy vtable slots (slot 127 = sub_76154 action remap)\n");
    for ov in &extracted.overrides {
        out.push_str(&format!(
            "// slot {:3} (+{:#05x}): {:#010x} -> {:#010x}\n",
            ov.slot,
            ov.slot * 4,
            ov.base_fn,
            ov.override_fn
        ));
    }
    out.push_str("\n// Lifted behavior DSL rules (slot 127 remap + slots 130/132 + rEnemyCmd)\n");
    out.push_str(&format!("mbh 1;\nmonster {};\n\n", extracted.kind.get()));
    out.push_str(&lifter::format_lifted_program(
        &extracted.lifted_rules,
        &extracted.lifted_thinks,
    ));
    out.push_str(&emc::format_emc_rules(
        &extracted.emc_thinks,
        &extracted.emc_combos,
    ));
    out
}

fn write_export(
    dir: &Path,
    profile_text: &str,
    mbhb_bytes: &[u8],
    report: &str,
    overwrite: bool,
) -> Result<PathBuf, String> {
    if let Some(parent) = dir.parent() {
        fs::create_dir_all(parent).map_err(|e| e.to_string())?;
    }
    let created = match fs::create_dir(dir) {
        Ok(()) => true,
        Err(err)
            if overwrite
                && err.kind() == std::io::ErrorKind::AlreadyExists
                && fs::symlink_metadata(dir).is_ok_and(|m| m.file_type().is_dir()) =>
        {
            false
        }
        Err(err) => {
            return Err(format!(
                "cannot create output directory {}: {err}",
                dir.display()
            ));
        }
    };
    let profile_path = dir.join("main.mbh");
    let write = || -> Result<(), String> {
        fs::write(&profile_path, profile_text).map_err(|e| e.to_string())?;
        fs::write(dir.join("main.mbhb"), mbhb_bytes).map_err(|e| e.to_string())?;
        fs::write(dir.join("export.txt"), report).map_err(|e| e.to_string())?;
        Ok(())
    };
    if let Err(err) = write() {
        if created {
            let _ = fs::remove_dir_all(dir);
        }
        return Err(err);
    }
    Ok(profile_path)
}

fn export_one(
    image: &elf::Image,
    elf_path: &Path,
    romfs: Option<&Path>,
    hash: &str,
    out_root: &Path,
    def: profile::MonsterDef,
    map: Option<u16>,
    overwrite: bool,
) -> Result<PathBuf, String> {
    let extracted = profile::extract_def(image, def, romfs)?;

    let mut report = format!(
        "ELF: {}\nSHA-256: {hash}\nProfile: {}\nKind: {}\nSmall: {}\nClass: {}\nVtable VA: {:#010x}\nOverrides: {}\nEMC Thinks: {}\nEMC Combos: {}\nWarnings: {}\n",
        elf_path.display(),
        profile::NAME,
        extracted.kind.get(),
        extracted.is_small,
        extracted.class_name,
        extracted.vtable_va,
        extracted.overrides.len(),
        extracted.emc_thinks.len(),
        extracted.emc_combos.len(),
        extracted.warnings.len(),
    );
    for warning in &extracted.warnings {
        report.push_str(warning);
        report.push('\n');
    }

    let dir = export_dir(out_root, &extracted.class_name);
    let profile_text = format_profile(&extracted, map);
    let compiled = mhgu_monster_dsl::compile(&profile_text)
        .map_err(|err| format!("{} failed validation: {err}", def.class_name))?;
    let mbhb_bytes = mhgu_monster_dsl::encode_mbhb(&compiled);
    write_export(&dir, &profile_text, &mbhb_bytes, &report, overwrite)
}

fn run(args: &Args) -> Result<Vec<PathBuf>, String> {
    let cwd = env::current_dir().map_err(|e| e.to_string())?;
    let elf_path = args
        .elf_path
        .as_ref()
        .map(|p| cwd.join(p))
        .unwrap_or_else(|| cwd.join("mhgu/main.elf"));
    let out_root = args
        .out_dir
        .as_ref()
        .map(|p| cwd.join(p))
        .unwrap_or_else(|| cwd.join("monster-export"));
    let romfs = emc::resolve_romfs(args.romfs_dir.as_deref(), &cwd);

    let defs: Vec<profile::MonsterDef> = if args.all {
        profile::MONSTERS.to_vec()
    } else if let Some(kind) = args.kind {
        vec![profile::lookup(MonsterKind::new(kind))?]
    } else {
        return Err("specify a monster kind ID or pass --all".to_owned());
    };

    let bytes = fs::read(&elf_path).map_err(|e| format!("{}: {e}", elf_path.display()))?;
    let image = elf::Image::parse(bytes)?;
    let hash = image.sha256_hex();

    let mut paths = Vec::with_capacity(defs.len());
    for def in defs {
        paths.push(export_one(
            &image,
            &elf_path,
            romfs.as_deref(),
            &hash,
            &out_root,
            def,
            args.map,
            args.overwrite,
        )?);
    }
    Ok(paths)
}

fn main() -> ExitCode {
    let args = Args::parse();
    match run(&args) {
        Ok(paths) => {
            if paths.len() == 1 {
                println!("Exported {}", paths[0].display());
            } else {
                println!("Exported {} monster DSL skeletons", paths.len());
            }
            ExitCode::SUCCESS
        }
        Err(err) => {
            eprintln!("mhgu-monster-extract: {err}");
            ExitCode::FAILURE
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn export_dir_scopes_enemy_class_paths() {
        let root = Path::new("monster-export");
        assert_eq!(export_dir(root, "uEm001_00"), root.join("enemy/em001_00"));
        assert_eq!(export_dir(root, "uEms001_00"), root.join("enemy/ems001_00"));
    }

    #[test]
    fn sha256_matches_known_vector() {
        assert_eq!(
            elf::sha256_hex(b"abc"),
            "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"
        );
    }
}
