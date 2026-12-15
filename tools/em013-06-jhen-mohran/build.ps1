param(
    [string[]]$Plugins = @('em013-06-jhen-mohran'),
    [string]$Lab = $env:MHGU_PORT_LAB
)
$ErrorActionPreference = 'Stop'
$taskRoot = (Resolve-Path "$PSScriptRoot/../..").Path
if (!$Lab) { $Lab = (Resolve-Path "$taskRoot/../..").Path }
$w = if ($env:DAHREN_BUILD) { $env:DAHREN_BUILD } else { "$HOME/MHGU-Jhen-SDK-001" }
$env:CARGO_TARGET_DIR = "$w/official-target"
if (!$env:JHEN_ZIG) {
    $localZig = "$Lab/lucent/tools/zig-0.14.1/ziglang/zig.exe"
    if (Test-Path -LiteralPath $localZig) { $env:JHEN_ZIG = $localZig }
    else { $env:JHEN_ZIG = (Get-Command zig -CommandType Application -ErrorAction Stop).Source }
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
        $wantTarget = (Resolve-Path "$w/official-target").Path
        if (Test-Path target) {
            $curItem = Get-Item target
            if ($curItem.LinkType -and (($curItem.Target -join '') -ne $wantTarget)) {
                [IO.Directory]::Delete((Resolve-Path target).Path)
            }
        }
        if(!(Test-Path target)){ New-Item -ItemType Junction -Path target -Target $wantTarget|Out-Null }
        $ErrorActionPreference="Continue"
        cargo forge build --release *> "$w/official-build-$plugin.log"
        if($LASTEXITCODE -ne 0) { Get-Content "$w/official-build-$plugin.log" -Tail 8; throw "Build failed: $plugin" }
    } finally { Pop-Location }
}
