<#
 package.ps1 - make the three release zips in <repo>\dist from build\Release.
 Usage:  powershell -File tools\build.ps1 -Config Release; powershell -File tools\package.ps1
#>
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$dist = Join-Path $repo 'dist'
New-Item -ItemType Directory -Force -Path $dist | Out-Null
$made = [ordered]@{
  'ExpandedWeaponIcons.zip'           = 'build\Release\ExpandedWeaponIcons.asi'
  'ExpandedWeaponIcons-No-Colors.zip' = 'build\Release\no-colors\ExpandedWeaponIcons.asi'
  'ExpandedWeaponIcons-No-Unique.zip' = 'build\Release\no-unique\ExpandedWeaponIcons.asi'
}
foreach ($name in $made.Keys) {
  $files = $made[$name], 'INSTALL.txt', 'LICENSE' | ForEach-Object { Join-Path $repo $_ }
  $zip = Join-Path $dist $name
  Compress-Archive -LiteralPath $files -DestinationPath $zip -Force
  Write-Output $zip
}
