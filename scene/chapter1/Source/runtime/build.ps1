param(
  [string]$EngineBuild = "$env:TEMP\deck-a1-win32",
  [string]$VsRoot,
  [string]$GamePackage = (Join-Path $PSScriptRoot '../../../../dist/hd2d-locations/windows'),
  [string]$OutputDir = (Join-Path $PSScriptRoot '../..'),
  [string]$SdkDir
)
$ErrorActionPreference='Stop'
$project=(Resolve-Path (Join-Path $PSScriptRoot '../../../..')).Path
$root=(New-Item -ItemType Directory -Force -Path $OutputDir).FullName
if (-not $VsRoot) {
  $vswhere=Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Microsoft Visual Studio/Installer/vswhere.exe'
  $VsRoot=& $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
  if (-not $VsRoot) {throw 'Pass -VsRoot with your Visual Studio installation path.'}
}
$engineConfig=Get-Content -LiteralPath (Join-Path $EngineBuild 'CMakeCache.txt')
$sdkEntry=$engineConfig | Where-Object { $_ -match '^COCOS2DX_ROOT_PATH:PATH=' } | Select-Object -First 1
if(!$SdkDir -and $sdkEntry) {
  $SdkDir=($sdkEntry -split '=',2)[1]
  if(!(Test-Path -LiteralPath (Join-Path $SdkDir 'cocos/2d/CCCameraBackgroundBrush.h'))) {
    $SdkDir=Join-Path $env:TEMP 'deck-m1-win32-sdk'
  }
}
if(!$SdkDir -or !(Test-Path -LiteralPath (Join-Path $SdkDir 'cocos/CMakeLists.txt'))) {
  throw 'Pass -SdkDir with the prepared Cocos2d-x 4.0 SDK.'
}
$cmake=($engineConfig | Where-Object { $_ -match '^CMAKE_COMMAND:INTERNAL=' } | Select-Object -First 1) -split '=',2
$cmake=$cmake[1]
$tempBuild=Join-Path ([IO.Path]::GetTempPath()) ('town-walk-build-'+[guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $tempBuild | Out-Null
$vcvars=Join-Path $VsRoot 'VC\Auxiliary\Build\vcvars32.bat'
$refresh=Join-Path $tempBuild 'refresh.cmd'
# Keep paths with non-ASCII characters out of the ANSI batch body.
$env:TOWN_PROJECT=$project
$env:TOWN_ENGINE=$EngineBuild
$env:TOWN_SDK=$SdkDir
$env:TOWN_CMAKE=$cmake
Set-Content -LiteralPath $refresh -Encoding Ascii -Value @(
  '@echo off',
  ('call "'+$vcvars+'" >nul'),
  'if errorlevel 1 exit /b 1',
  '"%TOWN_CMAKE%" -S "%TOWN_PROJECT%" -B "%TOWN_ENGINE%" -DDECK_BUILD_GAME=ON -DBUILD_TESTING=ON "-DCOCOS2DX_ROOT_PATH=%TOWN_SDK%"',
  'if errorlevel 1 exit /b 1',
  '"%TOWN_CMAKE%" --build "%TOWN_ENGINE%" --config Release --target town_walk --parallel 4',
  'exit /b %errorlevel%'
)
& $env:ComSpec /d /c $refresh
if($LASTEXITCODE){throw 'Could not build the x86 CMake town_walk target.'}
Copy-Item -LiteralPath (Join-Path $EngineBuild 'TownWalk.exe') -Destination $root -Force
foreach($runtime in @('glew32.dll','zlib1.dll','msvcp140.dll','vcruntime140.dll')) {
  Copy-Item -LiteralPath (Join-Path $GamePackage $runtime) -Destination $root -Force
}
$lic=Join-Path $root 'Licenses'
New-Item -ItemType Directory -Force -Path $lic | Out-Null
Copy-Item -Path (Join-Path $GamePackage 'licenses/*.txt') -Destination $lic -Force
Write-Output (Join-Path $root 'TownWalk.exe')


