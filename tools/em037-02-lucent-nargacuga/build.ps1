param(
    [Parameter(Mandatory=$true)][string]$SourceRepo,
    [Parameter(Mandatory=$true)][string]$Native,
    [Parameter(Mandatory=$true)][string]$Romfs,
    [Parameter(Mandatory=$true)][string]$Mt022,
    [Parameter(Mandatory=$true)][string]$Icon,
    [Parameter(Mandatory=$true)][string]$Output,
    [string]$Python = 'python',
    [string]$Zig = $env:LUCENT_ZIG,
    [string[]]$ToolDirectories = @(),
    [string]$HostLinker = $env:CARGO_TARGET_X86_64_PC_WINDOWS_GNU_LINKER
)
$ErrorActionPreference = 'Stop'
$lucentRepo = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
if (Test-Path -LiteralPath $Output) { throw 'Use a fresh isolated output directory.' }
if (!$Zig -or !(Test-Path -LiteralPath $Zig)) { throw 'Set -Zig to the Zig 0.14.1 executable.' }
$env:LUCENT_ZIG = $Zig
if ($ToolDirectories.Count) { $env:Path = ($ToolDirectories -join ';') + ';' + $env:Path }
if ($HostLinker) { $env:CARGO_TARGET_X86_64_PC_WINDOWS_GNU_LINKER = $HostLinker }
$lucentDir = Join-Path $lucentRepo 'plugins/em037-02-lucent-nargacuga'
$lucentIconSource = (Resolve-Path -LiteralPath $Icon).Path
$lucentIconOutput = Join-Path $lucentDir 'generated/lucent.tex'
Push-Location $lucentRepo
try {
    cargo run --manifest-path (Join-Path $lucentDir 'icon-tool/Cargo.toml') --release --locked --target x86_64-pc-windows-gnu -- $lucentIconSource $lucentIconOutput
    if ($LASTEXITCODE -ne 0) { throw 'Icon conversion failed.' }
} finally { Pop-Location }
$lucentArgs = @((Join-Path $lucentRepo 'plugins/em037-02-lucent-nargacuga/package.py'),
    '--source-repo',$SourceRepo,'--native',$Native,'--romfs',$Romfs,
    '--mt022',$Mt022,'--icon',$Icon,'--output',$Output)
& $Python @lucentArgs --prepare-only
if ($LASTEXITCODE -ne 0) { throw 'Registration generation failed.' }
foreach ($lucentPlugin in @('mhgu-sdk-runtime','em037-02-lucent-nargacuga')) {
    Push-Location (Join-Path $lucentRepo "plugins/$lucentPlugin")
    try {
        cargo forge build --release
        if ($LASTEXITCODE -ne 0) { throw "Build failed: $lucentPlugin" }
    } finally { Pop-Location }
}
& $Python @lucentArgs
if ($LASTEXITCODE -ne 0) { throw 'Assembly failed.' }
$lucentSdkDir = Join-Path $Output 'sdk/romfs/nativeNX/plugins'
New-Item -ItemType Directory -Path $lucentSdkDir -Force | Out-Null
Copy-Item -LiteralPath (Join-Path $lucentRepo 'plugins/mhgu-sdk-runtime/mhgu_sdk_runtime.nro') -Destination (Join-Path $lucentSdkDir 'mhgu-sdk.nro')
Write-Output 'Built SDK and Lucent, checked source fingerprint, assembled isolated resources. No installation or game launch.'
