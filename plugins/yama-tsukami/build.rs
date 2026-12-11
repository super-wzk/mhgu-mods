use std::{env, path::PathBuf, process::Command};

fn run(command: &mut Command) {
    assert!(command.status().expect("start Zig").success(), "native build failed");
}

fn main() {
    let root = PathBuf::from(env::var_os("CARGO_MANIFEST_DIR").unwrap());
    let out = PathBuf::from(env::var_os("OUT_DIR").unwrap());
    let zig = env::var_os("YAMA_ZIG").expect("set YAMA_ZIG to Zig 0.14.1");
    println!("cargo:rerun-if-env-changed=YAMA_ZIG");
    println!("cargo:rerun-if-env-changed=YAMA_DAMAGE_DIAGNOSTICS");
    println!("cargo:rerun-if-changed=native");
    println!("cargo:rerun-if-changed=link/switch32.ld");
    println!("cargo:rustc-link-arg=-T{}/link/switch32.ld", root.display());
    println!("cargo:rustc-link-arg=--build-id=sha1");

    // Legacy code and native GU calls exchange floating-point values in VFP registers.
    // The Forge entry and continuation wrappers exchange only integer arguments.
    let object = out.join("controller.o");
    let mut cc = Command::new(&zig);
    cc.arg("cc");
    if env::var("YAMA_DAMAGE_DIAGNOSTICS").as_deref() == Ok("1") {
        cc.arg("-DYAMA_DAMAGE_DIAGNOSTICS");
    }
    run(cc.args([
        "-target", "arm-freestanding-eabihf", "-mcpu=cortex_a9",
        "-marm", "-mfpu=vfpv3", "-mfloat-abi=hard", "-Os", "-fPIC",
        "-ffp-contract=off", "-fno-vectorize", "-fno-slp-vectorize",
        "-ffreestanding", "-fno-builtin", "-fno-stack-protector",
        "-fvisibility=hidden", "-ffunction-sections", "-fdata-sections",
        "-DM1_DAMAGE_TRACE", "-DM1_LIVE_RECOVERY", "-DM1_BOOTSTRAP", "-DM2_COMBAT",
        "-DM2_SUCTION", "-DYAMA_FU_30HZ", "-DM2_STORM", "-DM2_BUGS",
        "-DM2_REMAINING", "-DM2_NATURAL", "-DM2_TARGETS", "-DM2_SENSING",
        "-DM2_THREAT", "-DYAMA_POSE82", "-DYAMA_BACK90",
        "-c", "native/yama_m1_adapter.c", "-o",
    ]).arg(&object));
    run(Command::new(zig).args(["ar", "rcs"]).arg(out.join("libyama.a")).arg(object));
    println!("cargo:rustc-link-search=native={}", out.display());
    println!("cargo:rustc-link-lib=static=yama");
}
