<div align="center">

# Petit Planet Meguri

[Build instructions](BUILD.md)

**Petit Planet**

[Tiếng Việt](#tiếng-việt) · [English](#english) · [Screenshots](#screenshots)

</div>

---

## Tiếng Việt

**Meguri** là bảng hỗ trợ trong game độc lập cho phiên bản PC của *Petit Planet* (Unity, IL2CPP, x64). Hỗ trợ tiếng Việt và tiếng Anh. Mọi thay đổi đều **chỉ trên máy** (client-only): không gửi request nào lên server, các tính năng có "khôi phục" đều trả lại trạng thái gốc. Dự án phát triển độc lập, nền tảng ban đầu là một fork mã nguồn mở.

### Tải và kiểm tra bản phát hành

Chỉ tải `GMStart.exe` từ mục **Releases** của repository này (bản zip chỉ gồm `GMStart.exe` + `README.txt`; DLL đã được nhúng sẵn bên trong). Mỗi bản phát hành kèm `SHA256SUMS.txt`:

```powershell
Get-FileHash -Algorithm SHA256 .\GMStart.exe
# Nếu release được build bởi GitHub Actions (có attestation):
gh attestation verify .\GMStart.exe --repo MegumiKatou02/PetitPlanet-Meguri
```

Tool inject DLL nên một số trình diệt virus có thể báo nhầm (false positive); source mở, build tự động trên GitHub Actions và có attestation để đối chiếu (release build local chỉ có checksum). Xem [SECURITY.md](SECURITY.md).

### Chạy

1. Chạy `GMStart.exe` bằng quyền Administrator (chuột phải → *Run as administrator*).
2. Mở game Petit Planet trước hoặc để tool tự khởi động game: nếu `PetitPlanet.exe` đang chạy, tool inject vào tiến trình đó; nếu chưa, tool hỏi chọn `PetitPlanet.exe` (hoặc kéo thả file exe vào `GMStart.exe`).
3. Nhấn <kbd>Insert</kbd> trong cửa sổ game để hiện hoặc ẩn Meguri.

Panel hiện `waiting for game` khi chưa bind được runtime (đang tải, chưa vào thế giới, hoặc game đã cập nhật làm `GameAssembly.dll` khác bản tool hỗ trợ — khi đó tool không gọi game và cảnh báo trong panel). Muốn inject lại thì đóng game rồi mở lại, không inject hai lần vào cùng một tiến trình.

### Cài đặt

- Cài đặt menu tự lưu và khôi phục ở lần mở sau: `%LOCALAPPDATA%\PetitPlanetGM\menu-settings.ini`.
- DLL được giải nén từ `GMStart.exe`: `%LOCALAPPDATA%\PetitPlanetGM\PetitPlanetGM.dll`.
- Báo cáo dò API Luca (chỉ ghi file cục bộ): `%LOCALAPPDATA%\PetitPlanetGM\luca-probe.txt`.

### Các trang menu

| Trang | Nội dung |
| --- | --- |
| Chung | Thao tác nhanh (thoát kẹt), hiệu năng (bỏ giới hạn FPS, chỉ báo FPS/HUD), tốc độ thời gian, dịch chuyển tọa độ (lưu/về vị trí), phím tắt menu, bỏ qua giới hạn tải |
| ESP | Đánh dấu người chơi, NPC, vật thu thập, vật rơi, cây, nụ hoa chưa tưới…; hiện tên/khoảng cách, phạm vi, độ cao nhãn; ESP thẻ bài trên tay đối thủ |
| Tự động | Bật/tắt tự động, chế độ tự động theo vùng hoặc tương tác gần, phạm vi, khoảng cách thao tác, chọn mục tiêu (thực vật/động vật/khác), tự đổi công cụ, tự ăn khi hết thể lực, tự bỏ ba lô dự phòng, phím tắt tự động |
| Khác | Camera xây dựng thu xa vô hạn, tự động/bỏ qua hội thoại, tự động nấu ăn, không trọng lực và bay |
| Ngoại hình | Ngoại hình cục bộ (trang phục/tóc/mắt, tìm theo tên hoặc ID, khôi phục gốc), bộ ngoại hình đã lưu, **trái Luca** (quả trên cây hành tinh + môi trường nước sông/biển), UID hiển thị góc dưới phải |

> Trợ lý câu cá (tự kéo khi cá cắn, chế độ bắt tức thì) hiện là tính năng runtime luôn bật theo cài đặt đã lưu (`fishing_enabled`, `instant_catch`, `bite_delay`); bật trợ lý câu cá sẽ tạm dừng tự động thu thập.

### Trái Luca (quả Luca trên cây hành tinh)

Đổi quả Luca trên cây hành tinh của bạn thành bất kỳ Luca nào trong bảng cấu hình, kèm hiệu ứng môi trường nước sông/biển của hành tinh đó — giống như đang trang bị "tim" của Luca ấy.

- **Đọc danh sách Luca**: tải bảng cấu hình Luca vào máy, tìm theo tên hoặc ID.
- **Chọn nhiều quả**: click từng quả trong danh sách (tối đa 16). Hoặc nhập **ID Luca** thủ công (1–4294967295) rồi bấm **Tra tên** / **Thêm**.
- **Áp dụng Luca đã chọn**: đặt các quả đã chọn lên cây hành tinh (giữ nguyên ô của quả đang có, quả mới lấp ô trống). Nếu chọn vượt quá số ô Luca đã mở khoá, tool **không đổi gì** và báo cần bớt quả hoặc mở thêm ô.
- **Khôi phục Luca gốc**: trả lại đúng quả và môi trường ban đầu (snapshot được chụp ở lần áp dụng đầu tiên).
- **Xuất báo cáo dò API Luca**: liệt kê lớp/phương thức/bảng cấu hình runtime ra `luca-probe.txt` (chỉ đọc, không gửi mạng).

Lưu ý: thay đổi chỉ hiển thị trên máy, **không lưu vào tài khoản và không gửi lên server**; đổi cảnh, đồng bộ ngoại hình từ server hoặc đăng nhập lại có thể khôi phục — cứ áp dụng lại hoặc bấm khôi phục.

### Ngoại hình cục bộ

Danh sách trang phục/tóc/mắt đọc từ dữ liệu trên máy, tìm theo tên hoặc ID số; **Mặc ngoại hình đã chọn** hoặc **Khôi phục ngoại hình gốc**. Có thể lưu tối đa 4 **bộ ngoại hình** (trang phục + tóc + mắt) để mặc lại nhanh. Chỉ hiển thị trên máy; đừng lưu ngoại hình trong game nếu muốn giữ trạng thái gốc.

### UID hiển thị

Đổi nội dung UID ở góc dưới phải màn hình (1–10 chữ số, giữ số 0 đầu) và khôi phục hiển thị gốc. Chỉ sửa hiển thị phía client.

### Windows, Wine và macOS (yaagl)

- **Windows 10/11 x64**: chạy trực tiếp như trên.
- **Wine / macOS qua yaagl**: bản zip có thêm thư mục `mac\` gồm `meguri-mac.command` và `HUONG-DAN.txt`. Mở game bằng yaagl trước (vào trong thế giới), rồi double-click `meguri-mac.command` để inject vào tiến trình đang chạy (cách "attach", giữ nguyên môi trường DXMT của yaagl), sau đó nhấn <kbd>Insert</kbd>. Script tự dò thư mục yaagl, wine, wineprefix và thư mục game; có thể override bằng `MEGURI_YAAGL_DIR`, `MEGURI_WINEPREFIX` và `MEGURI_GAME_DIR`. Xem chi tiết trong `mac\HUONG-DAN.txt`.
- Dưới Wine/macOS, overlay chỉ dùng đường D3D11 (bỏ probe D3D12 vì vkd3d/DXMT không giống Windows) và tự tìm font hệ thống macOS để hiển thị tiếng Việt/CJK.
- Đã test trong Wine với D3D11 giả lập và test thực tế trên Windows; chưa kiểm chứng đầy đủ với game thật trên macOS/DXMT.

### Ghi chú

- Chỉ dùng với tài khoản và game của bạn; bạn tự chịu trách nhiệm.
- Các tính năng đọc/ghi dữ liệu runtime phụ thuộc đúng phiên bản `GameAssembly.dll`; game cập nhật thì tool từ chối gọi game và hiện cảnh báo.

## English

**Meguri** is an independent in-game panel for the PC version of *Petit Planet* (Unity, IL2CPP, x64). It supports Vietnamese and English. Every change is **local only** (client-only): no request is sent to the server, and features with a restore button put the original state back. It is developed independently, originally forked from an open-source project.

### Download and verify

Download `GMStart.exe` only from this repository's **Releases** page (the zip contains only `GMStart.exe` + `README.txt`; the DLL is embedded inside the EXE). Each release ships with `SHA256SUMS.txt`:

```powershell
Get-FileHash -Algorithm SHA256 .\GMStart.exe
# If the release was built by GitHub Actions (has an attestation):
gh attestation verify .\GMStart.exe --repo MegumiKatou02/PetitPlanet-Meguri
```

Because the tool injects a DLL, some antivirus engines may report false positives. The source is public and built on GitHub Actions with a provenance attestation (locally built releases only have checksums). See [SECURITY.md](SECURITY.md).

### Running

1. Run `GMStart.exe` as Administrator (right-click → *Run as administrator*).
2. Open Petit Planet first, or let the tool start it: if `PetitPlanet.exe` is already running the tool injects into that process; otherwise it asks for `PetitPlanet.exe` (or drop the exe onto `GMStart.exe`).
3. Press <kbd>Insert</kbd> in the game window to show or hide Meguri.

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
- **Wine / macOS with yaagl**: the zip also contains a `mac\` folder with `meguri-mac.command` and `HUONG-DAN.txt`. Start the game through yaagl first (get into the world), then double-click `meguri-mac.command` to inject into the running process (an "attach" run that keeps yaagl's DXMT environment intact) and press <kbd>Insert</kbd>. The script locates the yaagl directory, wine, wineprefix and game folder automatically; `MEGURI_YAAGL_DIR`, `MEGURI_WINEPREFIX` and `MEGURI_GAME_DIR` override the detection. See `mac\HUONG-DAN.txt` for details.
- Under Wine/macOS the overlay uses D3D11 only (the D3D12 probe is skipped because vkd3d/DXMT differ from Windows) and falls back to macOS system fonts so Vietnamese/CJK text renders.
- Tested in Wine with a D3D11 stand-in and on Windows; not yet fully verified with the real game on macOS/DXMT.

### Notes

- Use it only with your own account and game; you are responsible for how you use it.
- Runtime read/write features depend on the exact `GameAssembly.dll` build; after a game update the tool refuses to call the game and warns in the panel.

---

## Screenshots

<table>
  <thead>
    <tr>
      <th>Tiếng Việt</th>
      <th>English</th>
    </tr>
  </thead>
  <tbody>
    <tr>
      <td align="center"><strong>Chung</strong><br><img src="./image/general-vi.png" alt="Trang Chung của Meguri bằng tiếng Việt" width="400"></td>
      <td align="center"><strong>General</strong><br><img src="./image/general-en.png" alt="Meguri General tab in English" width="400"></td>
    </tr>
    <tr>
      <td align="center"><strong>Tự động</strong><br><img src="./image/collection-vi.png" alt="Trang Tự động của Meguri bằng tiếng Việt" width="400"></td>
      <td align="center"><strong>Automation</strong><br><img src="./image/collection-en.png" alt="Meguri Collection tab in English" width="400"></td>
    </tr>
    <tr>
      <td align="center"><strong>Ngoại hình</strong><br><img src="./image/appearance-vi.png" alt="Trang Ngoại hình của Meguri bằng tiếng Việt" width="400"></td>
      <td align="center"><strong>Appearance</strong><br><img src="./image/appearance-en.png" alt="Meguri Appearance tab in English" width="400"></td>
    </tr>
  </tbody>
</table>
