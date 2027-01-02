# Security & verification

PetitPlanet Meguri injects a DLL into the Petit Planet client process. Injection tools are often flagged by antivirus heuristics even when the code is harmless, so this project publishes everything needed to verify a release:

## 1. SHA-256 checksums

Every release includes `PetitPlanet-Meguri-v<version>-SHA256SUMS.txt` with the hashes of `GMStart.exe`, `Meguri.exe` (published both as its own asset and inside the zip) and the release zip.

```powershell
Get-FileHash -Algorithm SHA256 .\GMStart.exe
```

Compare the output with the checksum file (case-insensitive).

## 2. Build provenance attestation

Releases built by the GitHub Actions workflow (`Release (manual)`, triggered via `workflow_dispatch`) carry a GitHub build provenance attestation signed via OIDC, proving the file was produced by this repository's workflow from a specific commit and not modified afterwards. Releases built locally only have checksums, not an attestation.

```powershell
gh attestation verify .\GMStart.exe --repo MegumiKatou02/PetitPlanet-Meguri
```

## 3. Reproducible from source

- Source: https://github.com/MegumiKatou02/PetitPlanet-Meguri
- Build steps: see `BUILD.md`; `.\build.ps1 -Version x.y.z` runs the contract test suite before packaging.
- `GMStart.exe` contains `PetitPlanetGM.dll` as a plain RCDATA resource (101), not encrypted or packed. It is extracted at runtime to `%LOCALAPPDATA%\PetitPlanetGM\PetitPlanetGM.dll`.

## 4. Code signing

Current releases are not Authenticode-signed, so Windows SmartScreen shows "Unknown publisher". `package.ps1 -Sign` is ready for a PFX certificate (`-CertPath` or `PETITPLANET_CERT_PFX` + `PETITPLANET_CERT_PASS`) when one is available.

## Reporting

Please report security issues or false-positive AV reports by opening a GitHub issue (or a private security advisory on the repository).
