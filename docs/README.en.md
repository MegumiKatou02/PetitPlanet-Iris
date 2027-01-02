# Petit Planet Meguri

[Tiếng Việt](../README.md) · [Build instructions](../BUILD.md) · [Screenshots](../README.md#screenshots)

**Meguri** is an independent in-game panel for the PC version of *Petit Planet* (Unity, IL2CPP, x64). It supports Vietnamese and English. Every change is **local only** (client-only): no request is sent to the server, and features with a restore button put the original state back. It is developed independently, originally forked from an open-source project.

### Download and verify

Download only from this repository's **Releases** page: grab **`Meguri.exe`** from the Assets list and run it (a windowed launcher that finds the game and injects with one click; it embeds everything it needs, so there is nothing to unpack), or unzip `PetitPlanet-Meguri-vX.zip` if you want the full set (`Meguri.exe` + `GMStart.exe` + `mac\` + `README.txt`). On macOS use `Meguri-macOS-vX.zip` (`Meguri.app`). The DLL is embedded inside. Each release ships with `SHA256SUMS.txt`:

```powershell
Get-FileHash -Algorithm SHA256 .\Meguri.exe
# If the release was built by GitHub Actions (has an attestation):
gh attestation verify .\Meguri.exe --repo MegumiKatou02/PetitPlanet-Meguri
```

Because the tool injects a DLL, some antivirus engines may report false positives. The source is public and built on GitHub Actions with a provenance attestation (locally built releases only have checksums). See [SECURITY.md](../SECURITY.md).

### Running

**Quick way (Windows):**

1. Run `Meguri.exe`. Pick the language on first launch (VI / EN); switch later with the VI / EN button in the top-right corner.
2. Press **Inject into game** → **Yes** on the UAC prompt (Administrator). If `PetitPlanet.exe` is already running the tool injects into that process; otherwise it uses the saved path or opens a picker for `PetitPlanet.exe` (**Choose PetitPlanet.exe…**), then starts the game and injects. Results and the log appear in the window; **Open log folder** opens `%LOCALAPPDATA%\PetitPlanetGM`.
3. Press <kbd>Insert</kbd> in the game window to show or hide Meguri.

**Direct (without the app):** run `GMStart.exe` as Administrator; it attaches to a running game, or asks for `PetitPlanet.exe` (or drop the exe onto `GMStart.exe`) and starts the game with injection.

The panel shows `waiting for game` until the runtime is bound (still loading, not in the world yet, or the game updated so `GameAssembly.dll` no longer matches this build — the tool then refuses to call the game and warns in the panel). To re-inject, close and reopen the game; never inject twice into the same process.

### Settings

- Menu settings are saved and restored automatically: `%LOCALAPPDATA%\PetitPlanetGM\menu-settings.ini`.
- The DLL unpacked from `GMStart.exe`: `%LOCALAPPDATA%\PetitPlanetGM\PetitPlanetGM.dll`.
- Luca API probe report (local file only): `%LOCALAPPDATA%\PetitPlanetGM\luca-probe.txt`.

### Menu tabs

| Tab | Contents |
| --- | --- |
| General | Quick actions (unstuck), performance (unlock frame rate, FPS/HUD indicators), time scale, teleport (save/return), menu hotkey, ignore load limit |
| ESP | Markers for other players, NPCs, collectables, dropped items, trees, unwatered buds…; names/distance, range and label height; opponent hand card ESP |
| Automation | Enable/disable, area or nearby mode, range and action interval, target toggles (flora/fauna/others), automatic tool switching, auto-eat at low stamina, temporary-bag auto-drop, automation hotkey |
| Misc | Unlimited building camera zoom, auto/skip dialogue, auto cook, zero gravity and flight |
| Appearance | Local outfit (clothes/hair/eyes with name or ID search, restore), saved outfit sets, **Luca fruit** (planet-tree fruit plus river/sea environment), bottom-right UID display |

> The fishing assist (auto reel on bite, instant catch) is a runtime feature driven by saved settings (`fishing_enabled`, `instant_catch`, `bite_delay`); turning fishing assist on pauses collection automation.

### Luca fruit (planet tree)

Replace the Luca fruit on your planet tree with any Luca from the config table, including that Luca's planet river/sea environment — as if its "heart" were equipped.

- **Load Luca list**: reads the Luca config table into memory; search by name or ID.
- **Select multiple fruits**: click entries in the list (up to 16), or type a **Luca ID** (1–4294967295) and use **Look up name** / **Add**.
- **Apply selected Luca**: places the selection on the planet tree (fruits already on the tree keep their slot, new fruits fill free slots). If the selection needs more than your unlocked Luca slots, nothing changes and the panel says to remove fruits or unlock more slots.
- **Restore original**: puts back the original fruits and environment (snapshot taken on the first apply).
- **Export Luca API probe report**: dumps runtime classes/methods/config tables to `luca-probe.txt` (read-only, no network).

Note: changes are shown on your machine only, **are not saved to the account and are not sent to the server**; scene changes, server appearance sync or relogging may reset them — apply again or restore.

### Local outfit

The outfit catalog (clothes, hairstyles, eyes) is read from local game data and searched by name or numeric ID; **Apply selected outfit** or **Restore original**. Up to 4 **outfit sets** (clothes + hair + eyes) can be saved and applied in one click. Local display only; avoid saving the appearance in-game if you want to keep the original.

### UID display

Change the bottom-right UID text (1–10 digits, leading zeros preserved) and restore the original. Display change only.

### Windows, Wine and macOS (yaagl)

- **Windows 10/11 x64**: run it as above.
- **Wine / macOS with yaagl**: download `Meguri-macOS-vX.zip`, unzip `Meguri.app` (not notarized, so right-click → **Open** the first time). Start the game through yaagl first (get into the world), then press **Inject into game** — that button runs the exact `meguri-mac.command` script bundled inside the app and shows the script's output in the window (the app does no detection of its own and has no file picker). On error the app shows the script's own message; to see everything or use the `MEGURI_*` variables, run `mac/meguri-mac.command` manually in Terminal. The Windows zip still contains a `mac\` folder with `meguri-mac.command` and `HUONG-DAN.txt` for manual use. Start the game through yaagl first (get into the world), then double-click `meguri-mac.command` to inject into the running process (an "attach" run that keeps yaagl's DXMT environment intact) and press <kbd>Insert</kbd>. The script locates the yaagl directory, wine, wineprefix and game folder automatically; `MEGURI_YAAGL_DIR`, `MEGURI_WINEPREFIX` and `MEGURI_GAME_DIR` override the detection. See `mac\HUONG-DAN.txt` for details.
- Under Wine/macOS the overlay uses D3D11 only (the D3D12 probe is skipped because vkd3d/DXMT differ from Windows) and falls back to macOS system fonts so Vietnamese/CJK text renders.
- Tested in Wine with a D3D11 stand-in and on Windows; not yet fully verified with the real game on macOS/DXMT.

### Notes

- Use it only with your own account and game; you are responsible for how you use it.
- Runtime read/write features depend on the exact `GameAssembly.dll` build; after a game update the tool refuses to call the game and warns in the panel.
