param([switch]$CheckOnly)
$ErrorActionPreference = 'Stop'
$yamaRoot = $PSScriptRoot
$yamaManifest = Get-Content -LiteralPath (Join-Path $yamaRoot 'test-manifest.json') -Raw -Encoding UTF8 | ConvertFrom-Json
$yamaSave = [IO.Path]::GetFullPath((Join-Path $yamaRoot 'save'))
$yamaIni = Get-Content -LiteralPath (Join-Path $yamaRoot 'mhgurecomp.ini') -Raw -Encoding UTF8
$yamaMatch = [regex]::Match($yamaIni,'(?m)^SaveLocation\s*=\s*(.+?)\s*$')
if (!$yamaMatch.Success -or [IO.Path]::GetFullPath($yamaMatch.Groups[1].Value) -ne $yamaSave) { throw 'Private save location mismatch.' }
if ((Get-Item -LiteralPath $yamaSave).LinkType) { throw 'Save must be a private directory.' }
if (!(Test-Path -LiteralPath (Join-Path $yamaSave 'save_0/system'))) { throw 'Private character save missing.' }
foreach ($yamaEntry in $yamaManifest.mod_files.PSObject.Properties) {
    $yamaPath = Join-Path (Join-Path $yamaRoot 'mods') $yamaEntry.Name
    if ((Get-FileHash -LiteralPath $yamaPath -Algorithm SHA256).Hash.ToLowerInvariant() -ne $yamaEntry.Value) { throw "Mod hash mismatch: $($yamaEntry.Name)" }
}
$yamaOrder = @(Get-Content -LiteralPath (Join-Path $yamaRoot 'mods/load_order.txt') | Where-Object { $_.Trim() })
if (($yamaOrder -join "`n") -ne ($yamaManifest.mods -join "`n")) { throw 'Load order mismatch.' }
if ($CheckOnly) { Write-Output 'Private save, complete mod hashes and load order passed. No game was started.'; return }
# This branch is for the user invoking launch.cmd. Agents only use -CheckOnly.
$env:MHGU_HOME = $yamaRoot
Start-Process -FilePath (Join-Path $yamaRoot 'mhgurecomp.exe') -WorkingDirectory $yamaRoot
