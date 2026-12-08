param(
  [string]$EngineBuild = "$env:TEMP\deck-a1-win32",
  [string]$VsRoot,
  [string]$GamePackage = (Join-Path $PSScriptRoot '../../../../dist/hd2d-locations/windows')
)
$ErrorActionPreference='Stop'
$root=(Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
if (-not $VsRoot) {
  $vswhere=Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Microsoft Visual Studio/Installer/vswhere.exe'
  $VsRoot=& $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
  if (-not $VsRoot) {throw 'Pass -VsRoot with your Visual Studio installation path.'}
}
$cache=Get-Content -Raw -Encoding utf8 -LiteralPath (Join-Path $EngineBuild 'build.ninja')
$engineConfig=Get-Content -LiteralPath (Join-Path $EngineBuild 'CMakeCache.txt')
$sdkEntry=$engineConfig | Where-Object { $_ -match '^COCOS2DX_ROOT_PATH:PATH=' } | Select-Object -First 1
if($sdkEntry) {
  $configuredSdk=($sdkEntry -split '=',2)[1]
  $installedSdk=Join-Path $env:TEMP 'deck-m1-win32-sdk'
  if(!(Test-Path -LiteralPath (Join-Path $configuredSdk 'cocos/2d/CCCameraBackgroundBrush.h')) -and (Test-Path -LiteralPath (Join-Path $installedSdk 'cocos/2d/CCCameraBackgroundBrush.h'))) {
    $cache=$cache.Replace($configuredSdk.Replace('/','\'),$installedSdk.Replace('/','\')).Replace($configuredSdk.Replace('\','/'),$installedSdk.Replace('\','/'))
  }
}
$compiler=[regex]::Match($cache,'(?ms)^build CMakeFiles[\\/]hd2d_frame_test\.dir[^\r\n]*\.obj:.*?^  DEFINES = ([^\r\n]*)\r?\n  FLAGS = ([^\r\n]*)\r?\n  INCLUDES = ([^\r\n]*)')
$linker=[regex]::Match($cache,'(?ms)^build hd2d_frame_test\.exe:.*?^  LINK_LIBRARIES = ([^\r\n]*)')
if(!$compiler.Success -or !$linker.Success){throw 'Configure the original project as an x86 CMake Ninja Release build including hd2d_frame_test.'}
$tempBuild=Join-Path ([IO.Path]::GetTempPath()) ('market-model-build-'+[guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $tempBuild | Out-Null
$obj=Join-Path $tempBuild 'stage.obj'
$ccRsp=Join-Path $tempBuild 'compile.rsp'
$linkRsp=Join-Path $tempBuild 'link.rsp'
$options=$compiler.Groups[1].Value+' '+$compiler.Groups[2].Value+' '+$compiler.Groups[3].Value
$options+=' /nologo /W3 /c "'+(Join-Path $PSScriptRoot 'demo.cc')+'" /Fo"'+$obj+'"'
Set-Content -LiteralPath $ccRsp -Encoding Unicode -Value $options
$libs=$linker.Groups[1].Value -replace 'deck_hd2d\.lib\s+|exploration_core\.lib\s+',''
if ($libs -notmatch 'battle_core\.lib') { throw 'The configured game build must include battle_core.lib.' }
$opts='/nologo /machine:X86 /SUBSYSTEM:WINDOWS /INCREMENTAL:NO /OPT:REF /OPT:ICF /NODEFAULTLIB:LIBCMT /OUT:"'+(Join-Path $root 'TownWalk.exe')+'" /IMPLIB:"'+(Join-Path $tempBuild 'demo.lib')+'" "'+$obj+'" '+$libs
Set-Content -LiteralPath $linkRsp -Encoding Unicode -Value $opts
$cmd=Join-Path $tempBuild 'build.cmd'
$lines=@('@echo off', ('call "'+(Join-Path $VsRoot 'VC\Auxiliary\Build\vcvars32.bat')+'" >nul'), 'if errorlevel 1 exit /b 1', ('cd /d "'+$EngineBuild+'"'), ('cl @"'+$ccRsp+'"'), 'if errorlevel 1 exit /b 1', ('link @"'+$linkRsp+'"'), 'exit /b %errorlevel%')
Set-Content -LiteralPath $cmd -Encoding ASCII -Value $lines
& $env:ComSpec /d /c $cmd
if($LASTEXITCODE){throw 'MSVC build failed.'}
foreach($runtime in @('glew32.dll','zlib1.dll','msvcp140.dll','vcruntime140.dll')) {
  Copy-Item -LiteralPath (Join-Path $GamePackage $runtime) -Destination $root -Force
}
$lic=Join-Path $root 'Licenses'
New-Item -ItemType Directory -Force -Path $lic | Out-Null
Copy-Item -Path (Join-Path $GamePackage 'licenses/*.txt') -Destination $lic -Force
Write-Output (Join-Path $root 'TownWalk.exe')


