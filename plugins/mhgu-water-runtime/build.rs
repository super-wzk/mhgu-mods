fn main() {
    if std::env::var("CARGO_CFG_TARGET_ARCH").as_deref() != Ok("arm")
        || std::env::var("CARGO_CFG_TARGET_OS").as_deref() != Ok("switch")
    {
        return;
    }
    let dir = std::env::var("CARGO_MANIFEST_DIR").unwrap();
    println!("cargo:rustc-link-arg=-T{dir}/link/switch32.ld");
    println!("cargo:rustc-link-arg=--build-id=sha1");
    println!("cargo:rerun-if-changed=link/switch32.ld");
    println!("cargo:rerun-if-env-changed=WATER_RUNTIME_NATIVE_DIR");
    let native = std::path::PathBuf::from(
        std::env::var("WATER_RUNTIME_NATIVE_DIR")
            .expect("prepare runtime native objects with tools/em046-02-abyssal-lagiacrus/prepare_native.py"),
    );
    for object in [
        "WaterSwim",
        "WaterQuestAccess",
        "water_shared_sites",
        "guest_runtime",
        "arm_cpu_bridge",
    ] {
        let path = native.join(format!("{object}.o"));
        println!("cargo:rerun-if-changed={}", path.display());
        println!("cargo:rustc-link-arg={}", path.display());
    }
}
