# Changelog


## v1.3.0 - 2027-01-02

- Rebranded as **Meguri** and moved to `MegumiKatou02/PetitPlanet-Meguri` (originally forked from an open-source project). Internal names stay the same for compatibility: `GMStart.exe`, `PetitPlanetGM.dll`, `%LOCALAPPDATA%\PetitPlanetGM`, `menu-settings.ini`.
- Local outfit: removed manual outfit ID entry and name lookup.
- Menu default height now fits the viewport height minus a margin.
- Wine/yaagl (macOS): D3D11-only hooks, macOS font fallback, `mac/meguri-mac.command` helper (`MEGURI_*` override variables).
- Expanded README (Luca fruit, outfit sets, UID display, Wine/macOS).
- Menu header (and Card ESP header) uses the `assets/meguri-icon1.png` brand icon, embedded in the DLL; the previous vector mark stays as fallback. `tools/make-icon.ps1` regenerates the embedded icon. Brand text offset adjusted for the new icon.
- Luca fruit list: category filter (All / Grassland / Coast / River / Cliff / Sky) derived from `BLucaHeartCfg.effect`, sort by category then name.
- Luca fruit: removed the manual ID entry, name lookup and Add button; selecting from the loaded list is the only path (same as local outfit).

## Unreleased

- Rebranded as **Meguri** and moved to `MegumiKatou02/PetitPlanet-Meguri` (originally forked from an open-source project). Internal names stay the same for compatibility: `GMStart.exe`, `PetitPlanetGM.dll`, `%LOCALAPPDATA%\PetitPlanetGM`, `menu-settings.ini`.
- Local outfit: removed manual outfit ID entry and name lookup.
- Menu default height now fits the viewport height minus a margin.
- Wine/yaagl (macOS): D3D11-only hooks, macOS font fallback, `mac/meguri-mac.command` helper (`MEGURI_*` override variables).
- Expanded README (Luca fruit, outfit sets, UID display, Wine/macOS).
- Menu header (and Card ESP header) uses the `assets/meguri-icon1.png` brand icon, embedded in the DLL; the previous vector mark stays as fallback. `tools/make-icon.ps1` regenerates the embedded icon.

## v1.0.0

- Vietnamese and English UI (removed Chinese UI and the free-software notice card).
- Toggle for the top-left automation status HUD (General → Performance).
- Luca fruit override (fruit + planet water) and `docs.md` handbook.
- Client build without Discord authentication.
- New `GMStart.exe` launcher: attaches to a running `PetitPlanet.exe` or asks for the game EXE and launches it; injects the embedded `PetitPlanetGM.dll` extracted to `%LOCALAPPDATA%\PetitPlanetGM`.
- Single-file release (`GMStart.exe` + `README.txt`), SHA-256 checksums, GitHub Actions release workflow with build provenance attestation.
