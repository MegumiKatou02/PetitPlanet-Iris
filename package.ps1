param(
    [string]$Version='1.0.0',
    [ValidateSet('standard','ttxm')][string]$Edition='standard',
    [switch]$SkipBuild,
    [switch]$Sign,
    [string]$CertPath='',
    [switch]$VirusTotal,
    [switch]$Publish
)
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$numericVersion=$Version
if($Edition -eq 'ttxm'){
    if(!$numericVersion){ $numericVersion='1.0.0' }
    if($numericVersion -notmatch '^\d+\.\d+\.\d+$'){ throw "Version must be x.y.z (got '$numericVersion')" }
    $Version="ttxm$numericVersion"
} elseif($Version -notmatch '^\d+\.\d+\.\d+$'){ throw "Version must be x.y.z (got '$Version')" }

if(!$SkipBuild) {
    if($Edition -eq 'ttxm'){ & (Join-Path $PSScriptRoot 'build.ps1') -Edition 'ttxm' -Version $numericVersion }
    else { & (Join-Path $PSScriptRoot 'build.ps1') -Version $Version }
    if($LASTEXITCODE -ne 0){ throw 'Build failed' }
}

$bin=Join-Path $PSScriptRoot 'bin'
$dll=Join-Path $bin 'PetitPlanetGM.dll'
$launcher=Join-Path $bin 'GMStart.exe'
foreach($file in @($dll,$launcher)) {
    if(!(Test-Path $file)){ throw "Missing $file - run .\build.ps1 first" }
}
# The release ships only GMStart.exe; verify the DLL is embedded (RCDATA resource 101).
$exeBytes=[System.IO.File]::ReadAllBytes($launcher)
$dllBytes=[System.IO.File]::ReadAllBytes($dll)
$probe=[System.BitConverter]::ToString($dllBytes,0,256)
$hay=[System.BitConverter]::ToString($exeBytes)
if($hay.IndexOf($probe) -lt 0){ throw "GMStart.exe does not contain the embedded PetitPlanetGM.dll - rebuild with .\build.ps1" }

if($Sign) {
    if(!$CertPath){ $CertPath=$env:PETITPLANET_CERT_PFX }
    if(!$CertPath){ throw '-Sign requires -CertPath or PETITPLANET_CERT_PFX (path to .pfx).' }
    if(!(Test-Path $CertPath)){ throw "Certificate not found: $CertPath" }
    $vswhere=Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
    $signtool=Get-ChildItem -Path (Join-Path ${env:ProgramFiles(x86)} 'Windows Kits/10/bin') -Recurse -Filter signtool.exe -ErrorAction SilentlyContinue |
        Where-Object { $_.FullName -match '\\x64\\signtool\.exe$' } | Sort-Object FullName -Descending | Select-Object -First 1
    if(!$signtool){ throw 'signtool.exe not found. Install the Windows SDK.' }
    $signArgs=@('sign','/fd','SHA256','/f',$CertPath)
    if($env:PETITPLANET_CERT_PASS){ $signArgs+=@('/p',$env:PETITPLANET_CERT_PASS) }
    $signArgs+=@('/tr','http://timestamp.digicert.com','/td','SHA256',$launcher)
    & $signtool.FullName @signArgs
    if($LASTEXITCODE -ne 0){ throw 'signtool sign failed' }
    & $signtool.FullName verify /pa $launcher
    if($LASTEXITCODE -ne 0){ throw 'signtool verify failed' }
}

$name="PetitPlanet-Meguri-v$Version"
$dist=Join-Path $PSScriptRoot 'dist'
$stage=Join-Path $dist $name
if(Test-Path $stage){ Remove-Item $stage -Recurse -Force }
New-Item -ItemType Directory -Path $stage -Force | Out-Null
Copy-Item $launcher $stage
# macOS / yaagl helper (Wine attach). Shipped next to GMStart.exe.
$macSource=Join-Path $PSScriptRoot 'packaging/mac'
$macStage=Join-Path $stage 'mac'
if(Test-Path $macSource) {
    New-Item -ItemType Directory -Path $macStage -Force | Out-Null
    foreach($macFile in @('meguri-mac.command','HUONG-DAN.txt')) {
        $source=Join-Path $macSource $macFile
        if(!(Test-Path $source)){ throw "Missing $source" }
        # Copy bytes so the script keeps LF line endings and stays executable under macOS.
        $bytes=[System.IO.File]::ReadAllBytes($source)
        [System.IO.File]::WriteAllBytes((Join-Path $macStage $macFile),$bytes)
    }
}

