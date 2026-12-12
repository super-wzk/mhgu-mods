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
Push-Location $plugin
try {
    cargo forge build --release
    if ($LASTEXITCODE) { throw 'Yama NRO build failed.' }
} finally {
    Pop-Location
}
$tex = [IO.Path]::GetFullPath($Assembly + '.tex')
[IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($tex)) | Out-Null
& $IconTool $IconPng $tex
if ($LASTEXITCODE) { throw 'Yama icon conversion failed.' }
$sdk = Join-Path $BaseProfile 'mods/0-mhgu-sdk/romfs/nativeNX/plugins/mhgu-sdk.nro'
& $Python -B (Join-Path $PSScriptRoot 'package.py') --native $Native --legacy-tools $LegacyTools --format-tool $FormatTool --icon-tex $tex --nro (Join-Path $plugin 'em019_03_yama_tsukami.nro') --sdk $sdk --output $Assembly
if ($LASTEXITCODE) { throw 'Yama content assembly failed.' }
& $Python -B (Join-Path $PSScriptRoot 'prepare_runtime.py') --base $BaseProfile --save $Save --overlay $Assembly --output $Runtime
if ($LASTEXITCODE) { throw 'Yama private profile assembly failed.' }
& (Join-Path $Runtime 'launch.ps1') -CheckOnly
