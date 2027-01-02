param(
    [string]$Version='1.0.0',
    [ValidateSet('standard','ttxm')][string]$Edition='standard',
    [switch]$SkipBuild,
    [switch]$Sign,
    [string]$CertPath='',
    [switch]$VirusTotal,
    [switch]$Publish,
    [switch]$AppBuilt,
    [switch]$SkipApp,
    [string]$AppPath=''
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

# Meguri launcher app (Rust + GPUI): Meguri.exe embeds GMStart.exe and adds the UI.
# Resolved BEFORE the signing block so -Sign also signs Meguri.exe.
$appDir=Join-Path $PSScriptRoot 'launcher-app'
$appExe=''
if($SkipApp) {
    Write-Host 'Launcher app: skipped (-SkipApp)'
} else {
    if($AppBuilt){
        # build.ps1 already ran cargo; verify the binary, but a stale one (other edition or
        # version) would show the wrong number in the UI, so re-run cargo when the embedded
        # version differs. Simple-contains: separators around the string keep 1.4.0/11.4.0 apart.
        $appExe=Join-Path $appDir 'target/release/meguri-launcher.exe'
        if(!(Test-Path $appExe)){ throw "Missing $appExe - run .\build.ps1 (without -SkipApp) first" }
        $appBytes=[System.Text.Encoding]::ASCII.GetString([System.IO.File]::ReadAllBytes($appExe))
        $pattern='(^|[^0-9A-Za-z.])'+[regex]::Escape($Version)+'([^0-9]|$)'
        if($appBytes -notmatch $pattern){
            $cargo=Get-Command cargo -ErrorAction SilentlyContinue
            if(!$cargo){ throw "Launcher app is not built for v$Version. Run .\build.ps1 -Version $numericVersion first, or pass -SkipApp." }
            Write-Host "Launcher app does not carry v$Version; rebuilding it..."
            $appRes=Join-Path $appDir 'resources'
            New-Item -ItemType Directory -Path $appRes -Force | Out-Null
            Copy-Item $launcher (Join-Path $appRes 'GMStart.exe') -Force
            $env:MEGURI_APP_VERSION=$Version
            $manifest=Join-Path $appDir 'Cargo.toml'
            & cmd /c "cargo build --release --manifest-path `"$manifest`" 2>&1"
            if($LASTEXITCODE -ne 0){ throw 'cargo build failed' }
            if(!(Test-Path $appExe)){ throw "Missing $appExe" }
        }
    } elseif($AppPath) {
        $appExe=$AppPath
        if(!(Test-Path $appExe)){ throw "Launcher app not found: $appExe" }
    } else {
        $cargo=Get-Command cargo -ErrorAction SilentlyContinue
        if(!$cargo){ throw 'cargo (Rust) not found. Install Rust, or pass -SkipApp / -AppPath <path to meguri-launcher.exe>.' }
        $appRes=Join-Path $appDir 'resources'
        New-Item -ItemType Directory -Path $appRes -Force | Out-Null
        # Build script embeds this file; the copy must be byte-identical to bin\GMStart.exe.
        Copy-Item $launcher (Join-Path $appRes 'GMStart.exe') -Force
        # The UI shows this version; Cargo.toml's crate version is not bumped per release.
        $env:MEGURI_APP_VERSION=$Version
        Write-Host "Building launcher app (cargo build --release, v$Version)..."
        # Run through cmd so cargo's progress on stderr does not turn into a NativeCommandError.
        $manifest=Join-Path $appDir 'Cargo.toml'
        & cmd /c "cargo build --release --manifest-path `"$manifest`" 2>&1"
        if($LASTEXITCODE -ne 0){ throw 'cargo build failed' }
        $appExe=Join-Path $appDir 'target/release/meguri-launcher.exe'
        if(!(Test-Path $appExe)){ throw "Missing $appExe" }
    }
    # The app embeds this exact GMStart.exe (include_bytes!); Rust writes it raw into the binary.
    $appText=[System.Text.Encoding]::GetEncoding(28591).GetString([System.IO.File]::ReadAllBytes($appExe))
    $launcherText=[System.Text.Encoding]::GetEncoding(28591).GetString([System.IO.File]::ReadAllBytes($launcher))
    # Compare a 4 KiB slice from the middle of GMStart.exe (inside the embedded DLL, unique enough).
    $sliceStart=[Math]::Max(0,[int]($launcherText.Length/2))
    $slice=$launcherText.Substring($sliceStart,4096)
    if($appText.IndexOf($slice,[System.StringComparison]::Ordinal) -lt 0){
        throw 'meguri-launcher.exe does not embed the current GMStart.exe - rebuild the launcher app (delete launcher-app/target or rerun cargo build after build.ps1)'
    }
}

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
    if($appExe) {
        $appSignArgs=@('sign','/fd','SHA256','/f',$CertPath)
        if($env:PETITPLANET_CERT_PASS){ $appSignArgs+=@('/p',$env:PETITPLAN_CERT_PASS) }
        $appSignArgs+=@('/tr','http://timestamp.digicert.com','/td','SHA256',$appExe)
        & $signtool.FullName @appSignArgs
        if($LASTEXITCODE -ne 0){ throw 'signtool sign failed (launcher app)' }
        & $signtool.FullName verify /pa $appExe
        if($LASTEXITCODE -ne 0){ throw 'signtool verify failed (launcher app)' }
    }
}

$name="PetitPlanet-Meguri-v$Version"
$dist=Join-Path $PSScriptRoot 'dist'
$stage=Join-Path $dist $name
if(Test-Path $stage){ Remove-Item $stage -Recurse -Force }
New-Item -ItemType Directory -Path $stage -Force | Out-Null
Copy-Item $launcher $stage
if($appExe){ Copy-Item $appExe (Join-Path $stage 'Meguri.exe') }
# Meguri.exe is also published as its own release asset, next to the zip: it is fully
# self-contained (GMStart.exe, icons and brand image are embedded with include_bytes!),
# so a user can grab one file and run it without unpacking anything. The zip keeps its
# copy for people who prefer to inspect the folder before running it.
$appAsset=''
if($appExe){
    $appAsset=Join-Path $dist 'Meguri.exe'
    Copy-Item $appExe $appAsset -Force
}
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
0. Cach de nhat (khuyen dung): chay Meguri.exe. File nay co san trong zip nay VA
   duoc phat hanh rieng o muc Assets cua release (ban giong het nhau), nen co the
   chi tai dung Meguri.exe roi chay, khong can giai nen gi.
   Meguri la cua so dieu khien: tu tim PetitPlanet.exe dang chay (hoac chon file),
   bam "Inject vao game" -> hien hop thoai UAC (Yes) -> tool mo game neu chua chay
   va inject. Cung co nut mo thu muc log va doi ngon ngu VI / EN.
   Neu Windows SmartScreen canh bao: More info -> Run anyway.
   GMStart.exe ben duoi van duoc giu lai de chay truc tiep / script rieng.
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
- SHA-256 cua GMStart.exe, Meguri.exe va file zip nam trong SHA256SUMS.txt kem theo release.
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
- Co ban app "Meguri" cho macOS: tai Meguri-macOS-v<version>.zip o muc Assets,
  giai nen -> Meguri.app (chua ky notarize: lan dau chuot phai -> Open), mo game
  bang yaagl truoc roi bam Inject trong app. Bam Inject = chay dung script
  meguri-mac.command dong goi kem app (output script hien trong cua so, app
  khong tu do gi them, khong co nut chon file). Neu loi, xem nguyen van thong
  bao cua script; muon xem day du hoac dung bien MEGURI_* thi chay tay
  mac\meguri-mac.command trong Terminal.

SOURCE / MA NGUON
https://github.com/MegumiKatou02/PetitPlanet-Meguri
"@
Set-Content -Path (Join-Path $stage 'README.txt') -Value $readme -Encoding UTF8

$zip=Join-Path $dist "$name.zip"
if(Test-Path $zip){ Remove-Item $zip -Force }
Compress-Archive -Path (Join-Path $stage '*') -DestinationPath $zip

$exeHash=(Get-FileHash -Algorithm SHA256 (Join-Path $stage 'GMStart.exe')).Hash.ToLower()
$zipHash=(Get-FileHash -Algorithm SHA256 $zip).Hash.ToLower()
$appHash=''
if($appAsset){
    $appHash=(Get-FileHash -Algorithm SHA256 $appAsset).Hash.ToLower()
}
$sumsFile=Join-Path $dist "$name-SHA256SUMS.txt"
$sums="$exeHash  GMStart.exe`n"
if($appHash){ $sums+="$appHash  Meguri.exe`n" }
$sums+="$zipHash  $name.zip`n"
Set-Content -Path $sumsFile -Value $sums -Encoding ASCII
Write-Host "Package: $zip"
Write-Host "SHA256 GMStart.exe: $exeHash"
if($appHash){ Write-Host "SHA256 Meguri.exe: $appHash" }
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
- Tai file ``$name.zip`` o muc Assets ben duoi, hoac chi tai rieng ``Meguri.exe`` (cung o muc Assets, giong het ban trong zip, khong can giai nen).
- Giai nen, chay ``Meguri.exe`` (app tong: tu tim game, bam "Inject vao game"). ``GMStart.exe`` van nam trong zip de chay truc tiep.
- macOS (yaagl): tai ``Meguri-macOS-v$Version.zip`` (Meguri.app; bam Inject = chay dung ``meguri-mac.command`` dong goi kem app) va xem ``mac\HUONG-DAN.txt``.
- Checksum: xem ``$name-SHA256SUMS.txt`` dinh kem.

### Usage
1. Chay ``Meguri.exe`` -> chon ngon ngu lan dau (VI / EN).
2. Bam **Inject vao game** -> Yes o hop thoai UAC. Neu game dang chay, tool inject vao luon; neu chua co game, tool hoi chon ``PetitPlanet.exe`` (hoac tu chon tu duong dan da luu) roi khoi dong game va inject.
3. Nhan ``Insert`` trong game de mo panel. Chuyen ngon ngu bang nut **VI / EN** goc tren phai.

### Checksums (SHA-256)
``````
$exeHash  GMStart.exe
$($(if($appHash){ "$appHash  Meguri.exe`n" } else { '' }))$zipHash  $name.zip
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
    $assets=@($zip,$sumsFile)
    if($appAsset){ $assets+=$appAsset }
    if($exists) {
        & gh release upload $tag @assets @repoArgs --clobber
        if($LASTEXITCODE -eq 0){ & gh release edit $tag @repoArgs --notes-file $notesFile }
    } else {
        & gh release create $tag @assets @repoArgs --title "PetitPlanet Meguri $tag" --notes-file $notesFile
    }
    if($LASTEXITCODE -ne 0){ throw 'gh release failed' }
    Write-Host "Published release $tag"
} else {
    $retryArgs="-Version $numericVersion -SkipBuild -Publish"
    if($Edition -eq 'ttxm'){ $retryArgs="-Edition ttxm $retryArgs" }
    Write-Host "Not published. Review $zip and $notesFile, then run: .\package.ps1 $retryArgs"
}
