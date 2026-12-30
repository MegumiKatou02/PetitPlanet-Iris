<div align="center">

# Petit Planet Iris Cheat

[Build instructions](BUILD.md)

**Petit Planet**

[Tiếng Việt](#tiếng-việt) · [English](#english) · [Screenshots](#screenshots)

</div>

---

## Tiếng Việt

**Iris** là bảng hỗ trợ trong game độc lập dành cho phiên bản PC của *Petit Planet*. Hỗ trợ tiếng Việt và tiếng Anh.

### Tải và kiểm tra bản phát hành

Chỉ tải `GMStart.exe` từ mục **Releases** của repository này (bản zip chỉ gồm `GMStart.exe` + `README.txt`; DLL đã được nhúng sẵn bên trong). Mỗi bản phát hành kèm `SHA256SUMS.txt`:

```powershell
Get-FileHash -Algorithm SHA256 .\GMStart.exe
# Nếu release được build bởi GitHub Actions (có attestation):
gh attestation verify .\GMStart.exe --repo MegumiKatou02/PetitPlanet-Iris
```

Tool inject DLL nên một số trình diệt virus có thể báo nhầm (false positive); source mở, build tự động trên GitHub Actions và có attestation để đối chiếu (release build local chỉ có checksum). Xem [SECURITY.md](SECURITY.md).

### Mở menu

Nhấn <kbd>Insert</kbd> trong cửa sổ game để hiện hoặc ẩn Iris. Dùng nút **VI / EN** ở góc trên bên phải để đổi ngôn ngữ. Cài đặt menu được tự động lưu và khôi phục vào lần mở sau.

### Các trang menu

| Trang | Nội dung |
| --- | --- |
| Chung | Tốc độ khung hình, tốc độ thời gian và tọa độ |
| ESP | Loại đánh dấu, khoảng cách và kiểu hiển thị |
| Tự động | Chế độ thu thập, phạm vi, khoảng thời gian và mục tiêu |
| Câu cá | Cài đặt hỗ trợ và trạng thái hiện tại |
| Ngoại hình | Danh sách trang phục trên máy, tìm theo tên hoặc ID số |

## English

**Iris** is an independent in-game cheat panel for the PC version of *Petit Planet*. Supports Vietnamese and English.

### Download and verify

Download `GMStart.exe` only from this repository's **Releases** page (the zip contains only `GMStart.exe` + `README.txt`; the DLL is embedded inside the EXE). Each release ships with `SHA256SUMS.txt`:

```powershell
Get-FileHash -Algorithm SHA256 .\GMStart.exe
# If the release was built by GitHub Actions (has an attestation):
gh attestation verify .\GMStart.exe --repo MegumiKatou02/PetitPlanet-Iris
```

Because the tool injects a DLL, some antivirus engines may report false positives. The source is public and built on GitHub Actions with a provenance attestation (locally built releases only have checksums). See [SECURITY.md](SECURITY.md).

### Open the menu

Press <kbd>Insert</kbd> in the game window to show or hide Iris. Use **VI / EN** in the top-right corner to switch languages. Menu settings save automatically and are restored the next time Iris opens.

### Menu tabs

| Tab | Contents |
| --- | --- |
| General | Frame rate, time scale, and position settings |
| ESP | Marker categories, distance, and display options |
| Collection | Collection mode, range, interval, and targets |
| Fishing | Assist settings and current status |
| Appearance | Local outfit catalog with name and numeric ID search |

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
      <td align="center"><strong>Chung</strong><br><img src="./image/general-vi.png" alt="Trang Chung của Iris bằng tiếng Việt" width="400"></td>
      <td align="center"><strong>General</strong><br><img src="./image/general-en.png" alt="Iris General tab in English" width="400"></td>
    </tr>
    <tr>
      <td align="center"><strong>Tự động</strong><br><img src="./image/collection-vi.png" alt="Trang Tự động của Iris bằng tiếng Việt" width="400"></td>
      <td align="center"><strong>Automation</strong><br><img src="./image/collection-en.png" alt="Iris Collection tab in English" width="400"></td>
    </tr>
    <tr>
      <td align="center"><strong>Ngoại hình</strong><br><img src="./image/appearance-vi.png" alt="Trang Ngoại hình của Iris bằng tiếng Việt" width="400"></td>
      <td align="center"><strong>Appearance</strong><br><img src="./image/appearance-en.png" alt="Iris Appearance tab in English" width="400"></td>
    </tr>
  </tbody>
</table>
