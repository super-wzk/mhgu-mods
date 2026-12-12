param([switch]$CheckOnly)
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$manifest = Get-Content -LiteralPath (Join-Path $root 'test-manifest.json') -Raw -Encoding UTF8 | ConvertFrom-Json
$save = [IO.Path]::GetFullPath((Join-Path $root 'save'))
$ini = Get-Content -LiteralPath (Join-Path $root 'mhgurecomp.ini') -Raw -Encoding UTF8
$match = [regex]::Match($ini, '(?m)^SaveLocation\s*=\s*(.+?)\s*$')
if (!$match.Success -or [IO.Path]::GetFullPath($match.Groups[1].Value) -ne $save) { throw 'Private save location mismatch.' }
if ((Get-Item -LiteralPath $save).LinkType -or !(Test-Path -LiteralPath (Join-Path $save 'save_0/system'))) { throw 'Private character save missing.' }
$mods = Join-Path $root 'mods'
foreach ($entry in $manifest.mod_files.PSObject.Properties) {
    $path = Join-Path $mods $entry.Name
    if ((Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToLowerInvariant() -ne $entry.Value) { throw "Mod hash mismatch: $($entry.Name)" }
}
$order = @(Get-Content -LiteralPath (Join-Path $mods 'load_order.txt') | Where-Object { $_.Trim() })
if (($order -join "`n") -ne ($manifest.mods -join "`n")) { throw 'Load order mismatch.' }
$nros = @(Get-ChildItem -LiteralPath $mods -Recurse -File -Filter '*.nro')
if ($nros.Count -ne 2 -or 'mhgu-sdk.nro' -notin $nros.Name -or 'em019_02_shen_gaoren.nro' -notin $nros.Name) { throw 'Expected only the official SDK and numbered Shen NRO.' }
if ((Get-FileHash -LiteralPath (Join-Path $root 'data/exefs/main') -Algorithm SHA256).Hash.ToLowerInvariant() -ne $manifest.game_main_sha256) { throw 'GU main hash mismatch.' }
if ($CheckOnly) { Write-Output 'Private save, mod hashes, two NROs, GU main and load order passed.'; return }
$env:MHGU_HOME = $root
Start-Process -FilePath (Join-Path $root 'mhgurecomp.exe') -WorkingDirectory $root -WindowStyle Hidden
