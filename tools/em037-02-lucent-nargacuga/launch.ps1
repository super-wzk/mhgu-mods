param([switch]$CheckOnly)
$ErrorActionPreference = 'Stop'
$lucentRoot = $PSScriptRoot
$lucentManifest = Get-Content -LiteralPath (Join-Path $lucentRoot 'test-manifest.json') -Raw -Encoding UTF8 | ConvertFrom-Json
$lucentSave = [IO.Path]::GetFullPath((Join-Path $lucentRoot 'save'))
$lucentIni = Get-Content -LiteralPath (Join-Path $lucentRoot 'mhgurecomp.ini') -Raw -Encoding UTF8
$lucentMatch = [regex]::Match($lucentIni,'(?m)^SaveLocation\s*=\s*(.+?)\s*$')
if (!$lucentMatch.Success -or [IO.Path]::GetFullPath($lucentMatch.Groups[1].Value) -ne $lucentSave) { throw 'Private save location mismatch.' }
if ((Get-Item -LiteralPath $lucentSave).LinkType) { throw 'Save must be a private directory.' }
if (!(Test-Path -LiteralPath (Join-Path $lucentSave 'save_0/system'))) { throw 'Private character save missing.' }
foreach ($lucentEntry in $lucentManifest.mod_files.PSObject.Properties) {
    $lucentPath = Join-Path (Join-Path $lucentRoot 'mods') $lucentEntry.Name
    if ((Get-FileHash -LiteralPath $lucentPath -Algorithm SHA256).Hash.ToLowerInvariant() -ne $lucentEntry.Value) { throw "Mod hash mismatch: $($lucentEntry.Name)" }
}
$lucentOrder = @(Get-Content -LiteralPath (Join-Path $lucentRoot 'mods/load_order.txt') | Where-Object { $_.Trim() })
if (($lucentOrder -join "`n") -ne ($lucentManifest.mods -join "`n")) { throw 'Load order mismatch.' }
if ($CheckOnly) { Write-Output 'Private save, complete mod hashes and load order passed. No game was started.'; return }
# This branch is for the user invoking launch.cmd. Agents only use -CheckOnly.
$env:MHGU_HOME = $lucentRoot
Start-Process -FilePath (Join-Path $lucentRoot 'mhgurecomp.exe') -WorkingDirectory $lucentRoot -WindowStyle Hidden
