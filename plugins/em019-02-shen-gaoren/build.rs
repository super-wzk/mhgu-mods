use std::{env, path::{Path, PathBuf}, process::Command};

fn run(command: &mut Command) {
    assert!(command.status().expect("start native tool").success(), "native tool failed");
}

fn main() {
    let root = PathBuf::from(env::var_os("CARGO_MANIFEST_DIR").unwrap());
    let out = PathBuf::from(env::var_os("OUT_DIR").unwrap());
    let zig = env::var_os("SHEN_ZIG").expect("set SHEN_ZIG to Zig 0.14.1");
    println!("cargo:rustc-link-arg=-T{}/link/switch32.ld", root.display());
    println!("cargo:rustc-link-arg=--build-id=sha1");
    println!("cargo:rerun-if-changed=link/switch32.ld");
    println!("cargo:rerun-if-changed=native");
    println!("cargo:rerun-if-changed=src");
    println!("cargo:rerun-if-env-changed=SHEN_ZIG");
    println!("cargo:rerun-if-env-changed=SHEN_NATIVE_TRACE");
    fn collect(path: &Path, files: &mut Vec<PathBuf>) {
        for entry in std::fs::read_dir(path).unwrap() {
            let p = entry.unwrap().path();
            if p.is_dir() { collect(&p, files); } else { files.push(p); }
        }
    }
    let mut fp_files = vec![root.join("build.rs")];
    collect(&root.join("src"), &mut fp_files);
    collect(&root.join("native"), &mut fp_files);
    fp_files.sort_by_key(|p| p.strip_prefix(&root).unwrap().to_string_lossy().replace('\\', "/"));
    let mut hash = 0xcbf29ce484222325u64;
    for path in fp_files {
        let rel = path.strip_prefix(&root).unwrap().to_string_lossy().replace('\\', "/");
        for byte in rel.bytes().chain([0]).chain(std::fs::read(path).unwrap()).chain([0]) {
            hash = (hash ^ u64::from(byte)).wrapping_mul(0x100000001b3);
        }
    }
    println!("cargo:rustc-env=SHEN_SOURCE_FINGERPRINT={hash:016x}");
    let trace_flags: &[&str] = if env::var("SHEN_NATIVE_TRACE").as_deref() == Ok("1") {
        &[]
    } else {
        &["-DSHEN_DISABLE_HOT_TRACE"]
    };
    let mut objects = Vec::new();
    for unit in ["sdk_controller.c", "motion_entry.S", "projectile.c", "stage-m1/event3_runtime.c", "stage-m3b/gu_castle_hud.c", "stage-m4/gu_ai_input.c", "stage-m2/gu_hunter_input.c",
        "stage-m4/gu_hit_observer.c", "stage-m2/gu_part_input.c", "stage-m3b/gu_combat_visual.c",
        "stage-m4/back_quest_runtime.c", "stage-m2/gu_auxiliary_adapter.c",
        "stage-m3a/back_surface.c", "stage-m3a/back_fu_carry.c", "stage-m3a/back_fu_contact.c", "back_hooks.c", "facilities.S", "stage-m2/region_hp_runtime.c",
        "stage-m3a/body_adapter.c", "stage-m3a/body_resource.c", "stage-m3a/body_condition.c", "stage-m3a/body_damage.c",
        "stage-m3a/body_attack_runtime.c", "stage-m3a/fu_body_attack.c"] {
        let src = Path::new("native").join(unit);
        let obj = out.join(Path::new(unit).file_stem().unwrap()).with_extension("o");
        run(Command::new(&zig).args([
            "cc", "-target", "arm-freestanding-eabi", "-mcpu=cortex_a9",
            "-marm", "-mfpu=vfpv3-d16", "-mfloat-abi=softfp", "-Os", "-fPIC",
            "-ffp-contract=off", "-fno-vectorize", "-fno-slp-vectorize",
            "-ffreestanding", "-fno-builtin", "-fno-stack-protector", "-fvisibility=hidden",
            "-Inative", "-DSHEN_AREA1_ROUTE", "-DSHEN_AREA1_EXIT", "-DSHEN_AREA2_TRANSFER",
            "-DSHEN_AREA2_ENTRY", "-DSHEN_SDK_STAGE_COORDS", "-DSHEN_MARCH_ROUTE",
            "-DSHEN_FORTRESS_BATTLE", "-DSHEN_FULL_QUEST", "-DSHEN_DEATH_PORT", "-DSHEN_HUNTER_SOURCES",
            "-DSHEN_M2_REACTIONS", "-DSHEN_COMBAT_PARTS", "-DSHEN_COMBAT_VISUAL",
            "-DSHEN_BODY_PORT", "-DSHEN_FOOT_ATTACKS", "-DSHEN_QUEST_BACK", "-DSHEN_BACK_FU_CARRY", "-DSHEN_INTRO",
            "-DSHEN_QUEST_ID=10011580u", "-DSHEN_EM_ID=531u", "-c",
        ]).args(trace_flags).arg(src).arg("-o").arg(&obj));
        objects.push(obj);
    }
    run(Command::new(&zig).args(["ar", "rcs"]).arg(out.join("libshen.a")).args(objects));
    println!("cargo:rustc-link-search=native={}", out.display());
    println!("cargo:rustc-link-lib=static=shen");
}