$readme=@"
PetitPlanet Meguri v$Version
==========================

YEU CAU / REQUIREMENTS
- Windows 10/11 x64.
- Chay GMStart.exe bang quyen Administrator (chuot phai -> Run as administrator).
- Game Petit Planet PC phien ban khop voi ban phat hanh nay. Neu game cap nhat,
  GameAssembly.dll doi -> tool tu choi goi game va hien canh bao trong panel.

CACH DUNG / USAGE
1. Chi can 1 file GMStart.exe (DLL da duoc nhung san ben trong, khong can copy
   file DLL rieng).
2. Cach A (khuyen dung): mo game Petit Planet truoc, roi chay GMStart.exe bang
   Administrator (chuot phai -> Run as administrator). Tool tu tim tien trinh
   PetitPlanet.exe dang chay va inject vao, khong khoi dong game lan nua.
   Neu chua co game chay, tool se hoi chon file PetitPlanet.exe (hoac keo tha
   PetitPlanet.exe vao GMStart.exe); khi do tool se tu khoi dong game va inject.
3. Cach B: chay GMStart.exe (Administrator) voi duong dan game:
       .\GMStart.exe "D:\duong\dan\PetitPlanet.exe"
4. Trong game, nhan Insert de hien / an panel. Nut VI / EN goc tren phai doi ngon ngu.
5. Muon inject lai vao game dang chay: dong game roi mo lai (khong inject 2 lan vao cung process).

FILE / LOGS
- DLL duoc giai nen tu GMStart.exe ra: %LOCALAPPDATA%\PetitPlanetGM\PetitPlanetGM.dll
- Cai dat menu: %LOCALAPPDATA%\PetitPlanetGM\menu-settings.ini
- Log: %LOCALAPPDATA%\PetitPlanetGM\GMTool.log
- Bao cao do API Luca: %LOCALAPPDATA%\PetitPlanetGM\luca-probe.txt

KIEM TRA FILE / VERIFY
- SHA-256 cua GMStart.exe va file zip nam trong SHA256SUMS.txt kem theo release.
- Windows: Get-FileHash -Algorithm SHA256 GMStart.exe
- Build provenance: gh attestation verify GMStart.exe --repo MegumiKatou02/PetitPlanet-Meguri

MOI THU CHI SUA TREN MAY / CLIENT-ONLY
Khong co yeu cau nao gui len server; Restore tra lai trang thai goc.
Chi dung voi tai khoan / game cua ban; ban tu chiu trach nhiem.

MACOS / YAAGL (Wine)
- Thu muc mac\ chua meguri-mac.command (double-click de inject vao game dang chay
  trong prefix cua yaagl) va HUONG-DAN.txt. Xem mac\HUONG-DAN.txt.
- Che do nay ATTACH vao game dang chay: mo game bang yaagl truoc, roi chay script.
- Da test trong Wine (D3D11) nhung chua test voi game that tren macOS/DXMT.

SOURCE / MA NGUON
https://github.com/MegumiKatou02/PetitPlanet-Meguri
"@
Set-Content -Path (Join-Path $stage 'README.txt') -Value $readme -Encoding UTF8

$zip=Join-Path $dist "$name.zip"
if(Test-Path $zip){ Remove-Item $zip -Force }
Compress-Archive -Path (Join-Path $stage '*') -DestinationPath $zip

$exeHash=(Get-FileHash -Algorithm SHA256 (Join-Path $stage 'GMStart.exe')).Hash.ToLower()
$zipHash=(Get-FileHash -Algorithm SHA256 $zip).Hash.ToLower()
$sumsFile=Join-Path $dist "$name-SHA256SUMS.txt"
$sums="$exeHash  GMStart.exe`n$zipHash  $name.zip`n"
Set-Content -Path $sumsFile -Value $sums -Encoding ASCII
Write-Host "Package: $zip"
Write-Host "SHA256 GMStart.exe: $exeHash"
Write-Host "SHA256 $name.zip : $zipHash"
Write-Host "Checksums: $sumsFile"

$vtLink=''
if($VirusTotal){
    if(!$env:VT_API_KEY){ Write-Host 'VirusTotal: VT_API_KEY not set. Upload manually at https://www.virustotal.com/gui/home/upload' }
    else {
        try {
            $resp=& curl.exe -s -X POST 'https://www.virustotal.com/api/v3/files' -H "x-apikey: $env:VT_API_KEY" -F "file=@$zip"
            $json=$resp | ConvertFrom-Json
            if($json.data.id){
                $vtLink="https://www.virustotal.com/gui/file-analysis/$($json.data.id)"
                Write-Host "VirusTotal: $vtLink"
            } else { Write-Host "VirusTotal upload failed: $resp" }
        } catch { Write-Host "VirusTotal upload failed: $_" }
    }
}

