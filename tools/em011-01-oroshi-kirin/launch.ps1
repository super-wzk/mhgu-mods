param([switch]$CheckOnly, [switch]$SdkLast)
$ErrorActionPreference = 'Stop'
$profile = $PSScriptRoot
$game = Join-Path $profile 'mhgurecomp.exe'
$launchLog = Join-Path $profile 'launcher.log'
$gameFiles = @($game, (Join-Path $profile 'mhgugame.dll'), (Join-Path $profile 'data/exefs/main'))
foreach ($file in $gameFiles) {
    if (!(Test-Path -LiteralPath $file -PathType Leaf)) { throw "Game file missing: $file" }
}
if (!(Test-Path -LiteralPath (Join-Path $profile 'data/romfs') -PathType Container)) {
    throw 'Game RomFS directory missing.'
}
$manifest = Get-Content -LiteralPath (Join-Path $profile 'test-manifest.json') -Raw -Encoding UTF8 | ConvertFrom-Json
$save = [IO.Path]::GetFullPath((Join-Path $profile 'save'))
$config = Get-Content -LiteralPath (Join-Path $profile 'mhgurecomp.ini') -Raw -Encoding UTF8
$match = [regex]::Match($config, '(?m)^SaveLocation\s*=\s*(.+?)\s*$')
if (!$match.Success -or [IO.Path]::GetFullPath($match.Groups[1].Value) -ne $save) { throw 'Private save location mismatch.' }
if ((Get-Item -LiteralPath $save).LinkType -or !(Test-Path -LiteralPath (Join-Path $save 'save_0/system'))) { throw 'Private character save missing.' }
$mods = Join-Path $profile 'mods'
$order = $manifest.mods
if ($SdkLast) {
    $order = Get-Content -LiteralPath (Join-Path $profile 'load_order.sdk-last.txt') -Encoding UTF8
    if (($order -join "`n") -ne ($manifest.alternate_mods -join "`n")) { throw 'Alternate load order mismatch.' }
}
foreach ($mod in $order) {
    if (!(Test-Path -LiteralPath (Join-Path $mods $mod) -PathType Container)) { throw "Mod directory missing: $mod" }
}
if ($CheckOnly) {
    foreach ($entry in $manifest.mod_files.PSObject.Properties) {
        $path = Join-Path $mods $entry.Name
        if ((Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToLowerInvariant() -ne $entry.Value) { throw "Mod hash mismatch: $($entry.Name)" }
    }
    Write-Output 'Private save, mod hashes and selected load order passed.'
    return
}
Set-Content -LiteralPath (Join-Path $mods 'load_order.txt') -Value $order -Encoding ASCII
$env:MHGU_HOME = $profile
$started = Get-Date -Format o
Set-Content -LiteralPath $launchLog -Value "$started Starting $game" -Encoding UTF8
try {
    $process = Start-Process -FilePath $game -WorkingDirectory $profile -PassThru
    Add-Content -LiteralPath $launchLog -Value "Started process $($process.Id)" -Encoding UTF8
} catch {
    Add-Content -LiteralPath $launchLog -Value $_.Exception.Message -Encoding UTF8
    throw
}
