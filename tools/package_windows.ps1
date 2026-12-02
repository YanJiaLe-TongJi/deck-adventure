param(
  [Parameter(Mandatory=$true)][string]$BuildDir,
  [Parameter(Mandatory=$true)][string]$SdkDir,
  [string]$Destination = (Join-Path $PSScriptRoot '..\dist\biomes\windows')
)
$ErrorActionPreference = 'Stop'
$build = (Resolve-Path -LiteralPath $BuildDir).Path
$sdk = (Resolve-Path -LiteralPath $SdkDir).Path
$vswhere = Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$versionFile = Join-Path $vs 'VC\Auxiliary\Build\Microsoft.VCRedistVersion.default.txt'
$version = (Get-Content -LiteralPath $versionFile -Raw).Trim()
$crt = Get-ChildItem -Path (Join-Path $vs "VC\Redist\MSVC\$version\x86\Microsoft.VC*.CRT") -Directory | Select-Object -First 1
if (!$crt) { throw 'The x86 Visual C++ redistributable files are required.' }
New-Item -ItemType Directory -Path $Destination -Force | Out-Null
foreach ($program in 'deck_game.exe','deck_solver.exe','deck_act1.exe') {
  Copy-Item -LiteralPath (Join-Path $build $program) -Destination $Destination -Force
}
Get-ChildItem -Path "$build\*.dll","$($crt.FullName)\*.dll" -File | Copy-Item -Destination $Destination -Force
$menuArt = Join-Path $Destination 'Resources/menu'
New-Item -ItemType Directory -Path $menuArt -Force | Out-Null
foreach ($file in 'spire.png','select.wav') {
  Copy-Item -LiteralPath (Join-Path $build "Resources/menu/$file") -Destination $menuArt -Force
}
Copy-Item -LiteralPath (Join-Path $PSScriptRoot '../assets/adventure') -Destination (Join-Path $Destination 'Resources') -Recurse -Force
foreach ($name in 'events-1.png','events-2.png','scenes.png') {
  $retiredAtlas = Join-Path $Destination "Resources/adventure/$name"
  if (Test-Path -LiteralPath $retiredAtlas -PathType Leaf) { Remove-Item -LiteralPath $retiredAtlas }
}
Copy-Item -LiteralPath (Join-Path $PSScriptRoot '../assets/illustrations') -Destination (Join-Path $Destination 'Resources') -Recurse -Force
Copy-Item -LiteralPath (Join-Path $PSScriptRoot '../assets/3d') -Destination (Join-Path $Destination 'Resources') -Recurse -Force
foreach ($script in 'verify_solver.cmd','verify_chapter.cmd') {
  Copy-Item -LiteralPath (Join-Path $PSScriptRoot $script) -Destination $Destination -Force
}
Copy-Item -LiteralPath (Join-Path $PSScriptRoot '..\README.md') -Destination $Destination -Force
$docs = Join-Path $Destination 'docs'
$sources = Join-Path $Destination 'third_party'
New-Item -ItemType Directory -Path $docs,$sources -Force | Out-Null
Copy-Item -LiteralPath (Join-Path $build 'wiki.html') -Destination $docs -Force
foreach ($file in 'battle.png','title-menu.png','character-select.png','chapter-battle.png','chapter-map.png','chapter-boss.png','biomes.jpg','rooms.jpg','card-and-event.jpg','idle-motion.webp','development.md','chapter.md','training.md','campaign.md') {
  Copy-Item -LiteralPath (Join-Path $PSScriptRoot "..\docs\$file") -Destination $docs -Force
}
Copy-Item -LiteralPath (Join-Path $PSScriptRoot '..\third_party\README.md') -Destination $sources -Force
$notices = Join-Path $Destination 'licenses'
New-Item -ItemType Directory -Path $notices -Force | Out-Null
Get-ChildItem -LiteralPath (Join-Path $sdk 'licenses') -File | Copy-Item -Destination $notices -Force
Write-Host "Windows package: $Destination"
$zip = Join-Path (Split-Path $Destination) 'deck-campaign-windows.zip'
Compress-Archive -LiteralPath $Destination -DestinationPath $zip -Force
Write-Host "Portable ZIP: $zip"
