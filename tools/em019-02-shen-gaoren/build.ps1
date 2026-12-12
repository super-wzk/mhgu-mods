param(
    [Parameter(Mandatory=$true)][string]$SourceRepo,
    [Parameter(Mandatory=$true)][string]$Native,
    [Parameter(Mandatory=$true)][string]$Output,
    [Parameter(Mandatory=$true)][string]$Icon,
    [string]$Python = 'python',
    [string]$Zig = $env:SHEN_ZIG,
    [string[]]$ToolDirectories = @(),
    [string]$HostLinker = $env:CARGO_TARGET_X86_64_PC_WINDOWS_GNU_LINKER
)
$ErrorActionPreference = 'Stop'
$repo = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
if (Test-Path -LiteralPath $Output) { throw 'Use a fresh output directory.' }
if (!$Zig -or !(Test-Path -LiteralPath $Zig)) { throw 'Set -Zig to Zig 0.14.1.' }
$env:SHEN_ZIG = $Zig
if ($ToolDirectories.Count) { $env:Path = ($ToolDirectories -join ';') + ';' + $env:Path }
if ($HostLinker) { $env:CARGO_TARGET_X86_64_PC_WINDOWS_GNU_LINKER = $HostLinker }
$iconBuild = Join-Path ([IO.Path]::GetDirectoryName([IO.Path]::GetFullPath($Output))) 'shen-icon-build'
$iconTex = Join-Path $iconBuild 'shen.tex'
$oldTarget = $env:CARGO_TARGET_DIR
$env:CARGO_TARGET_DIR = Join-Path $iconBuild 'target'
Push-Location $repo
try {
    cargo run --manifest-path plugins/em037-02-lucent-nargacuga/icon-tool/Cargo.toml --release --locked --target x86_64-pc-windows-gnu -- $Icon $iconTex
    if ($LASTEXITCODE -ne 0) { throw 'Icon conversion failed.' }
} finally { Pop-Location; $env:CARGO_TARGET_DIR = $oldTarget }
foreach ($plugin in @('mhgu-sdk-runtime','em019-02-shen-gaoren')) {
    Push-Location (Join-Path $repo "plugins/$plugin")
    try {
        cargo forge build --release
        if ($LASTEXITCODE -ne 0) { throw "Build failed for $plugin." }
    } finally { Pop-Location }
}
& $Python (Join-Path $PSScriptRoot 'package.py') --source-repo $SourceRepo --native $Native --output $Output --icon $Icon --icon-tex $iconTex
if ($LASTEXITCODE -ne 0) { throw 'Assembly failed.' }

