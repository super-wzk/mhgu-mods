param([string[]]$Plugins=@('em011-01-oroshi-kirin'))
$ErrorActionPreference='Stop'
$w=(Resolve-Path "$PSScriptRoot\..\..\..").Path
$env:CARGO_TARGET_DIR="$w\target"
$env:CARGO_NET_OFFLINE="true"
$env:ABYSSAL_NATIVE_DIR="$w\water-native"
$env:TEMP="$w\temp"; $env:TMP=$env:TEMP
$env:ZIG_LOCAL_CACHE_DIR="$w\zig-local";$env:ZIG_GLOBAL_CACHE_DIR="$w\zig-global"
$env:MOLTEN_ZIG=(Resolve-Path "$w\..\lucent\tools\zig-0.14.1\ziglang\zig.exe").Path
$env:SHEN_ZIG=$env:MOLTEN_ZIG
$rustBin="$HOME/.rustup/toolchains/nightly-x86_64-pc-windows-gnu/lib/rustlib/x86_64-pc-windows-gnu/bin/self-contained"
$env:Path="$w/../lucent-sdk-20261211/toolchain/bin;$w/../lucent-sdk-20261211/toolchain;$rustBin;"+$env:Path
$env:CARGO_TARGET_X86_64_PC_WINDOWS_GNU_LINKER="$rustBin/x86_64-w64-mingw32-gcc.exe"
foreach($dir in @($env:TEMP,$env:CARGO_TARGET_DIR)){New-Item -ItemType Directory -Force $dir|Out-Null}
foreach($plugin in $Plugins) {
    Push-Location "$w/mhgu-mods/plugins/$plugin"
    try {
        if(!(Test-Path target)){ New-Item -ItemType Junction -Path target -Target "$w/target"|Out-Null }
        cargo forge build --release *> "$w/build-$plugin.log"
        if($LASTEXITCODE -ne 0) { Get-Content "$w/build-$plugin.log" -Tail 12; throw "Build failed: $plugin" }
        Write-Output "Built $plugin"
    } finally { Pop-Location }
}
