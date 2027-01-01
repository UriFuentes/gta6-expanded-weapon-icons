<#
 package.ps1 - make the two release zips in <repo>\dist from build\Release.
 Usage:  powershell -File tools\build.ps1 -Config Release; powershell -File tools\package.ps1
#>
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$dist = Join-Path $repo 'dist'
New-Item -ItemType Directory -Force -Path $dist | Out-Null
$made = [ordered]@{
  'ExpandedWeaponIcons.zip'              = 'build\Release\ExpandedWeaponIcons.asi'
  'ExpandedWeaponIcons-normal-icons.zip' = 'build\Release\normal-icons\ExpandedWeaponIcons.asi'
}
foreach ($name in $made.Keys) {
  $files = $made[$name], 'INSTALL.txt', 'LICENSE' | ForEach-Object { Join-Path $repo $_ }
  $zip = Join-Path $dist $name
  Compress-Archive -LiteralPath $files -DestinationPath $zip -Force
  Write-Output $zip
}
