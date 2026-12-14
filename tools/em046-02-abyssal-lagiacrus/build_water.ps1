<#
.SYNOPSIS
    Clean, reproducible build of both WR06-AB water NRO plugins from repository sources:
      - plugins/mhgu-water-runtime         -> mhgu_water_runtime.nro  (install as mhgu-water-runtime.nro)
      - plugins/em046-02-abyssal-lagiacrus -> em046_02_abyssal_lagiacrus.nro
.DESCRIPTION
    Requires only:
      - Python 3.10+
      - Zig 0.14.1 (-Zig or $env:ZIG / $env:LUCENT_ZIG / PATH)
      - Rust nightly + cargo-forge (+ optional ARMv7 toolchain dir via -Toolchain or $env:MHGU_ARM_TOOLCHAIN)
      - User's legally extracted GU 1.4 flat main binary (-GuMain or $env:GU_MAIN, SHA-256 24c208c395...)
    No pre-built native_out, historical test package, or external legacy repository is required.
#>
param(
    [string]$GuMain = $env:GU_MAIN,
    [string]$Zig = $(if ($env:ZIG) { $env:ZIG } elseif ($env:LUCENT_ZIG) { $env:LUCENT_ZIG } else { '' }),
    [string]$Toolchain = $env:MHGU_ARM_TOOLCHAIN,
    [string]$OutDir = '',
    [switch]$Offline
)

$ErrorActionPreference = 'Stop'
$repoRoot = (Resolve-Path "$PSScriptRoot/../..").Path

if (-not $GuMain) {
    throw "Missing GU 1.4 flat main binary: pass -GuMain <path> or set GU_MAIN environment variable."
}
if (-not (Test-Path -LiteralPath $GuMain)) {
    throw "GU_MAIN file not found: $GuMain"
}
if (-not $Zig) {
    $cmd = Get-Command zig -CommandType Application -ErrorAction SilentlyContinue
    if ($cmd) { $Zig = $cmd.Source }
}
if (-not $Zig -or -not (Test-Path -LiteralPath $Zig)) {
    throw "Missing Zig 0.14.1 executable: pass -Zig <path>, set ZIG/LUCENT_ZIG, or add zig to PATH."
}
if (-not $OutDir) {
    $OutDir = Join-Path $repoRoot 'target\water-native-out'
}

$env:GU_MAIN = (Resolve-Path -LiteralPath $GuMain).Path
$env:ZIG = (Resolve-Path -LiteralPath $Zig).Path
$env:LUCENT_ZIG = $env:ZIG

$rustHome = if ($env:RUSTUP_HOME) { $env:RUSTUP_HOME } else { Join-Path $HOME '.rustup' }
$rustBin = Join-Path $rustHome 'toolchains\nightly-x86_64-pc-windows-gnu\lib\rustlib\x86_64-pc-windows-gnu\bin\self-contained'
$pathParts = @()
if ($Toolchain) {
    $pathParts += (Join-Path $Toolchain 'bin')
    $pathParts += $Toolchain
}
if (Test-Path -LiteralPath $rustBin) {
    $pathParts += $rustBin
    $mingwGcc = Join-Path $rustBin 'x86_64-w64-mingw32-gcc.exe'
    if (Test-Path -LiteralPath $mingwGcc) {
        $env:CARGO_TARGET_X86_64_PC_WINDOWS_GNU_LINKER = $mingwGcc
    }
}
if ($pathParts.Count -gt 0) {
    $env:Path = ($pathParts -join ';') + ';' + $env:Path
}
if ($Offline) {
    $env:CARGO_NET_OFFLINE = 'true'
}

if (Test-Path -LiteralPath $OutDir) {
    Remove-Item -Recurse -Force -LiteralPath $OutDir
}

Write-Host "=== Step 1: prepare_native.py -> $OutDir ==="
python "$PSScriptRoot\prepare_native.py" `
    --output "$OutDir" `
    --zig "$env:ZIG" `
    --gu-main "$env:GU_MAIN"
if ($LASTEXITCODE -ne 0) {
    throw "prepare_native.py failed (exit $LASTEXITCODE)"
}

$env:WATER_RUNTIME_NATIVE_DIR = Join-Path $OutDir 'runtime'
$env:WATER_CONTENT_NATIVE_DIR = Join-Path $OutDir 'content'

foreach ($plugin in @('mhgu-water-runtime', 'em046-02-abyssal-lagiacrus')) {
    Write-Host "=== Step 2: cargo forge build --release ($plugin) ==="
    Push-Location (Join-Path $repoRoot "plugins\$plugin")
    try {
        cargo forge build --release
        if ($LASTEXITCODE -ne 0) {
            throw "cargo forge build failed for $plugin (exit $LASTEXITCODE)"
        }
    } finally {
        Pop-Location
    }
}

$rtNro = Join-Path $repoRoot 'plugins\mhgu-water-runtime\mhgu_water_runtime.nro'
$ctNro = Join-Path $repoRoot 'plugins\em046-02-abyssal-lagiacrus\em046_02_abyssal_lagiacrus.nro'
Write-Host "=== Built both WR06-AB water NROs ==="
Get-FileHash $rtNro, $ctNro
