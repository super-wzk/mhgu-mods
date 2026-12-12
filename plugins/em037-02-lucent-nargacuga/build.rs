use std::{env, path::PathBuf, process::Command};
fn run(mut cmd: Command) { assert!(cmd.status().expect("native tool").success(), "native compilation failed"); }
fn main() {
    let manifest = env::var("CARGO_MANIFEST_DIR").unwrap();
    println!("cargo:rustc-link-arg=-T{manifest}/link/switch32.ld");
    println!("cargo:rustc-link-arg=--build-id=sha1");
    println!("cargo:rerun-if-changed=link/switch32.ld");
    println!("cargo:rerun-if-env-changed=LUCENT_ZIG");
    println!("cargo:rerun-if-changed=native");
    println!("cargo:rerun-if-changed=src");
    // Bind the linked NRO to the generated registrations and native sources.
    let root = PathBuf::from(&manifest);
    fn collect(path: &std::path::Path, files: &mut Vec<PathBuf>) {
        for entry in std::fs::read_dir(path).unwrap() {
            let p = entry.unwrap().path();
            if p.is_dir() { collect(&p, files); } else { files.push(p); }
        }
    }
    let mut files = vec![root.join("build.rs")];
    collect(&root.join("src"), &mut files);
    collect(&root.join("native"), &mut files);
    files.sort_by_key(|p| p.strip_prefix(&root).unwrap().to_string_lossy().replace('\\', "/"));
    let mut hash = 0xcbf29ce484222325u64;
    for path in files {
        let rel = path.strip_prefix(&root).unwrap().to_string_lossy().replace('\\', "/");
        for byte in rel.bytes().chain([0]).chain(std::fs::read(path).unwrap()).chain([0]) {
            hash = (hash ^ u64::from(byte)).wrapping_mul(0x100000001b3);
        }
    }
    println!("cargo:rustc-env=LUCENT_SOURCE_FINGERPRINT={hash:016x}");
    let zig = env::var("LUCENT_ZIG").expect("set LUCENT_ZIG to the existing Zig 0.14.1 executable");
    let out = PathBuf::from(env::var_os("OUT_DIR").unwrap());
    let mut objects = Vec::new();
    let units = ["lucent_lucent_fade", "lucent_lucent_services", "lucent_svc_fx",
        "lucent_svc_hitres", "lucent_svc_resources", "lucent_svc_segment", "sdk_adapter"];
    // lucent_quest.c implements old decimal-ID classification: QST4 owns it now.
    for unit in units {
        let obj = out.join(format!("{unit}.o"));
        let mut c = Command::new(&zig);
        c.args(["cc","-target","arm-freestanding-eabihf","-mcpu=cortex_a57","-marm",
            "-mfpu=neon-fp-armv8","-mfloat-abi=hard","-fPIC","-O2","-ffreestanding",
            "-fno-builtin","-fvisibility=hidden","-fno-stack-protector","-Inative",
            "-D__declspec(x)=","-c"])
            .arg(format!("native/{unit}.c")).arg("-o").arg(&obj);
        run(c); objects.push(obj);
    }
    let mut ar = Command::new(zig);
    ar.arg("ar").arg("rcs").arg(out.join("liblucent.a")).args(objects);
    run(ar);
    println!("cargo:rustc-link-search=native={}", out.display());
    println!("cargo:rustc-link-lib=static=lucent");
}
