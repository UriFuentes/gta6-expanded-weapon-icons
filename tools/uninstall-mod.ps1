<#
 uninstall-mod.ps1 - remove the mod from the Darner and VODKA mods folders.
 Usage:  powershell -File tools\uninstall-mod.ps1
 Close the game first. The small ExpandedWeaponIcons and WeaponProbe folders (logs, snapshots) are left; delete it if you like.
#>
$ErrorActionPreference = 'Stop'
foreach ($f in 'darner\mods', 'VODKA\mods') {
  foreach ($name in 'ExpandedWeaponIcons', 'WeaponProbe') {
    $asi = Join-Path $env:LOCALAPPDATA "$f\$name.asi"
    if (Test-Path -LiteralPath $asi) { Remove-Item -LiteralPath $asi -Force; Write-Output "Removed $asi" }
  }
}
