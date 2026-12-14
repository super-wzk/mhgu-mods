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
    println!("cargo:rerun-if-env-changed=WATER_CONTENT_NATIVE_DIR");
    println!("cargo:rerun-if-env-changed=ABYSSAL_NATIVE_DIR");
    let native_dir = std::env::var("WATER_CONTENT_NATIVE_DIR")
        .or_else(|_| std::env::var("ABYSSAL_NATIVE_DIR"))
        .expect("prepare content native objects with tools/em046-02-abyssal-lagiacrus/prepare_native.py");
    let native = std::path::PathBuf::from(native_dir);
    for object in [
        "WaterAbyssal",
        "CeadeusRuntime",
        "ceadeus_actions",
        "ceadeus_gu",
        "ceadeus_ai",
        "DireMiralisRuntime",
        "content_bridge",
    ] {
        let path = native.join(format!("{object}.o"));
        println!("cargo:rerun-if-changed={}", path.display());
        println!("cargo:rustc-link-arg={}", path.display());
    }
}
