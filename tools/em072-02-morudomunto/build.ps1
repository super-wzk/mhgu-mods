param(
    [string[]]$Plugins = @('em072-02-morudomunto'),
    [string]$Lab = $env:MHGU_PORT_LAB
)
$ErrorActionPreference = 'Stop'
$taskRoot = (Resolve-Path "$PSScriptRoot/../..").Path
if (!$Lab) { $Lab = (Resolve-Path "$taskRoot/../..").Path }
$w = "$HOME/MHGU-Moru-Main-0f44c0a"
$env:CARGO_TARGET_DIR = "$w/official-target"
if (!$env:MOLTEN_ZIG) {
    $localZig = "$Lab/lucent/tools/zig-0.14.1/ziglang/zig.exe"
    if (Test-Path -LiteralPath $localZig) { $env:MOLTEN_ZIG = $localZig }
    else { $env:MOLTEN_ZIG = (Get-Command zig -CommandType Application -ErrorAction Stop).Source }
}
$rustHome = if ($env:RUSTUP_HOME) { $env:RUSTUP_HOME } else { "$HOME/.rustup" }
$rustBin = "$rustHome/toolchains/nightly-x86_64-pc-windows-gnu/lib/rustlib/x86_64-pc-windows-gnu/bin/self-contained"
$toolchain = "$Lab/lucent-sdk-20261211/toolchain"
$env:Path = "$toolchain/bin;$toolchain;$rustBin;" + $env:Path
if (Test-Path "$rustBin/x86_64-w64-mingw32-gcc.exe") {
    $env:CARGO_TARGET_X86_64_PC_WINDOWS_GNU_LINKER = "$rustBin/x86_64-w64-mingw32-gcc.exe"
}
New-Item -ItemType Directory -Force -Path "$w/official-target"|Out-Null
foreach($plugin in $Plugins) {
    Push-Location "$taskRoot/plugins/$plugin"
    try {
        if(!(Test-Path target)){ New-Item -ItemType Junction -Path target -Target "$w/official-target"|Out-Null }
        cargo forge build --release *> "$w/official-build-$plugin.log"
        if($LASTEXITCODE -ne 0) { Get-Content "$w/official-build-$plugin.log" -Tail 8; throw "Build failed: $plugin" }
    } finally { Pop-Location }
}
