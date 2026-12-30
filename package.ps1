param(
    [string]$Version='1.0.0',
    [switch]$SkipBuild,
    [switch]$Publish
)
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot

if(!$SkipBuild) {
    & (Join-Path $PSScriptRoot 'build.ps1')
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

$name="PetitPlanet-Iris-v$Version"
$dist=Join-Path $PSScriptRoot 'dist'
$stage=Join-Path $dist $name
if(Test-Path $stage){ Remove-Item $stage -Recurse -Force }
New-Item -ItemType Directory -Path $stage -Force | Out-Null
Copy-Item $launcher $stage

$readme=@"
PetitPlanet Iris v$Version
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

MOI THU CHI SUA TREN MAY / CLIENT-ONLY
Khong co yeu cau nao gui len server; Restore tra lai trang thai goc.
Chi dung voi tai khoan / game cua ban; ban tu chiu trach nhiem.

SOURCE / MA NGUON
https://github.com/MegumiKatou02/PetitPlanet-Iris
"@
Set-Content -Path (Join-Path $stage 'README.txt') -Value $readme -Encoding UTF8

$zip=Join-Path $dist "$name.zip"
if(Test-Path $zip){ Remove-Item $zip -Force }
Compress-Archive -Path (Join-Path $stage '*') -DestinationPath $zip
Write-Host "Package: $zip"

$notes=@"
## PetitPlanet Iris v$Version

### Download
- Tai file ``$name.zip`` o muc Assets ben duoi.
- Giai nen, chi can ``GMStart.exe`` (DLL da nhung san ben trong).

### Usage
1. Mo game Petit Planet truoc (hoac de tool tu khoi dong).
2. Chay ``GMStart.exe`` bang Administrator. Neu game dang chay, tool tu tim ``PetitPlanet.exe`` va inject vao luon; neu chua co game, tool hoi chon ``PetitPlanet.exe`` (hoac keo tha file game vao ``GMStart.exe``) roi khoi dong game va inject.
3. Nhan ``Insert`` trong game de mo panel. Chuyen ngon ngu bang nut **VI / EN** goc tren phai.

### Notes
- Yeu cau Windows 10/11 x64.
- Ban build nay khop voi phien ban Petit Planet PC hien tai (fixed RVA profile theo ``GameAssembly.dll``). Sau khi game cap nhat, tool se tu choi goi game cho den khi co ban build moi.
- DLL duoc giai nen ra ``%LOCALAPPDATA%\PetitPlanetGM\PetitPlanetGM.dll``; cai dat tai ``%LOCALAPPDATA%\PetitPlanetGM\menu-settings.ini``.
- Moi thay doi chi tren may (client-only), khong gui request len server.
"@
$notesFile=Join-Path $dist "$name-notes.md"
Set-Content -Path $notesFile -Value $notes -Encoding UTF8

if($Publish) {
    $gh=Get-Command gh -ErrorAction SilentlyContinue
    if(!$gh){ throw 'GitHub CLI (gh) not found. Install it or upload the zip manually in GitHub Releases.' }
    $tag="v$Version"
    $existing=& gh release view $tag 2>$null
    if($LASTEXITCODE -eq 0){ throw "Release $tag already exists. Bump -Version." }
    & gh release create $tag $zip --title "PetitPlanet Iris $tag" --notes-file $notesFile
    if($LASTEXITCODE -ne 0){ throw 'gh release create failed' }
    Write-Host "Published release $tag"
} else {
    Write-Host "Not published. Review $zip and $notesFile, then run: .\package.ps1 -Version $Version -SkipBuild -Publish"
}
