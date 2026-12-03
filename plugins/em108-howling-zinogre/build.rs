fn main() {
    if std::env::var("CARGO_CFG_TARGET_ARCH").as_deref() != Ok("arm")
        || std::env::var("CARGO_CFG_TARGET_OS").as_deref() != Ok("switch")
    {
        return;
    }
    println!("cargo:rerun-if-env-changed=MHFZ_MONSTER_BINDINGS");
    let bindings = std::env::var("MHFZ_MONSTER_BINDINGS")
        .expect("build via package.py to convert Frontier actions");
    println!("cargo:rerun-if-changed={bindings}");
    std::fs::copy(
        bindings,
        std::path::PathBuf::from(std::env::var_os("OUT_DIR").unwrap()).join("bindings.rs"),
    )
    .unwrap();
    let dir = std::env::var("CARGO_MANIFEST_DIR").unwrap();
    println!("cargo:rustc-link-arg=-T{dir}/link/switch32.ld");
    println!("cargo:rustc-link-arg=--build-id=sha1");
    println!("cargo:rerun-if-changed=link/switch32.ld");
}
