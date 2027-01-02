<div align="center">

# Petit Planet Meguri

[Build instructions](BUILD.md)

**Petit Planet**

[Tiếng Việt](#tiếng-việt) · [English](docs/README.en.md) · [Screenshots](#screenshots)

</div>

---

## Tiếng Việt

**Meguri** là bảng hỗ trợ trong game độc lập cho phiên bản PC của *Petit Planet* (Unity, IL2CPP, x64). Hỗ trợ tiếng Việt và tiếng Anh. Mọi thay đổi đều **chỉ trên máy** (client-only): không gửi request nào lên server, các tính năng có "khôi phục" đều trả lại trạng thái gốc. Dự án phát triển độc lập, nền tảng ban đầu là một fork mã nguồn mở.

### Tải và kiểm tra bản phát hành

Chỉ tải từ mục **Releases** của repository này: tải riêng **`Meguri.exe`** ở mục Assets rồi chạy (app tổng có cửa sổ: tự tìm game, bấm một nút để inject; file này nhúng sẵn mọi thứ nên không cần giải nén gì), hoặc giải nén `PetitPlanet-Meguri-vX.zip` nếu muốn xem đủ bộ (`Meguri.exe` + `GMStart.exe` + `mac\` + `README.txt`). macOS dùng `Meguri-macOS-vX.zip` (`Meguri.app`). DLL đã được nhúng sẵn bên trong. Mỗi bản phát hành kèm `SHA256SUMS.txt`:

```powershell
Get-FileHash -Algorithm SHA256 .\Meguri.exe
# Nếu release được build bởi GitHub Actions (có attestation):
gh attestation verify .\Meguri.exe --repo MegumiKatou02/PetitPlanet-Meguri
```

Tool inject DLL nên một số trình diệt virus có thể báo nhầm (false positive); source mở, build tự động trên GitHub Actions và có attestation để đối chiếu (release build local chỉ có checksum). Xem [SECURITY.md](SECURITY.md).

### Chạy

**Cách nhanh (Windows):**

1. Chạy `Meguri.exe`. Lần đầu chọn ngôn ngữ (VI / EN); đổi lại bằng nút VI / EN ở góc trên phải.
2. Bấm **Inject vào game** → **Yes** ở hộp thoại UAC (quyền Administrator). Nếu `PetitPlanet.exe` đang chạy, tool inject vào tiến trình đó; nếu chưa, tool dùng đường dẫn đã lưu hoặc mở hộp thoại chọn `PetitPlanet.exe` (nút **Chọn PetitPlanet.exe…**), rồi tự khởi động game và inject. Kết quả và log hiện ngay trong cửa sổ; **Mở thư mục log** mở `%LOCALAPPDATA%\PetitPlanetGM`.
3. Nhấn <kbd>Insert</kbd> trong cửa sổ game để hiện hoặc ẩn Meguri.

**Chạy trực tiếp (không qua app):** chạy `GMStart.exe` bằng quyền Administrator; nếu game đang chạy tool attach vào, nếu chưa tool hỏi chọn `PetitPlanet.exe` (hoặc kéo thả file exe vào `GMStart.exe`) rồi khởi động game và inject.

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
- **Wine / macOS qua yaagl**: tải `Meguri-macOS-vX.zip` → giải nén `Meguri.app` (chưa ký notarize nên lần đầu cần chuột phải → **Open**). Mở game bằng yaagl trước (vào trong thế giới), rồi bấm **Inject vào game** trong app — nút này chạy đúng script `meguri-mac.command` đóng gói kèm app và hiện output của script ngay trong cửa sổ (app không tự dò gì thêm, không có nút chọn file). Nếu lỗi, app hiện đúng thông báo của script; muốn xem đầy đủ hoặc dùng biến `MEGURI_*` thì mở Terminal chạy tay `mac/meguri-mac.command`. Bản zip Windows vẫn có thư mục `mac\` gồm `meguri-mac.command` và `HUONG-DAN.txt` để chạy tay. Mở game bằng yaagl trước (vào trong thế giới), rồi double-click `meguri-mac.command` để inject vào tiến trình đang chạy (cách "attach", giữ nguyên môi trường DXMT của yaagl), sau đó nhấn <kbd>Insert</kbd>. Script tự dò thư mục yaagl, wine, wineprefix và thư mục game; có thể override bằng `MEGURI_YAAGL_DIR`, `MEGURI_WINEPREFIX` và `MEGURI_GAME_DIR`. Xem chi tiết trong `mac\HUONG-DAN.txt`.
- Dưới Wine/macOS, overlay chỉ dùng đường D3D11 (bỏ probe D3D12 vì vkd3d/DXMT không giống Windows) và tự tìm font hệ thống macOS để hiển thị tiếng Việt/CJK.
- Đã test trong Wine với D3D11 giả lập và test thực tế trên Windows; chưa kiểm chứng đầy đủ với game thật trên macOS/DXMT.

### Ghi chú

- Chỉ dùng với tài khoản và game của bạn; bạn tự chịu trách nhiệm.
- Các tính năng đọc/ghi dữ liệu runtime phụ thuộc đúng phiên bản `GameAssembly.dll`; game cập nhật thì tool từ chối gọi game và hiện cảnh báo.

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
