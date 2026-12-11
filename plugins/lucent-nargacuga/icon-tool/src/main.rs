fn main() -> Result<(), Box<dyn std::error::Error>> {
    let args: Vec<_> = std::env::args_os().collect();
    assert_eq!(args.len(), 3, "icon-tool input.png output.tex");
    let icon = image::open(&args[1])?.into_rgba8();
    let tex = mhgu_resource::tex::rgba8(icon.width(), icon.height(), icon.as_raw())?;
    if let Some(parent) = std::path::Path::new(&args[2]).parent() { std::fs::create_dir_all(parent)?; }
    std::fs::write(&args[2], tex)?;
    Ok(())
}
