//! Export raw CP932 item descriptions in the requested ID order.
use anyhow::{Context, Result, ensure};
use clap::Parser;
use mhf_resource::pac;
use std::{
    ffi::CStr,
    fs,
    io::{self, Write},
    path::PathBuf,
};

#[derive(Parser)]
struct Args {
    #[arg(long)]
    dat: PathBuf,
    #[arg(required = true)]
    ids: Vec<u16>,
}

fn main() -> Result<()> {
    let args = Args::parse();
    let data = pac::decode(fs::read(args.dat.join("mhfdat.bin"))?)?;
    ensure!(data.starts_with(b"mhf\x1a"), "expected PC mhfdat");
    let offset = |at: usize| -> Result<usize> {
        let bytes = data
            .get(at..)
            .and_then(|tail| tail.first_chunk())
            .with_context(|| format!("invalid mhfdat pointer at {at:#x}"))?;
        Ok(u32::from_le_bytes(*bytes) as usize)
    };
    // This message bank starts with 24 item-menu messages. Item 0
    // follows them, with one string pointer per original item ID.
    let messages = offset(0x12c)?;
    ensure!(messages != 0, "missing item message bank");
    let mut output = io::stdout().lock();
    for id in args.ids {
        let at = offset(messages + 4 * (24 + usize::from(id)))?;
        let text = data
            .get(at..)
            .filter(|_| at != 0)
            .and_then(|tail| CStr::from_bytes_until_nul(tail).ok())
            .with_context(|| format!("missing description for MHF-Z item {id}"))?;
        output.write_all(text.to_bytes_with_nul())?;
    }
    Ok(())
}
