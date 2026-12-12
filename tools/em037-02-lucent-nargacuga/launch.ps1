param([switch]$CheckOnly)
$ErrorActionPreference = 'Stop'
$lucentRoot = $PSScriptRoot
$gameExe = Join-Path $lucentRoot 'mhgurecomp.exe'
$gameMain = Join-Path $lucentRoot 'data/exefs/main'
$gameResident = Join-Path $lucentRoot 'data/romfs/nativeNX/loc/arc/resident.arc'
foreach ($file in @($gameExe, $gameMain, $gameResident)) {
    if (!(Test-Path -LiteralPath $file -PathType Leaf) -or (Get-Item -LiteralPath $file).Length -eq 0) {
        throw "Required game file missing or empty ($file). Check the shared game data path."
    }
}
$lucentManifest = Get-Content -LiteralPath (Join-Path $lucentRoot 'test-manifest.json') -Raw -Encoding UTF8 | ConvertFrom-Json
$lucentSave = [IO.Path]::GetFullPath((Join-Path $lucentRoot 'save'))
$lucentIni = Get-Content -LiteralPath (Join-Path $lucentRoot 'mhgurecomp.ini') -Raw -Encoding UTF8
$lucentMatch = [regex]::Match($lucentIni,'(?m)^SaveLocation\s*=\s*(.+?)\s*$')
if (!$lucentMatch.Success -or [IO.Path]::GetFullPath($lucentMatch.Groups[1].Value) -ne $lucentSave) { throw 'Private save location mismatch.' }
if ((Get-Item -LiteralPath $lucentSave).LinkType) { throw 'Save must be a private directory.' }
if (!(Test-Path -LiteralPath (Join-Path $lucentSave 'save_0/system'))) { throw 'Private character save missing.' }
$lucentFiles = @(Get-ChildItem -LiteralPath (Join-Path $lucentRoot 'mods') -File -Recurse -Force)
if ($lucentFiles.Count -ne @($lucentManifest.mod_files.PSObject.Properties).Count) { throw 'Unexpected or missing mod files.' }
foreach ($lucentEntry in $lucentManifest.mod_files.PSObject.Properties) {
    $lucentPath = Join-Path (Join-Path $lucentRoot 'mods') $lucentEntry.Name
    if ((Get-FileHash -LiteralPath $lucentPath -Algorithm SHA256).Hash.ToLowerInvariant() -ne $lucentEntry.Value) { throw "Mod hash mismatch: $($lucentEntry.Name)" }
}
$lucentOrder = @(Get-Content -LiteralPath (Join-Path $lucentRoot 'mods/load_order.txt') | Where-Object { $_.Trim() })
if (($lucentOrder -join "`n") -ne ($lucentManifest.mods -join "`n")) { throw 'Load order mismatch.' }
if ($CheckOnly) { Write-Output 'Game data, private save, complete mod hashes and load order passed. No game was started.'; return }
# This branch is for the user invoking launch.cmd. Agents only use -CheckOnly.
$env:MHGU_HOME = $lucentRoot
Start-Process -FilePath $gameExe -WorkingDirectory $lucentRoot -WindowStyle Hidden
