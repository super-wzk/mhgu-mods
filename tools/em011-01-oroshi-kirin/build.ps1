param([string]$Zig = $env:MOLTEN_ZIG)
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path "$PSScriptRoot/../..").Path
$work = Split-Path $repo
if (!$Zig) { $Zig = (Get-Command zig -CommandType Application).Source }
$env:MOLTEN_ZIG = (Resolve-Path -LiteralPath $Zig).Path
$env:CARGO_TARGET_DIR = "$work/target"
$env:ZIG_LOCAL_CACHE_DIR = "$work/zig-local"
$env:ZIG_GLOBAL_CACHE_DIR = "$work/zig-global"
$env:TEMP = "$work/temp"
$env:TMP = $env:TEMP
foreach ($dir in @($env:TEMP,$env:CARGO_TARGET_DIR)) {
    New-Item -ItemType Directory -Force $dir | Out-Null
}
$plugin = 'em011-01-oroshi-kirin'
foreach ($inputFile in @('src/scripts.rs','src/pillars.hds','native/Dust.inc','native/Shell11.inc')) {
    if (!(Test-Path -LiteralPath "$repo/plugins/$plugin/$inputFile" -PathType Leaf)) {
        throw "Missing $inputFile. Run commonlarge.py first (see plugins/$plugin/README.md)."
    }
}
Push-Location "$repo/plugins/$plugin"
try {
    if (!(Test-Path target)) {
        New-Item -ItemType Junction -Path target -Target $env:CARGO_TARGET_DIR | Out-Null
    }
    cargo forge build --release *> "$work/build-$plugin.log"
    if ($LASTEXITCODE -ne 0) {
        Get-Content "$work/build-$plugin.log" -Tail 10
        throw "Build failed for $plugin"
    }
    Write-Output "Built $plugin"
} finally { Pop-Location }
python -B "$PSScriptRoot/hooks.py"
if ($LASTEXITCODE -ne 0) { throw 'Hook table generation failed' }