$sourceCommit='unknown'
try { $sourceCommit=(& git rev-parse --short HEAD 2>$null) } catch {}

$vtLine=''
if($vtLink){ $vtLine="- VirusTotal: $vtLink" } else { $vtLine='- VirusTotal: chua quet (co the tu upload zip len virustotal.com)' }

$notes=@"
## PetitPlanet Meguri v$Version

### Download
- Tai file ``$name.zip`` o muc Assets ben duoi.
- Giai nen, chi can ``GMStart.exe`` (DLL da nhung san ben trong).
- Checksum: xem ``$name-SHA256SUMS.txt`` dinh kem.

### Usage
1. Mo game Petit Planet truoc (hoac de tool tu khoi dong).
2. Chay ``GMStart.exe`` bang Administrator. Neu game dang chay, tool tu tim ``PetitPlanet.exe`` va inject vao luon; neu chua co game, tool hoi chon ``PetitPlanet.exe`` (hoac keo tha file game vao ``GMStart.exe``) roi khoi dong game va inject.
3. Nhan ``Insert`` trong game de mo panel. Chuyen ngon ngu bang nut **VI / EN** goc tren phai.

### Checksums (SHA-256)
``````
$exeHash  GMStart.exe
$zipHash  $name.zip
``````
Verify tren Windows:
``````powershell
Get-FileHash -Algorithm SHA256 .\GMStart.exe
``````

### Provenance
- Source commit: ``$sourceCommit`` (https://github.com/MegumiKatou02/PetitPlanet-Meguri)
- Ban build nay duoc tao tu source cong khai; attestation build provenance chi co neu release duoc tao boi GitHub Actions workflow ``Release (manual)``. Neu release tao local thi chi co checksum de doi chieu:
``````powershell
gh attestation verify GMStart.exe --repo MegumiKatou02/PetitPlanet-Meguri
``````
(chay lenh tren chi co ket qua khi release co attestation)

### Notes
- Yeu cau Windows 10/11 x64.
- Ban build nay khop voi phien ban Petit Planet PC hien tai (fixed RVA profile theo ``GameAssembly.dll``). Sau khi game cap nhat, tool se tu choi goi game cho den khi co ban build moi.
- DLL duoc giai nen ra ``%LOCALAPPDATA%\PetitPlanetGM\PetitPlanetGM.dll``; cai dat tai ``%LOCALAPPDATA%\PetitPlanetGM\menu-settings.ini``.
$vtLine
- Tool inject DLL nen mot so trinh diet virus co the bao nham (false positive) theo heuristic. Source mo, build tu CI, co checksum de doi chieu.
"@
$notesFile=Join-Path $dist "$name-notes.md"
Set-Content -Path $notesFile -Value $notes -Encoding UTF8

if($Publish) {
    $gh=Get-Command gh -ErrorAction SilentlyContinue
    if(!$gh){ throw 'GitHub CLI (gh) not found. Install it or upload the zip manually in GitHub Releases.' }
    $tag="v$Version"
    $repo=(& git remote get-url origin 2>$null) -replace '^(https://[^/]+/|git@[^:]+:)','' -replace '\.git$',''
    if($LASTEXITCODE -eq 0 -and $repo -match '^[^/\s]+/[^/\s]+$') { $repoArgs=@('--repo',$repo) } else { $repoArgs=@() }
    $previousPreference=$ErrorActionPreference
    $ErrorActionPreference='Continue'
    & gh release view $tag @repoArgs *> $null
    $exists=($LASTEXITCODE -eq 0)
    $ErrorActionPreference=$previousPreference
    if($exists) {
        & gh release upload $tag $zip $sumsFile @repoArgs --clobber
        if($LASTEXITCODE -eq 0){ & gh release edit $tag @repoArgs --notes-file $notesFile }
    } else {
        & gh release create $tag $zip $sumsFile @repoArgs --title "PetitPlanet Meguri $tag" --notes-file $notesFile
    }
    if($LASTEXITCODE -ne 0){ throw 'gh release failed' }
    Write-Host "Published release $tag"
} else {
    $retryArgs="-Version $numericVersion -SkipBuild -Publish"
    if($Edition -eq 'ttxm'){ $retryArgs="-Edition ttxm $retryArgs" }
    Write-Host "Not published. Review $zip and $notesFile, then run: .\package.ps1 $retryArgs"
}
