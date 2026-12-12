param(
    [Parameter(Mandatory)][string]$Zig,
    [Parameter(Mandatory)][string]$Native,
    [Parameter(Mandatory)][string]$LegacyTools,
    [Parameter(Mandatory)][string]$FormatTool,
    [Parameter(Mandatory)][string]$IconPng,
    [Parameter(Mandatory)][string]$IconTool,
    [Parameter(Mandatory)][string]$BaseProfile,
    [Parameter(Mandatory)][string]$Save,
    [Parameter(Mandatory)][string]$Assembly,
    [Parameter(Mandatory)][string]$Runtime,
    [string]$ForgeBin,
    [string]$Python = 'python'
)
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../..')).Path
if ($ForgeBin) { $env:Path = (Resolve-Path -LiteralPath $ForgeBin).Path + ';' + $env:Path }
$env:YAMA_ZIG = (Resolve-Path -LiteralPath $Zig).Path
$plugin = Join-Path $repo 'plugins/em019-03-yama-tsukami'
$sdkPlugin = Join-Path $repo 'plugins/mhgu-sdk-runtime'
$previousTarget = $env:CARGO_TARGET_DIR
try {
    # cargo-forge consumes the ELF from each plugin's own target directory.
    $env:CARGO_TARGET_DIR = $null
    foreach ($directory in @($sdkPlugin, $plugin)) {
        Push-Location -LiteralPath $directory
        try {
            cargo forge build --release
            if ($LASTEXITCODE) { throw "Forge build failed in $directory" }
        } finally { Pop-Location }
    }
} finally { $env:CARGO_TARGET_DIR = $previousTarget }
$tex = [IO.Path]::GetFullPath($Assembly + '.tex')
[IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($tex)) | Out-Null
& $IconTool $IconPng $tex
if ($LASTEXITCODE) { throw 'Yama icon conversion failed.' }
$game = Join-Path $BaseProfile 'data'
& $Python -B (Join-Path $PSScriptRoot 'package.py') --native $Native --legacy-tools $LegacyTools --format-tool $FormatTool --icon-tex $tex --nro (Join-Path $plugin 'em019_03_yama_tsukami.nro') --game $game --output $Assembly
if ($LASTEXITCODE) { throw 'Yama content assembly failed.' }
& $Python -B (Join-Path $PSScriptRoot 'prepare_runtime.py') --base $BaseProfile --save $Save --overlay $Assembly --output $Runtime
if ($LASTEXITCODE) { throw 'Yama private profile assembly failed.' }
& (Join-Path $Runtime 'launch.ps1') -CheckOnly
