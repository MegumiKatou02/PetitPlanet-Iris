param(
    [ValidateSet('Debug','Release')][string]$Configuration='Release',
    [string]$Version='',
    [ValidateSet('standard','ttxm')][string]$Edition='standard'
)
$ErrorActionPreference='Stop'
if($Edition -eq 'ttxm') {
    if($Version -and $Version -notmatch '^\d+\.\d+\.\d+$'){ throw "Version must be x.y.z (got '$Version')" }
    $parts=@('0','0','0','0')
    if($Version){
        $p=$Version.Split('.')
        for($i=0;$i -lt 3;++$i){ $parts[$i]=$p[$i] }
    }
    $header=@"
#pragma once
#define PETITPLANET_VERSION_STR "ttxm"
#define PETITPLANET_VERSION_NUM $($parts[0]),$($parts[1]),$($parts[2]),$($parts[3])
"@
    Set-Content -Path (Join-Path $PSScriptRoot 'src/launcher_version.h') -Value $header -Encoding ASCII
} elseif($Version){
    if($Version -notmatch '^(\d+)\.(\d+)\.(\d+)(\.\d+)?$'){ throw "Version must be x.y.z (got '$Version')" }
    $parts=$Version.Split('.')
    while($parts.Count -lt 4){ $parts+=0 }
    $header=@"
#pragma once
#define PETITPLANET_VERSION_STR "$Version"
#define PETITPLANET_VERSION_NUM $($parts[0]),$($parts[1]),$($parts[2]),$($parts[3])
"@
    Set-Content -Path (Join-Path $PSScriptRoot 'src/launcher_version.h') -Value $header -Encoding ASCII
}
$editionProps=@()
if($Edition -eq 'ttxm'){ $editionProps+=@('/p:EditionDefine=PETITPLANET_EDITION_TTXM') }
$vswhere=Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
$msbuild=& $vswhere -latest -requires Microsoft.Component.MSBuild -find 'MSBuild/**/Bin/MSBuild.exe' | Select-Object -First 1
if(!$msbuild){throw 'Install Visual Studio 2022 with Desktop development with C++ and Windows SDK.'}
& $msbuild (Join-Path $PSScriptRoot 'PetitPlanetGM.sln') /m /nologo /v:minimal "/p:Configuration=$Configuration" /p:Platform=x64 @editionProps
if($LASTEXITCODE -ne 0){throw 'Build failed'}
Copy-Item (Join-Path $PSScriptRoot 'tests/api-table-code.bin') (Join-Path $PSScriptRoot 'bin/api-table-code.bin') -Force
Copy-Item (Join-Path $PSScriptRoot 'tests/fishing-fixtures') (Join-Path $PSScriptRoot 'bin') -Recurse -Force
Push-Location (Join-Path $PSScriptRoot 'bin')
try { & ./GMTests.exe; if($LASTEXITCODE -ne 0){throw 'Contract tests failed'} } finally { Pop-Location }
