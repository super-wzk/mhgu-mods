# Create a separate load order. This script never starts the game.
param([string]$GameRoot = (Split-Path -Parent $PSScriptRoot),
      [string]$Profile = (Join-Path $PSScriptRoot 'profile'))
$ErrorActionPreference = 'Stop'
$mod = '21-em107-disufiroa'
$mods = Join-Path $GameRoot 'mods'
$order = @(Get-Content -LiteralPath (Join-Path $mods 'load_order.txt') -Encoding UTF8 |
    Where-Object { $_.Trim().Length -ne 0 })
if (!$order.Count -or (@($order | Sort-Object -Unique).Count -ne $order.Count)) {
    throw 'Empty or duplicate load order.'
}
function Connect-DisufiroaDirectory([string]$Source, [string]$Path) {
    $sourceDir = Get-Item -LiteralPath $Source
    if (!$sourceDir.PSIsContainer) {throw "Missing mod directory $Source"}
    if (!(Test-Path -LiteralPath $Path)) {
        $null = New-Item -ItemType Junction -Path $Path -Target $sourceDir.FullName
    }
    $item = Get-Item -LiteralPath $Path
    if ($item.LinkType -ne 'Junction' -or $item.Target[0] -ne $sourceDir.FullName) {
        throw "Existing profile points elsewhere. Move the profile folder aside: $Path"
    }
}
$plugins = @(foreach ($item in $order) {
    if ($item -in @('.', '..', $mod) -or $item.IndexOfAny([IO.Path]::GetInvalidFileNameChars()) -ge 0) {
        throw "Invalid entry or existing Disufiroa installation: $item"
    }
    $dir = Get-Item -LiteralPath (Join-Path $mods $item)
    $p = Join-Path $dir.FullName 'romfs\nativeNX\plugins'
    if (Test-Path -LiteralPath $p) {Get-ChildItem -LiteralPath $p -Filter '*.nro' -File -Recurse}
})
if (@($plugins | Where-Object Name -eq 'mhgu-sdk.nro').Count -ne 1 -or
    @($plugins | Where-Object Name -eq 'tonfa.nro').Count -ne 1) {
    throw 'Requires one MHGU SDK and Frontier weapons with Tonfa.'
}
if ($plugins.Name -match 'em107_disufiroa|cyan.sharpness|composite.element') {
    throw 'Disable old Disufiroa, cyan sharpness and composite element plugins first.'
}
$rom = Join-Path $PSScriptRoot 'romfs'
if (!(Test-Path -LiteralPath (Join-Path $rom 'nativeNX\plugins\em107_disufiroa.nro'))) {
    throw 'Missing Disufiroa plugin.'
}
foreach ($dir in @($Profile, (Join-Path $Profile $mod))) {
    if (!(Test-Path -LiteralPath $dir)) { $null = New-Item -ItemType Directory -Path $dir }
    if ((Get-Item -LiteralPath $dir).LinkType) {throw "Unexpected profile link: $dir"}
}
foreach ($item in $order) {
    Connect-DisufiroaDirectory (Join-Path $mods $item) (Join-Path $Profile $item)
}
Connect-DisufiroaDirectory $rom (Join-Path $Profile "$mod\romfs")
$file = Join-Path $Profile 'load_order.txt'
[IO.File]::WriteAllLines($file, [string[]]($order + $mod), [Text.UTF8Encoding]::new($false))
Write-Host "Disufiroa profile ready. $($order.Count + 1) mods."
