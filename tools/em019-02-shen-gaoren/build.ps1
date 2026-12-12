param(
    [Parameter(Mandatory=$true)][string]$SourceRepo,
    [Parameter(Mandatory=$true)][string]$Native,
    [Parameter(Mandatory=$true)][string]$Output,
    [Parameter(Mandatory=$true)][string]$Icon,
    [Parameter(Mandatory=$true)][string]$IconTex,
    [Parameter(Mandatory=$true)][string]$LucentFormats,
    [string]$Python = 'python',
    [string]$Zig = $env:SHEN_ZIG,
    [string[]]$ToolDirectories = @()
)
$ErrorActionPreference = 'Stop'
$repo = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
if (Test-Path -LiteralPath $Output) { throw 'Use a fresh output directory.' }
if (!$Zig -or !(Test-Path -LiteralPath $Zig)) { throw 'Set -Zig to Zig 0.14.1.' }
$env:SHEN_ZIG = $Zig
if ($ToolDirectories.Count) { $env:Path = ($ToolDirectories -join ';') + ';' + $env:Path }
foreach ($plugin in @('mhgu-sdk-runtime','em019-02-shen-gaoren')) {
    Push-Location (Join-Path $repo "plugins/$plugin")
    try {
        cargo forge build --release
        if ($LASTEXITCODE -ne 0) { throw "Build failed for $plugin." }
    } finally { Pop-Location }
}
& $Python (Join-Path $PSScriptRoot 'package.py') --source-repo $SourceRepo --native $Native --output $Output --icon $Icon --icon-tex $IconTex --lucent-formats $LucentFormats
if ($LASTEXITCODE -ne 0) { throw 'Assembly failed.' }
