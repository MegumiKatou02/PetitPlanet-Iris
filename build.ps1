param(
    [ValidateSet('Debug','Release')][string]$Configuration='Release',
    [string]$Version='',
    [ValidateSet('standard','ttxm')][string]$Edition='standard',
    [switch]$SkipApp
)
$ErrorActionPreference='Stop'
if($Edition -eq 'ttxm') {
    if(!$Version){ $Version='1.0.0' }
    if($Version -notmatch '^\d+\.\d+\.\d+$'){ throw "Version must be x.y.z (got '$Version')" }
    $p=$Version.Split('.')
    $header=@"
#pragma once
#define PETITPLANET_VERSION_STR "ttxm$Version"
#define PETITPLANET_VERSION_NUM $($p[0]),$($p[1]),$($p[2]),0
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
# Launcher app (Rust + GPUI). The GMStart.exe it embeds comes from bin\, so it must build after MSBuild.
if(!$SkipApp){
    $cargo=Get-Command cargo -ErrorAction SilentlyContinue
    if(!$cargo){ Write-Host 'Launcher app: cargo (Rust) not found, skipping. Install Rust or pass -SkipApp to silence this.' }
    else {
        $appDir=Join-Path $PSScriptRoot 'launcher-app'
        $appRes=Join-Path $appDir 'resources'
        New-Item -ItemType Directory -Path $appRes -Force | Out-Null
        Copy-Item (Join-Path $PSScriptRoot 'bin/GMStart.exe') (Join-Path $appRes 'GMStart.exe') -Force
        # The UI shows this version; Cargo.toml's crate version is not bumped per release.
        if($Version){
            if($Edition -eq 'ttxm'){ $env:MEGURI_APP_VERSION="ttxm$Version" } else { $env:MEGURI_APP_VERSION=$Version }
        }
        Write-Host "Building launcher app (cargo build --release, v$($env:MEGURI_APP_VERSION))..."
        # cmd /c so cargo's stderr progress does not turn into a PowerShell NativeCommandError
        & cmd /c "cargo build --release --manifest-path `"$(Join-Path $appDir 'Cargo.toml')`" 2>&1"
        if($LASTEXITCODE -ne 0){ throw 'Launcher app build failed' }
    }
}
