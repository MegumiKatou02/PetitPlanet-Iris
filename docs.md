# PetitPlanet Meguri — Handbook cho agent (đọc file này trước)

File này tóm tắt mọi thứ cần biết để bắt đầu session mới: dự án làm gì, build/chạy ra sao, code tổ chức thế nào, các quy ước bắt buộc, và toàn bộ hiểu biết về tính năng Luca (đã làm xong và được Operator test thực tế).

Đọc kèm:
- `docs/agent.md` — persona/quy tắc trả lời của Operator (mở đầu `[N3ON]`, gọi "Operator", tiếng Việt, dẫn kết quả trước, trung thực tuyệt đối).
- `README.md`, `BUILD.md` — giới thiệu công khai và hướng dẫn build.

---

## 1. Dự án là gì

**Meguri (PetitPlanetGM)** là một panel overlay trong game (Dear ImGui, render bằng hook DXGI Present) cho **Petit Planet PC** (Unity, IL2CPP, x64). Repo này là bản DLL C++ (`PetitPlanetGM.dll`) + launcher (`GMStart.exe`) inject DLL vào tiến trình game.

- Ngôn ngữ: C++20, MSVC / Windows SDK, x64 Release.
- UI: ImGui (vendored ở `vendor/imgui`), 2 ngôn ngữ vi/en (mặc định tiếng Việt; nút **VI / EN** góc trên phải, lưu qua `language_english`), mở/đóng bằng phím **Insert** trong cửa sổ game. Không còn UI tiếng Trung; bảng "This software is free..." đã bị xoá. Font vẫn giữ dải glyph CJK vì tên dữ liệu game (Luca, trang phục, thẻ bài) có thể là tiếng Trung.
- Các trang menu (`ui::Page` trong `src/menu_ui.hpp`): **General**, **ESP**, **Collection**, **Misc**, **Appearance**.
- Tính năng hiện có: FPS unlock, time scale, teleport, hotkey menu, load limit, ESP (entity/card), collection automation (auto drop, pickup, collect, collection assist, auto cook), fishing assist, dialogue skip/auto, build zoom, unstuck, UID display, local outfit (clothes/hair/eyes), và **Luca fruit** (local fruit + nước/sông hành tinh).
- Mọi thứ liên quan thay đổi dữ liệu account đều phải **client-only** (không gửi request server), Restore phải trả về đúng trạng thái ban đầu, và UI phải nói rõ "client-only / not sent to server".

Trạng thái git: tính năng Luca là code mới **chưa commit** (`src/luca.hpp`, `src/luca_runtime.inl`, `tests/luca_tests.hpp` đang untracked; `src/runtime.cpp`, `src/menu_pages.inl`, `src/menu_preferences.hpp`, `src/common.hpp`, `src/fixed_rva_profile.hpp`, `tests/*` đang modified). `luca-probe.txt` ở root là bản export cũ (trước khi fix ActivatedLucaHeartList, không có các dòng `ActivatedLucaHeartList`/`sceneDiag`) — chỉ là file tạm, không thuộc repo.

---

## 2. Build & test

```powershell
Set-Location E:\Repositories\PetitPlanet-Iris
.\build.ps1
```

`build.ps1` làm: MSBuild (tìm qua `vswhere`, VS2022) solution `PetitPlanetGM.sln`, Configuration=Release, Platform=x64 → `bin\PetitPlanetGM.dll`; copy `tests/api-table-code.bin` → `bin\`; copy `tests/fishing-fixtures` → `bin\`; chạy `bin\GMTests.exe` (contract tests offline). Kết quả hợp lệ phải in **`ALL CONTRACT TESTS PASSED`** và exit 0.

- **Phải đóng game trước khi build** (`DLL` đang bị lock → `LNK1104`).
- **Phiên bản ttxm**: `.\build.ps1 -Edition ttxm -Version 1.0.0` (mặc định `1.0.0` nếu bỏ `-Version`) → `PETITPLANET_VERSION_STR "ttxm1.0.0"`; `.\package.ps1 -Edition ttxm -Version 1.0.0 -Publish` → `dist\PetitPlanet-Meguri-ttxm1.0.0.zip`, tag `vttxm1.0.0`. Build thêm define `PETITPLANET_EDITION_TTXM` (`PetitPlanetGM.vcxproj` dùng `$(EditionDefine)`), và UI (`menu_ui.hpp` `TtxmEdition` / `PageVisible`) ẩn tab ESP/Tự động/Khác, trang Chung chỉ còn Quick actions + Performance + Menu hotkey, phía trên có dòng thông báo ttxm + nút mở `https://github.com/MegumiKatou02/PetitPlanet-Meguri/releases`. Footer menu hiện `Bản <PETITPLANET_VERSION_STR>` (vd `Bản ttxm1.0.0` / `Bản 1.2.0`). Code ESP/Automation/Misc vẫn còn nguyên trong source, chỉ ẩn khỏi UI. Build thường (`.\build.ps1`) không bị ảnh hưởng.
- Nếu build fail, chạy MSBuild trực tiếp để xem lỗi (output của `build.ps1` bị cắt):
  `$vswhere=Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'; $msbuild=& $vswhere -latest -requires Microsoft.Component.MSBuild -find 'MSBuild/**/Bin/MSBuild.exe' | Select-Object -First 1; & $msbuild E:\Repositories\PetitPlanet-Iris\PetitPlanetGM.sln /m /nologo /v:minimal /p:Configuration=Release /p:Platform=x64`
- Không có `build.log` được tạo bởi script; nếu có file sót thì xoá sau khi build.
- Test offline: `tests/contracts.cpp` gồm `main()` gọi các `TestXxx()` (mỗi cái ở `tests/*_tests.hpp`), gồm cả `TestLuca()`; có fixture nhị phân trong `tests/fishing-fixtures/`, `tests/api-table-code.bin`, `tests/fixed-rva-profile.json`.
- **App tổng Meguri** (`launcher-app/`, Rust + GPUI 0.3.0, crate `meguri-launcher`): `build.ps1` sau contract tests chép `bin\GMStart.exe` → `launcher-app/resources/GMStart.exe` rồi chạy `cargo build --release` (bỏ qua nếu máy không có `cargo`, hoặc truyền `-SkipApp`). `package.ps1` mặc định coi app đã build trong `build.ps1` (`-AppBuilt` là mặc định đúng); chạy `package.ps1 -SkipBuild -Publish` sẽ tự `cargo build` (hoặc dùng `-AppPath <meguri-launcher.exe>`, hoặc `-SkipApp` để zip cũ không có `Meguri.exe`). Trong `package.ps1`, zip được kiểm tra có nhúng đúng `GMStart.exe` hiện tại (so 4 KiB giữa file) — sai thì báo rebuild app; khi `-Sign`, `package.ps1` ký cả `GMStart.exe` lẫn `Meguri.exe` (app được xác định/build trước khối ký, cần đóng app trước khi ký vì file build bị lock). **`Meguri.exe` được phát hành hai nơi:** một bản trong zip (`dist\<name>\Meguri.exe`) và một bản đứng riêng `dist\Meguri.exe`, upload làm asset riêng của release (`package.ps1` thêm vào danh sách `gh release`, `release.yml` thêm `dist/Meguri.exe` vào `subject-path` attest + lệnh `gh release`); hai file byte-identical, nên `SHA256SUMS.txt` chỉ có một dòng `Meguri.exe` (hash lấy từ bản asset). App tự chứa mọi thứ (`include_bytes!` cho `GMStart.exe`, icon, ảnh brand) nên chạy file đứng riêng không cần gì bên cạnh. Build app cũng cần **đóng `Meguri.exe`/`meguri-launcher.exe` trước** (exe đang chạy bị lock → `Access is denied`).
  - `launcher-app/src/`: `main.rs` (bind phím `Tab`/`Shift-Tab` → action `meguri::Tab`/`TabPrev` vì GPUI không tự có focus traversal; mở cửa sổ 600×700, **không cho người dùng kéo đổi kích thước** (`is_resizable: false` → Windows không có `WS_THICKFRAME`/`WS_MAXIMIZEBOX`, macOS không có `NSWindowStyleMask::Resizable`; chỉ app tự đổi chiều cao bằng `Window::resize`, xem `fit_to_content`), min 600×220; bỏ title bar hệ thống qua `TitlebarOptions { appears_transparent: true, traffic_light_position }` + `app_owns_titlebar_drag: true` để app tự vẽ title bar; chiều cao cửa sổ **bám theo nội dung** (`fit_to_content` qua `on_children_prepainted` trên root: đo bounds của vùng nội dung rồi `window.resize` đúng chiều cao đó, bỏ qua khi maximize/fullscreen, hàng log thu gọn thì app thấp lại, mở log thì app cao lên), `theme.rs` (design token: bảng màu lấy từ `src/menu_ui.hpp` — surface/accent/text/status, thang chữ `type_scale` (có `BAR_TITLE` 13px cho title bar), `space`, `window`, `titlebar` (`HEIGHT` 38px, `MAC_LEADING`, vị trí traffic light), `motion`, `ui_font()` = `.SystemUIFont` + fallback `core::ui_fonts()`, `mono_font()` = Cascadia Mono/SF Mono, shadow), `components.rs` (component tái sử dụng: `Icon` Lucide vendored trong `assets/icons/*.svg` nhúng bằng `include_bytes!` (ISC, `LICENSE-LUCIDE`), `Glyph` (có `transformed()` để xoay icon khi animate), `Spinner` (xoay bằng `TimedTransformation`), `Button` (kind Primary/Secondary/Ghost, `selected`, đủ trạng thái hover/pressed/focus-visible/disabled/loading, Enter/Space khi focus), `Label` theo thang chữ, `StatusDot` (halo nhấp nháy), `panel()`, `hairline()`, `key_value()`, `enter()` fade-in, `with_root_font()`, **title bar tự vẽ**: `TitleBar` (mark 18px + `Meguri` + `Petit Planet · v<version> · <platform>` + nút tail `BarButton` + caption buttons; vùng kéo là sibling của các nút, không lồng nhau, vì GPUI chọn hitbox `WindowControlArea` đầu tiên khớp — trên Windows dùng `WindowControlArea::Drag/Min/Close` để hệ điều hành tự kéo/thu nhỏ/đóng, double-click vào vùng kéo không maximize được vì cửa sổ không resizable; trên macOS kéo bằng `window.start_window_move()` sau mouse-move và double-click theo `AppleActionOnDoubleClick`; các nút gọi `window.prevent_default()` khi mouse-down để không bị hiểu nhầm thành kéo cửa sổ), `BarButton` (nút nhỏ không viền trong title bar, icon + text tuỳ chọn, spinner khi `spinning`), `CaptionButton`/`Caption` (chỉ còn Minimize/Close, rộng 46px, hover close đỏ `status::DANGER`; **không có nút Maximize** vì cửa sổ không resizable), `Icon::Download` (`assets/icons/download.svg`, Lucide)), `ui.rs` (GPUI: màn chọn ngôn ngữ lần đầu VI/EN — logo + `Meguri` + `Petit Planet · v<version>` + 2 nút lớn Tiếng Việt/English; màn chính: `TitleBar` (mark + `Meguri` + version/platform + nút **tải bản mới** (`Icon::Download`, `platform::open_url("https://github.com/MegumiKatou02/PetitPlanet-Meguri/tags")` mở bằng trình duyệt mặc định, ghi 1 dòng vào log) + nút quét lại (spinner khi `retrying`) + nút VI/EN (icon `languages` + text) ở tail; caption buttons do `TitleBar` tự thêm trên Windows), panel trạng thái game (chấm trạng thái, mô tả, các dòng Đường dẫn/Script, cảnh báo), hàng nút **Inject vào game** (primary, icon play/loading spinner) / **Chọn PetitPlanet.exe…** / **Mở thư mục log** (ghost), dòng kết quả inject, **log chi tiết thu gọn mặc định** (`log_open: false`): luôn hiện 1 hàng tóm tắt bấm được (`LOG`, số dòng, dòng hoạt động cuối cùng, chevron xoay 180° bằng `with_animation`), chỉ khi người dùng bấm mới render khung log cuộn cao 190px (`ScrollHandle`, tự cuộn xuống dòng mới nhất khi đang mở); khung log không dùng `flex_1` (tránh vòng lặp resize) mà là chiều cao cố định khi mở — chỉ phần body cuộn, header đứng yên; click nền vẫn refresh trạng thái như cũ; **inject thành công thì app tự `cx.quit()` sau 1.5 giây** (`CLOSE_AFTER_INJECT`, đủ để dòng kết quả kịp hiện), inject lỗi/huỷ UAC thì app ở lại để đọc log), `core.rs` (kiểu `Lang`/`State`/`Snapshot`/`Outcome`/`Progress`, `ui_fonts()`), `util.rs` (`Config` lưu `%LOCALAPPDATA%\PetitPlanetGM\launcher-config.json`: `lang`, `game_path`, `language_chosen`; bảng exit code VI/EN), `platform/windows.rs` (nhúng `GMStart.exe` bằng `include_bytes!`, giải nén ra `%LOCALAPPDATA%\PetitPlanetGM\GMStart.exe` nếu khác bytes, dò `PetitPlanet.exe` đang chạy qua Toolhelp32 (so `szExeFile` tới NUL đầu, không phân biệt hoa/thường như `_wcsicmp` trong `launcher.cpp`) + `QueryFullProcessImageNameW`, không có thì dùng `game_path` đã lưu, không nữa thì thử các đường cài đặt `HoYoPlay/games/Petit Planet Game/PetitPlanet.exe` (ổ C–F:); vẫn không có thì mới mở rfd dialog — dialog này chỉ là bước thay cho hộp chọn file của `GMStart.exe` khi không có game đang chạy; nút Inject bấm = chạy `GMStart.exe` elevated qua `ShellExecuteExW("runas")` với tham số `"<game>"` và chờ exit code, đúng như chuột phải → Run as administrator; huỷ UAC = `ERROR_CANCELLED`; `open_url` mở link bằng `ShellExecuteW("open", url)` để dùng đúng trình duyệt mặc định; app không tự inject gì), `platform/macos.rs` (**chỉ là lớp GUI quanh `packaging/mac/meguri-mac.command`**: bấm Inject = `/bin/bash <script>` với cwd = thư mục script, stdin = null để `read` cuối script thoát ngay, stdout/stderr stream từng dòng vào khung log; script đóng gói nguyên văn trong `Meguri.app/Contents/Resources/` cạnh `GMStart.exe`; app **không reimplement** logic dò yaagl/wine/wineprefix/game/`pgrep`/env DXMT, không có pre-check riêng, **không có nút chọn file**, nút Inject **luôn bật**; thông báo lỗi là nguyên văn của script, exit code dùng chung bảng với Windows (script `exit "$STATUS"` nên 0/1/2/3 khớp mã GMStart, mã khác hiện `GMStart.exe -> <code>`); muốn `MEGURI_*`/`MEGURI_DRY_RUN` thì chạy tay script trong terminal), `platform/unsupported.rs` (OS khác: chỉ hiện thông báo, `open_url` không làm gì). Tiêu chí bản chất: xoá app đi, chạy tay `GMStart.exe` (Windows) / `meguri-mac.command` (macOS) phải cho kết quả y hệt.
  - `launcher-app/build.rs` nhúng icon `assets/meguri-icon.ico` (tạo từ `assets/meguri-icon1.png` bằng Pillow, gồm 16–256 px) + version info bằng crate `winresource` khi target là Windows; `target_os = "macos"` bật feature `runtime_shaders` của `gpui_platform` (compile Metal shader lúc chạy, khỏi cần `xcrun metal` lúc build). **Phiên bản hiện trên UI** (`core::APP_VERSION`, dòng `Petit Planet · v…` ở title bar và footer) lấy từ biến môi trường `MEGURI_APP_VERSION` do `build.ps1`/`package.ps1` truyền (`1.4.0`, `ttxm1.4.0`), không lấy `Cargo.toml` (crate vẫn `1.3.0`, không bump theo release); build tay bằng `cargo build --release` mà không set biến thì rơi về version của crate. `build.rs` xuất biến đó bằng `cargo:rustc-env` và ghi luôn vào `ProductVersion`/`FileVersion` của PE. Vì vậy `package.ps1 -SkipBuild -AppBuilt` đọc chuỗi trong binary, nếu không thấy đúng version đang đóng gói thì tự `cargo build` lại (tránh phát hành exe hiện version cũ); CI job macOS cũng set `MEGURI_APP_VERSION` trước `cargo build`.
  - `launcher-app/build-mac.sh` (chạy trên macOS sau `cargo build --release`): tạo `launcher-app/dist/Meguri.app` (`Contents/MacOS/meguri-launcher`, `Contents/Resources/GMStart.exe`, `Contents/Resources/meguri-mac.command` (chép nguyên văn từ `packaging/mac/`, `chmod +x`; script tự `cd "$(dirname "$0")"` nên thấy `GMStart.exe` cạnh nó; `open_url` mở link bằng `open <url>`), `AppIcon.icns` từ `assets/meguri-icon1.png` qua `sips` + `iconutil`, `Info.plist` thay `__VERSION__`), `codesign --force --deep --sign -` (ad-hoc, **chưa notarize** → lần đầu chuột phải → Open), zip `Meguri-macOS-v<version>.zip` bằng `ditto --keepParent`. Env override: `BIN`, `OUT_DIR`.
  - **Chưa kiểm chứng**: nhánh macOS mới dừng ở `cargo check --target aarch64-apple-darwin` (cần stub `stitched_shaders.metal` trên Windows) + build trên CI `macos-latest`; chưa ai chạy `Meguri.app` thật trên Mac. Trên Windows đã test: chọn ngôn ngữ, lưu config, nút Inject (UAC hiện, exit code 3 với game giả, huỷ UAC), nút VI/EN, icon exe. Lưu ý: nút bấm là `on_click` chuẩn của GPUI (bấm thả trong cùng nút); khi test tự động phải đưa cửa sổ app lên trên cùng (Zed/game che cửa sổ thì chuột không tới app). UI redesign đã test trên Windows: hover/pressed từng loại nút, focus-visible bằng Tab/Shift-Tab (ring 2px, màu ring đổi theo nền nút), disabled, loading (`Đang inject…` + spinner), màn chọn ngôn ngữ, log cuộn; title bar tự vẽ (kéo cửa sổ, caption buttons min/close, hover nút tail/caption, nút tải bản mới mở đúng trang tags), cửa sổ không còn viền kéo (style `0x14CA0000`: không `WS_THICKFRAME`, không `WS_MAXIMIZEBOX`), log thu gọn mặc định / mở khi bấm đã chụp ảnh kiểm chứng bằng `PrintWindow` trên Windows; tự tắt sau inject thành công đã test bằng hook tạm `MEGURI_FAKE_OUTCOME=ok` (đã gỡ khỏi code): dòng "FAKE OUTCOME" render lúc +0.9s, process thoát exit 0 lúc ~+1.5s, hook `=fail` thì app ở lại; `cargo check --target aarch64-apple-darwin` sạch cảnh báo.

---

## 3. Chạy tool

```powershell
.\bin\GMStart.exe "D:\HoYoPlay\games\Petit Planet Game\PetitPlanet.exe"
```

- Game hiện tại của Operator: `D:\HoYoPlay\games\Petit Planet Game\PetitPlanet.exe` (`GameAssembly.dll` nằm cùng thư mục). Mặc định trong `launcher.cpp` là path khác (`D:/Games/miHoYo Launcher/...`) nên phải truyền path.
- `GMStart.exe` phải chạy **elevated (Run as administrator)** — nếu thiếu sẽ báo `Launch failed: 740` (Win32 error 740 = ERROR_ELEVATION_REQUIRED).
- Cơ chế: tạo process game ở trạng thái suspended, chạy `RtlExitUserThread` remote thread để init loader, `LoadLibraryW` remote thread nạp `bin\PetitPlanetGM.dll` (cùng thư mục với `GMStart.exe`), chờ named event `Local\PetitPlanetGMReady-<pid>`, rồi resume. In ra `GM tool loaded. PID=... Insert toggles panel. See GMTool.log.`
- Mở panel: bấm **Insert** trong cửa sổ game.
- Panel hiện `waiting for game [reconnect]` khi DLL chưa bind được runtime (chờ trong game / sai scene / runtime fault).
- Panel báo `GameAssembly differs from fixed RVA profile (PE/SHA-256). Refresh the offline profile. No game calls made.` → `GameAssembly.dll` không khớp profile, không được gọi game; phải làm profile mới (xem mục 6).

### 3.1 Chạy dưới Wine / yaagl (macOS)

- **Wine/yaagl fallback** (đã test trong Wine 8.0 Linux container với D3D11 giả lập, chưa test trên macOS DXMT thật):
  - `GMStart.exe` (`src/launcher.cpp`): `RunningUnderWine()` kiểm tra export `wine_get_version` trong `ntdll.dll`; nếu có thì bỏ qua chặn UAC `IsElevated()`.
  - `PetitPlanetGM.dll` (`src/graphics.cpp`): cùng kiểm tra `RunningUnderWine()`; nếu có thì **bỏ qua probe D3D12** (vkd3d của Wine assert/abort process khi `D3D12CreateDevice` fail, không phải HRESULT) và chỉ hook DXGI presentation bằng swapchain D3D11. Nếu swapchain D3D11 không hỗ trợ `IDXGISwapChain3` (Wine builtin DXGI), fallback sang vtable `IDXGISwapChain` cho `Present`/`ResizeBuffers` (bỏ `Present1`/`ResizeBuffers1`). Trên Windows thật không có `wine_get_version` → hành vi cũ (D3D12 + D3D11) giữ nguyên.
  - Hệ quả: dưới yaagl (DXMT = D3D11, hoặc D3DMetal = D3D12) overlay chỉ đi đường D3D11; D3D12 command-queue discovery hooks không được cài (chỉ cần cho vài tính năng phụ thuộc D3D12).
- **Cách chạy trong prefix yaagl**: cách dễ nhất là app `Meguri.app` trong `Meguri-macOS-v<version>.zip` (bấm Inject = chạy đúng `meguri-mac.command` đóng gói kèm, output script hiện trong khung log; app không tự dò gì, không có nút chọn file; xem mục 2). Vẫn giữ script `packaging/mac/meguri-mac.command` (được `package.ps1` chép vào `mac\` trong zip release, kèm `mac\HUONG-DAN.txt`) cho ai muốn chạy tay. Cách dùng: mở game bằng yaagl trước (vào trong thế giới), rồi double-click `meguri-mac.command` → nó **attach** vào process đang chạy (không tự launch game, để game giữ nguyên env DXMT của yaagl), rồi bấm `Insert`.
  - Path mặc định của yaagl (đã xác nhận với bạn của Operator): yaagl dir `~/Library/Application Support/Yaagl PP OS`, wine loader `.../wine/bin/wine` (hoặc `wine64` nếu có — script thử `wine64` trước rồi `wine`), prefix `.../wineprefix` (yaagl resolve `./wineprefix` theo cwd = app dir). **Game có thể nằm ở `~/Petit Planet/PetitPlanet.exe` (thư mục home macOS) chứ không phải `Yaagl PP OS/Users/<macuser>/Petit Planet`** — script dò cả `$YAAGL_DIR/Users/*/Petit Planet` lẫn `~/Petit Planet` (và `$YAAGL_DIR/Users/*/Users/*/...` không cần); nếu vẫn sai thì `MEGURI_GAME_DIR="/Users/<macuser>/Petit Planet"`.
  - Script tự dò 3 thứ trên; override bằng `MEGURI_YAAGL_DIR`, `MEGURI_WINEPREFIX`, `MEGURI_GAME_DIR`; `MEGURI_DRY_RUN=1` chỉ in lệnh; `MEGURI_FORCE=1` cho GMStart tự launch game (không khuyến nghị — thiếu env DXMT). Script thoát bằng **đúng mã của `wine GMStart.exe`** (`exit "$STATUS"` ở dòng cuối; `die()` = 1), nên app map được 0 = xong, 1 = không tìm thấy/không chạy được, 3 = inject thất bại.
  - Script export env giống yaagl (`WINEPREFIX`, `WINEMSYNC=1`, `DXMT_ENABLE_NVEXT=1`, `DXMT_LOG_PATH`, `DXMT_CONFIG_FILE`, `WINEDLLOVERRIDES=""`) và truyền path game dạng `Z:\...\PetitPlanet.exe`. Script tìm `GMStart.exe` cùng thư mục hoặc thư mục cha (nên trong zip: `mac/meguri-mac.command` + `GMStart.exe` ở root).
  - Không cần `chmod +x` nếu zip giữ mode; nếu Finder chặn thì chuột phải → Open, hoặc `chmod +x` trong Terminal. Có thể chạy tay:
  `WINEPREFIX=~/Library/Application\ Support/Yaagl\ PP\ OS/wineprefix WINEMSYNC=1 "<yaagl>/wine/bin/wine" GMStart.exe "Z:\Users\<macuser>\Library\Application Support\Yaagl PP OS\Users\<macuser>\Petit Planet\PetitPlanet.exe"` — chú ý: path `Z:` tính từ **gốc filesystem macOS**, nên đường dẫn game thật sự là `Z:\Users\<macuser>\Library\Application Support\Yaagl PP OS\Users\...\PetitPlanet.exe`.
  - **Font dưới Wine/macOS** (`src/menu_ui.hpp` `LoadFonts()`): ngoài `C:\windows\Fonts` (msyh/YuGoth/segoeui/arial...), khi thiếu hoặc không có CJK sẽ thử font hệ thống macOS qua ổ `Z:` (`Z:\System\Library\Fonts\Supplemental\Arial Unicode.ttf`, `Arial.ttf`, `Tahoma.ttf`, `PingFang.ttc`, `STHeiti Light.ttc`, `Hiragino Sans GB.ttc`, `Songti.ttc`, `Z:\Library\Fonts\Arial Unicode.ttf`), rồi `tahoma.ttf`/`verdana.ttf` trong Fonts của Wine; cuối cùng mới `AddFontDefault()` (ProggyClean chỉ ASCII → tiếng Việt thành ô vuông). Lý do: `C:\windows\Fonts` trong prefix Wine/yaagl không có file font Windows → UI tiếng Việt mất dấu/ô vuông. Chưa test trên Mac thật.
  - Lưu ý: chưa xác minh với `PetitPlanet.exe` thật trên macOS/DXMT; anti-cheat của game (nếu có) không được kiểm chứng dưới Wine; `AudioSes.dll` không có trong Wine (chỉ log lỗi, không ảnh hưởng).

---

## 4. Cấu trúc code

Tất cả code runtime nằm trong anonymous namespace của `src/runtime.cpp`, các file `.inl` được `#include` vào cuối (dòng ~325-338): `esp`, `fishing`, `collect`, `uid_display`, `outfit`, **`luca`**, `misc`, `loadlimit`, `auto_drop`, `card_probe`, `auto_cook`, `dialogue`, `build_zoom`, `unstuck`.

| File | Vai trò |
| --- | --- |
| `src/main.cpp` | `DllMain` → `Worker` thread: instance guard mutex `Local\PetitPlanetGMInstance-<pid>`, TLS, hook, message hook (`WM_APP+0x641` = `TickMessage`) gọi `RuntimeTick()` trên Unity window thread (`UnityWndClass`). |
| `src/launcher.cpp` | `GMStart.exe`: launch game suspended + inject DLL. |
| `src/graphics.cpp` | Hook DXGI Present/Present1 → ImGui render + input; resize handling. |
| `src/panel.cpp` | Khung panel ImGui, theme, font, trang. |
| `src/menu_ui.hpp`, `src/menu_pages.inl` | Toàn bộ UI: `ui::Page`, `DrawGeneral/DrawEspPage/DrawCollectionPage/DrawMiscPage/DrawAppearancePage`, các `Card(...)`, `Button(...)`, `Note(...)`, `Hint(...)`, `Remember(...)`. Trang **Appearance** chứa `outfit-local`, `outfit-sets`, **`luca-fruit`**, `uid-display`. |
| `src/menu_preferences.hpp` | Preferences lưu tự động (settings UI). `preferences.lucaId`, `lucaManual` cho Luca. |
| `src/common.hpp` | Kiểu chung, `ThreadFlag`, `ThreadScope`, `#define Log(...) ((void)0)` (dòng ~135). |
| `src/runtime.cpp` | `Api` struct (con trỏ hàm il2cpp dynamic export), `fixed_rva::Resolver table`, `Bind/Invoke/TryInvokeObject/TryInvokeValue/Unbox/FindClass/FindImage/Method/Property/Field/InstanceField/FixedNativeMethod/ResolveNativeMethod`, `Init()`, `TickImpl()`, `GuardedTick()` (SEH), `RuntimeTick()`; xử lý `Command` queue (`Action::ApplyLuca`, `Action::RestoreLuca`, ...). |
| `src/outfit_runtime.inl` | Outfit local; đồng thời định nghĩa helper dùng chung cho các module sau: `OutfitReadable`, `OutfitIsFatal`, `OutfitClass`, `OutfitSignature`, `OutfitStaticField`, `OutfitListItemsOffset=0x10`, `OutfitListSizeOffset=0x18`, `OutfitArrayLengthOffset=0x18`, `OutfitArrayDataOffset=0x20`. Phải include trước module dùng nó. |
| `src/luca.hpp` | State/UI side của Luca (mutex/shared state `SharedLuca`, `LucaEntry`, `LucaStatus`, `ValidLucaId/ParseLucaId/LucaIdText/LucaMatches/LucaLabel`, queue request catalog/probe/name-lookup). |
| `src/luca_runtime.inl` | Toàn bộ runtime Luca: đọc bảng `BLucaHeartCfg`, catalog, apply/restore planet tree, heart (equip + ActivatedLucaHeartList + Execute), probe `luca-probe.txt`, diagnostics. |
| `src/fixed_rva_profile.hpp` | **Generated, 2.3 MB**: `profile::FirstToken/LastToken`, `profile::Methods[]` (index = token − FirstToken → RVA), `profile::Apis[]` (tên export il2cpp → RVA), `profile::ImageSize`, `profile::Timestamp`, `profile::Sha256`, `profile::BoolOutput`. |
| `src/fixed_rva.hpp` | `fixed_rva::Resolver`: `initialize(base, size, timestamp)` kiểm tra ImageSize + TimeDateStamp + SHA-256 file `GameAssembly.dll` trên đĩa; `base`, `ready`, `method(token)`, `find(apiName)`, `boolOutput()`. |
| `src/dynamic_binding.hpp` | `dynamic_binding::Unique<T>` (chọn duy nhất, báo ambiguous khi trùng). |
| `src/managed_read.hpp` | `ReadManagedObject/ReadManagedValue`, `ManagedReadError` — gọi `il2cpp_runtime_invoke` không ném C++ exception. |
| `src/metadata_lookup.hpp`, `src/il2cpp_table.hpp`, `src/obfuscate.hpp` | Helper tra metadata; `OBFS("...")` cho tên bị obfuscate trong build. |
| `src/build_zoom*.hpp/.inl`, `fishing*`, `collect*`, `pickup_runtime.inl`, `esp*`, `auto_drop*`, `auto_cook*`, `card_probe_runtime.inl`, `dialogue*`, `loadlimit*`, `misc*`, `uid_display*`, `unstuck*`, `watering*`, `tree*`, `creature_runtime.inl`, `collection_assist*`, `fps_unlocker.hpp`, `hotkeys.hpp`, `display_text.hpp`, `menu_preferences.hpp` | Các module tính năng khác. |
| `tests/` | Contract tests offline + fixture. Không gọi game. |

### Đổi logo menu (icon thương hiệu)

Icon trong header menu (và Card ESP) là texture nhúng từ `src/meguri_icon.inl` (ảnh 192×128 RGBA, `alpha = max(r,g,b)` để nền đen thành trong suốt). Ảnh nguồn chuẩn hiện tại: `assets/meguri-icon1.png`. Nếu không có texture, `DrawBrand` (`src/menu_pages.inl`) tự rơi về icon vector cũ.

1. Thay ảnh mới vào `assets/` (khuyến nghị vuông hoặc 3:2, nền tối/đen). Giữ tên `assets/meguri-icon1.png` hoặc truyền đường dẫn khác.
2. `.\tools\make-icon.ps1` (hoặc `.\tools\make-icon.ps1 -Source assets\logo-moi.png`) → sinh lại `src/meguri_icon.inl` (cần Python + Pillow + numpy; script in ra số byte và cảnh báo nếu tỉ lệ khác khung hiển thị).
3. `.\build.ps1` → `ALL CONTRACT TESTS PASSED` (DLL nhúng icon mới).
4. Xem thử: `GMUiPreview.vcxproj` **không nằm trong `PetitPlanetGM.sln`** nên `build.ps1` không rebuild preview — chạy MSBuild trực tiếp trên `GMUiPreview.vcxproj` (`/p:Configuration=Release /p:Platform=x64`) rồi chạy `bin\GMUiPreview.exe <thư-mục>` và xem `zh-0.png`.
5. Không cần sửa `graphics.cpp`/`ui_preview.cpp` (dùng chung `gm::icon::IconRgba`). Khung hiển thị 54×36 px + lệch chữ `x=47` trong `DrawBrand` (hoa chỉ chiếm ~x 65-81 / 192 trong ảnh vuông nên chữ đặt sát hoa chứ không sát mép khung); ảnh vuông sẽ bị kéo dọc theo khung 3:2 — sửa `point(54,36)`/`47` nếu logo mới khác tỉ lệ.

### Kiến trúc runtime (tóm tắt luồng)

1. `RuntimeTick()` (Unity thread): `ThreadScope(InRuntime)`, `GuardedTick()` → `TickImpl()`.
2. `TickImpl()`: đọc snapshot, thực thi `Command` queue (`outfit`, `luca`, ...), gọi `TrackXxx()`/`UpdateXxx()` định kỳ, publish state đã copy sang `shared` state (mutex) cho UI đọc.
3. UI (`menu_pages.inl`) chỉ đọc `Status()` bản copy và push `Command`/request; không tự gọi game API.
4. Game API gọi qua `il2cpp_runtime_invoke` (`TryInvokeObject`/`TryInvokeValue`) với `MethodInfo*` lấy từ metadata runtime; hoặc gọi raw native qua `fixed_rva::Resolver` (`table.method(token)`) chỉ khi cần hàm không tiện invoke (struct return, static-getter với `GameSceneAccessor`, helper nội bộ).

---

## 5. Quy ước & pattern bắt buộc

- **Log bị tắt**: `src/common.hpp:135` `#define Log(...) ((void)0)` và `main.cpp` bọc `#if 0` quanh định nghĩa `Log`. Trong build hiện tại **không có `GMTool.log`, không console output**. Đừng bảo Operator xem `GMTool.log`. Diagnostics thực tế = **message trên panel** + **file probe** (`%LOCALAPPDATA%\PetitPlanetGM\...`). (Trong code vẫn viết `Log(...)` theo thói quen, nhưng đừng dựa vào nó để debug.)
- **SEH guard**: mọi đoạn gọi game/deref có thể fault phải nằm trong hàm `GuardXxx()` riêng: `__try { ... } __except(OutfitIsFatal(GetExceptionCode())?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH) { ... }`. MSVC cấm `__try` trong hàm có object C++ cần unwind (lỗi C2712) → hàm `__try` chỉ dùng biến POD và gọi hàm thường bên trong.
- **ThreadScope**: `ThreadScope scope(InXxx); if(!scope.entered) return;` để chống vào lại (re-entrancy) qua hook; flag trong `ThreadFlag` ở `common.hpp` (Luca có `InLuca=64`).
- **Bindings**: trong `EnsureXxx()` (một lần, có flag `initialized/resolved/faulted`):
  - `OutfitClass(image, "TenClass", "anchorMethod" [, anchorIsField=true])` tìm class theo tên + anchor (chống trùng tên).
  - `Method(cls, name, returnType, {"Param.Type", ...})` + `OutfitSignature(method, isStatic, returnType, {...})` để xác thực đúng overload.
  - `InstanceField(cls, name, type, width)` / `nameOffset(cls, name)` cho offset field.
  - Field/method của game có thể obfuscate tên → `OBFS("...")` (xem `obfuscate.hpp`).
  - Binding lỗi thì ném `std::runtime_error`; `EnsureXxx` bọc `try/catch` và đặt message UI thay vì crash.
- **UI/state tách đôi**: `src/<feature>.hpp` giữ kiểu dữ liệu thuần + shared state có mutex (`SharedLuca`, `SharedOutfit`, ...) + logic thuần test offline được; `<feature>_runtime.inl` giữ binding + gọi game. Test contract test phần `.hpp`.
- **Fixed RVA profile**: mọi địa chỉ code gọi trực tiếp phải qua `table.method(token)` (token lấy từ `api.methodToken(MethodInfo*)` hoặc biết sẵn) hoặc `table.find("il2cpp_xxx")`; không đọc instruction runtime, không tự tính offset từ build khác. `table.ready` phải true (đã verify SHA-256). `FixedNativeMethod(method)` map `MethodInfo*` → địa chỉ native; dùng cho MinHook (vd `auto_cook_runtime.inl` hook `CheckRectCode`/`PackAndSend`).
- **Raw call**: `reinterpret_cast<Ret(*)(Args...)>(table.method(token))`, kiểm `Executable(ptr)` trước; convention MS x64 (4 arg đầu: rcx, rdx, r8, r9; struct 8 byte trả trong rax; struct 16 byte qua `xmm0`).
- **Managed List/Dictionary layout trên build Unity này**:
  - `List<T>`: `_items` (Ptr) `+0x10`, `_size` (int32) `+0x18`; mảng `T[]`: length (int64) `+0x18`, data `+0x20`.
  - `Dictionary<K,V>`: `_entries` (Ptr) `+0x18`, `_count` (int32) `+0x20`, `_freeCount` (int32) `+0x28`; entry 24 byte: hashCode `+0`, next `+4`, key `+8`, value `+16` (entry hashCode < 0 = free slot).
  - `LucaReadUIntList` / `LucaReadObjectList` trong `luca_runtime.inl` kiểm `List`1` + namespace `System.Collections.Generic` trước khi đọc.
- **Không bao giờ gửi request server** cho các tính năng local; UI phải ghi rõ client-only.

---

## 6. Game / target notes

- Game: Unity IL2CPP x64, `GameAssembly.dll` ở thư mục game; `PetitPlanet_Data\il2cpp_data\Metadata\global-metadata.dat` tồn tại nhưng **bị obfuscate/encrypt** — grep tên class (`A9709DBFAB2DE444`, `LucaHeartEffectData`, ...) ra 0 hit → **không parse metadata offline**. Muốn biết class/method/field thì phải **runtime probe** qua il2cpp export API (nút "Export Luca API probe report" ghi `%LOCALAPPDATA%\PetitPlanetGM\luca-probe.txt`).
- PE sections của `GameAssembly.dll` (theo profile hiện tại): `.text` VA `0x1000` vsz `0xee9b76`; `.data` VA `0x493e000`; `.pdata` VA `0x54dc000` vsz `0xb95f80` raw `0xb96000` (RUNTIME_FUNCTION 12 byte: begin,end,unwind, sort theo begin); `il2cpp` VA `0x60f4000` vsz `0xf3159ae`.
- Profile chỉ đúng cho đúng file `GameAssembly.dll` (ImageSize + TimeDateStamp + SHA-256). Game update → profile mismatch → phải regenerate `src/fixed_rva_profile.hpp` + `tests/fixed-rva-profile.json` (chưa có tool regenerate trong repo; trước đây làm ngoài).
- `tests/fixed_rva_tests.hpp` + `tests/fixed-rva-profile.json` kiểm tính nhất quán offline của profile.

### Công cụ RE offline (thư mục tạm, không nằm trong repo)

`C:\Users\khong\AppData\Local\Temp\iris-work\` (có thể còn hoặc mất; nếu mất thì tự viết lại, đều là script Python đọc PE):

- `peutil.py` — đọc PE `GameAssembly.dll`: `.sections` (name, va, vsz, raw, rsz), `.off(rva)`, `.read(rva, n)`, `.b`.
- `disrva.py <rva>` — disassemble từ RVA; env `DIS_MAX` (số instruction, default 120), `DIS_LIMIT` (bytes, default 900), `DIS_BACK=hex` (bytes trước đó). Không hỗ trợ `DIS_SKIP`. Truyền env dạng số thập phân. Ví dụ: `DIS_MAX=200 DIS_LIMIT=1600 python disrva.py 0xac27190`.
- `rva2name.py <rva...>` — map RVA → token/method name dựa trên probe dump (`luca-probe.txt`) + profile; token không có trong probe in `(not dumped in probe)`.
- `rva2tok.py <rva...>` — RVA → token.
- `tokgen.py`, `tokdis.py`, `tok.py`, `dumpnames.py`, `findimm.py`, `findcall3.py`, `pdata.py`.
- Các bản dump asm đã cache: `waitdone.asm`, `env.asm/env2.asm/env3.asm`, `effect.asm/eff2.asm/emi.txt`, `equip.asm`, `lhd.asm/lhd2.asm`, `ond.asm`, `pt.asm`, `refresh1.asm/refresh2.asm`, `setprefab.asm/setprefab2.asm`, `isallowed.asm`, `emi2.asm`, `idlist.asm`, `unapply.asm/unapply2.asm`.
- Quy trình tìm hàm: grep ASCII/method name trong probe → token; `rva2tok.py` / `fixed_rva_profile.hpp` → RVA; `disrva.py` → đọc logic; các `call` tới hàm không nằm trong profile có thể tra bằng `rva2name.py` nếu probe có dump, hoặc đọc trực tiếp.
- Lưu ý: shell trên máy Operator đôi khi bị classifier chặn/timeout → retry là được; Write/Read/Edit/Grep/Glob luôn chạy.

---

## 7. Tính năng Luca (chi tiết — đã hoàn thành)

### 7.1 Mục tiêu & kết quả

Operator muốn đổi **quả Luca trên cây hành tinh** thành một Luca bất kỳ (điển hình **201018 "Nước Suối Nóng Suối Tuyết"**, tiếng Trung "雪泉温泉水"?) — thực tế tên hiển thị lấy từ bảng config — **và đổi luôn môi trường nước/sông của hành tinh** sang look của Luca đó. Yêu cầu: client-only, không gửi server, **Restore** phải trả lại nguyên trạng (cả quả + nước).

Trạng thái: **DONE và đã được Operator test thực tế** — bấm Apply là quả đổi + nước đổi ngay; bấm Restore original là về cũ ngay lập tức.

### 7.2 UI (trang Appearance → card "Trái Luca" / "Luca fruit")

- Nút **Load Luca list** (`luca.RequestCatalog()`): đọc bảng config `BLucaHeartCfg` (lucaId + tên + cột `effect`) vào catalog local (`luca.hpp`), hỗ trợ search theo tên/ID. Bộ lọc nhóm giống trang outfit (radio): **Tất cả / Đồng cỏ / Bờ biển / Sông / Vách núi / Bầu trời** — nhóm suy ra từ `effect` (`LucaCategoryForEffect`: 1,12 = Đồng cỏ; 3,6 = Bờ biển; 2 = Sông; 4 = Vách núi; 7,9,10 = Bầu trời; còn lại = Unknown, chỉ hiện ở "Tất cả"). Catalog sort theo nhóm rồi tên. Card hiển thị giống trang outfit: không encode tên nhóm trong list, lọc bằng radio + search.
- **Chọn nhiều quả**: click trong list để bật/tắt từng quả (`preferences.lucaIds`, tối đa 16, lưu thành `luca_ids=a,b,c`; tương thích ngược `luca_id` cũ). Không còn ô nhập ID tay / tra tên / thêm ID thủ công (đã xoá cho gọn, giống trang outfit); mọi thao tác chọn đi qua danh sách đã đọc.
- Nút **Apply selected Luca** (`Action::ApplyLuca`, `Command.lucaIds` + `Command.lucaId` legacy), nút **Restore original** (`Action::RestoreLuca`) — disabled nếu chưa có snapshot gốc. Hiển thị `applyMessage`, danh sách `appliedIds/appliedSlots`, `Planet tree slots: ...`.
- Nút **Export Luca API probe report** (`RequestProbe()` → `GuardLucaProbe` → `RunLucaProbe` ghi `%LOCALAPPDATA%\PetitPlanetGM\luca-probe.txt`). Probe là read-only, gồm: class dump liên quan (tên class/field/method có token), bảng config, và `[Section: Luca apply state]`.
- Preferences: `preferences.lucaIds`, `preferences.lucaId` (id đầu tiên, legacy). `preferences.lucaManual` / key `luca_manual` vẫn còn trong parser để tương thích settings cũ nhưng UI không còn dùng.
- Trong `runtime.cpp` TickImpl: `GuardLucaCatalog(s.heartbeat)`, `GuardLucaNameLookup()`, `GuardTrackLuca()` (refresh `lucaApply` state mỗi tick, read-only), `luca.TakeProbeRequest()` → `GuardLucaProbe()`; `Action::ApplyLuca` → `GuardApplyLuca(ids)`, `Action::RestoreLuca` → `GuardRestoreLuca()`.

### 7.2b Apply nhiều quả (miễn là đủ slot)

- `ApplyLucaCore(ids)` lập kế hoạch: quả nào đã nằm trên cây thì giữ slot đó, quả mới lấp slot trống (ưu tiên slot đã mở theo `GetUnlockedLucaSlotNum`, rồi slot trống bất kỳ). Nếu số slot của cây (`layout.size()`) ít hơn số quả chọn → **không đổi gì**, báo `Not enough planet tree Luca slots...`.
- **Giới hạn ô đã mở khoá**: `LucaSelectionFitsSlots(layout, unlockedSlots, selected, freeUnlocked, neededNew)` đếm số ô trống trong `unlockedSlots` ô đầu của layout (quả đang trang bị sẵn chiếm ô của nó, không tính là cần ô mới); chỉ quả chọn chưa có trên cây mới cần ô mới. Nếu `neededNew > freeUnlocked` → runtime **từ chối toàn bộ**, không đổi gì, message `Not enough unlocked Luca slots: ...; nothing changed`; trên UI hiện cảnh báo màu cam và **disable nút Apply** (dùng `lucaStatus.unlockedSlots` + `lucaStatus.slots`), Restore vẫn bấm được.
- Từng quả được áp dụng độc lập qua `ApplyOneLucaSlot` (ApplySlotLucaBall → SetLucaBallTemporary/SetLucaBall → fallback patch `LucaDataList`; mỗi entry bị patch lưu trong `lucaApply.patchedEntries` để restore). Quả nào fail thì quả khác vẫn áp dụng, message liệt kê phần fail.
- Heart: `LucaHeartApply` chạy cho từng quả (id, slot), chỉ unequip heart trùng đúng slot đó; `ActivatedLucaHeartList` = tất cả heart đang equip với các id cheat xếp cuối theo thứ tự chọn (hiệu ứng quả cuối thắng). Snapshot gốc vẫn chụp 1 lần ở lần apply đầu; Restore trả lại toàn bộ.
- Status: `LucaStatus.appliedIds/appliedSlots` (+ `appliedId/appliedSlot` = phần tử đầu); `TrackLucaApply` kiểm từng cặp id/slot còn trên cây.

### 7.3 Đường quả trên cây (đã hoạt động từ trước)

- Class `PlanetTree` (namespace `miHoYo.HYG`, `GetCurEICPlanetTree` trả `EICPlanetTree` của scene).
- `EICPlanetTree`: `GetPlanetTreeLucaData()` → `List<LucaData>`; `GetLucaSlotLayout()` → `List<UInt32>`; `ApplySlotLucaBall(int slot, uint id)`; `SetLucaBall()`; `SetLucaBallTemporary(int, uint)`; `IsLucaSlotUnlocked(uint)`; `GetUnlockedLucaSlotNum()`.
- `LucaData` fields (probe xác nhận): `SlotIdx` `+0x10` (uint), `Id` `+0x14` (uint), `IsActivate` `+0x18` (bool); methods `SetSlotIdx`, `SetActivate`, `SetId`.
- `EICPlanetTree` field `_tempGo` (`List<GameObject>`), `_lucaOnBranch` (`List<Entity>`), `_lucaTempSwapTarget` / `_lucaTempSwapSnapshot` (Dictionary<int,uint>), `<LucaDataList>k__BackingField`.
- Apply (`ApplyLucaCore`): snapshot layout gốc lần đầu; gọi `ApplySlotLucaBall(slot, id)`; nếu tree không nhận thì **patch trực tiếp** entry `LucaData` khớp slot (`patchedObject`, lưu giá trị gốc để restore) rồi gọi `SetLucaBall()`/`SetLucaBallTemporary`; đọc lại `layout`/`infos` để xác nhận (`LucaLayoutContains`/`LucaDataContains`).
- Restore (`RestoreLucaCore`): trả entry bị patch, gọi `ApplySlotLucaBall(slot, giá trị gốc)` cho các slot khác, gọi `SetLucaBall()` nếu cần, đọc lại xác nhận.
- Lưu ý: `ApplySlotLucaBall` đôi khi không được tree chấp nhận ngay (message "the tree did not accept it via ApplySlotLucaBall"), nhưng patch trực tiếp + `SetLucaBall` làm quả đổi hiển thị.

### 7.4 Đường môi trường nước/sông (LucaHeart) — phần quan trọng nhất

Dữ liệu:

- **`LucaHeartData`** (lấy qua static `CsLucaHeartModuleUtil.get_LucaHeartData()`, cũng có trong `LucaHeartModule` singleton ở static slot `0x50f68a8`: `[slot]→+0x28→+0x40→[+8]→+0x38→[rax]` = X; `X+0x18` = `LucaHeartData`, `X+0x10` = `EffectExecute`, `X+0x18`+0x10 = `EffectExecute`... — chain này xác nhận trong `unapply2.asm`/`idlist.asm`).
  - Fields (probe): `EffectExecute` (LucaHeartEffectExecute) **`+0x10`**; `_datas` (`List<SingleLucaHeartData>`) **`+0x18`**; `ActivatedLucaHeartList` (`List<UInt32>`) **`+0x20`**; `_unlockPerformanceLucaHeartId` (uint) `+0x28`.
  - Methods: `GetEquippedLucaIds()` (token `0x602ee83`, RVA `0x98b6ab0`), `GetEquipedLucaByEffectId(uint)` (`0x602ee82`), `ClientEquipLucaHeart(uint id, uint slot)` (`0x602ee84`, `0x98b6cc0`), `ClientUnEquipLucaHeart(uint)` (`0x602ee88`), `FindLucaHeartDataById(uint)` (`0x602ee87`, `0x98b6d90`), `GetLucaDataById(int)`, `ResetRuntimeState()`, `GetReplacePrefabPath(string)` (`0x602ee91`, `0x98b8d60`), `RefreshData(...)`.
- **`SingleLucaHeartData`** fields (probe): `npcCfg` `+0x10`, `cfg` `+0x20` (16 byte struct), `EffectCfgs` `+0x30`, `id` `+0x38` (uint), `unlockTimestamp` `+0x40`, `latestEquipTime` `+0x48`, `slotIdx` `+0x50` (uint), `bEquiped` `+0x54` (bool), `isPtPlayed` `+0x55`, `bUnlock` `+0x56`, `equipedTimestamp` `+0x58`. Methods `ClientEquip(uint)` (`0x6035075`), `ClientUnEquip()` (`0x6035077`), `RefreshData(Proto)` (`0x6035076`).
- **`LucaHeartEffectExecute`** (heart.EffectExecute): field `_effectsDict` (`Dictionary<int, List<effect>>`) tại **`+0x10`** (key = lucaId, vd 201000..201022, 9991..9993; value = danh sách effect object của Luca đó). Methods (token `0x6008b76..0x6008b84`): `Execute()`, `ApplyLucaEffect` (2 overload), `UnApplyAllLucaEffects`, `ExecuteMethodImpl`, `InitEffect`, `IsEquippedLucaEffectUpdateAllowedInScene`, `Dispose`, `.ctor`, `WaitLucaEffectApplyDone` coroutine (`MoveNext`).
- **`LucaHeartEffectData`** (probe): `ID` `+0x10`, `Desc` `+0x18`, `ImplDatas` `+0x20`. **`LucaHeartEffectSetData`** (token `0x60007295`): `EffectDatas` `+0x18`.
- **`BLucaHeartCfg`** row (config): `lucaid` (vd 201018), `effect` (`"2"` với 201018), `lucaowner` (1007), `lucafromtype` (4), tên hiển thị. Bảng đọc qua ExcelDatabase runtime (xem `luca_runtime.inl` đầu file).

Luồng hiệu ứng thật trong game:

1. Server notify → `LucaHeartModule.OnLucaHeartUpdateCurInfoNotify` (RVA `0xbb85e50`): copy list id từ notify vào `[this+0x18]+0x20` = **`LucaHeartData.ActivatedLucaHeartList`**, rồi gọi `EffectExecute.Execute()`.
2. `Execute()` (token `0x6008b7f`, RVA `0xac27190`):
   - Bắn event `0x864` qua `0xcddfff0(0x864,&out)` + `0xef72bd0(out, 2)` nếu có listener.
   - `sceneType = 0xcc4dd60()` (token `0x601df44`); nếu `IsEquippedLucaEffectUpdateAllowedInScene(sceneType)` false → return.
   - Start coroutine sau 0.15s qua runner (`0xd531ba0(runner, sceneType, &struct16, 0.15f, delegate)`); delegate gọi `WaitLucaEffectApplyDone(effect)` (0xac26390) → `StartCoroutine` (`0xc086910`).
3. Coroutine `WaitLucaEffectApplyDone.MoveNext` (RVA `0xac27910`):
   - State 0: lấy `acc = 0xcbffa60(0)` (GameSceneAccessor, struct 8 byte trả trong rax; low dword = sceneId); kiểm scene (`0x8bfd750(sceneId)`, `0x8c01e90(scene)`) và manager (`0xeb6e730(&acc, class)`); gọi `0xb43cda0(mgr, scene+0x38, 1)`; chờ các hiệu ứng cũ apply xong (duyệt `[mgr+0x28]`, virtual `vt[0x1a8](item, vt[0x1b0])`); xong thì sang state 2.
   - State 2: `elem = object_new(*(Ptr*)(base+0x5102a28))`; `arr = array_new(*(Ptr*)(base+0x50ccf60), 1)`; `arr[0x20] = elem`; gọi `UnApplyAllLucaEffects(acc, 0, arr)` + `ApplyLucaEffect(acc, 0, arr)`; nếu `mgr+0x10` có phần tử → `0xd102a10(mgr, [mgr+0x10])`; rồi `UnApplyAllLucaEffects(acc, 2, *(Ptr*)(base+0x50ccff8))` + `ApplyLucaEffect(acc, 2, ...)`; `WaitForSeconds(float)` → state 3.
   - State 3: reset, gọi `0xd533610(obj, xmm1, 0)`, raise event `0x87b`, return false.
4. `ApplyLucaEffect(acc, phase, args)` (token `0x6008b80`, RVA `0xac274c0`): lấy id list = **`0xcba2c10(acc)`**; nếu list rỗng → không làm gì; gọi `ExecuteMethodImpl(ids, method=1 (Apply), phase, acc, args)`.
   Overload `ApplyLucaEffect(ids, phase, args)` (token `0x6008b81`, RVA `0xac27720`): dùng list truyền vào, kiểm `acc=0xcbffa60(0)` + gate `0xcba22b0(acc)`, rồi `ExecuteMethodImpl(ids, 1, phase, acc, args)`.
5. `UnApplyAllLucaEffects(acc, phase, args)` (token `0x6008b7a`, RVA `0xac26470`): dựng `List<UInt32>` từ **toàn bộ key > 0** của `_effectsDict` (mọi Luca id có effect, không phải chỉ tim đang equip), rồi `ExecuteMethodImpl(list, method=2 (UnApply), phase, acc, args)`.
6. `ExecuteMethodImpl(ids, method, phase, acc, args)` (token `0x6008b78`, RVA `0xac25d90`): với mỗi id → `_effectsDict.TryGetValue(id)` → với từng effect object: `effectPhase = vt[0x178](effect, vt[0x180])`; nếu `phase==3 || phase==effectPhase`: method 1 → `vt[0x168](effect, acc, args)` Apply; method 2 → `vt[0x1a8](effect, acc, args)` UnApply.
7. **`0xcba2c10(acc)`** (token `0x601d787`, id list getter) — các nhánh:
   - scene invalid → list default static.
   - `scene != 0 && [scene+0x58] != 0 && [scene+0x58]+0x50 == 0x65` → dict TryGetValue `0xeb6e610` → `[out+0x18]`.
   - `[scene+0x58]+0x50 == 0x63` hoặc `0xb58c4a0(sceneType, const)` → tạo `List<UInt32>` mới + delegate → tail `0xcba2500(sceneType, scene+0x38, delegate)` → coalesce `0xcba2ae0`.
   - `[scene+0x58]+0x54 == 2` (**scene hành tinh**) → trả **`LucaHeartData.ActivatedLucaHeartList`** (`[X+0x18]+0x20`), null → default.
   - còn lại → default static list.
   - Gate `0xcba22b0(acc)` (token `0x601d784`): scene valid && `[scene+0x58]` != null && `[scene+0x58]+0x54 == 2`.
8. Event `0x864` → **`EnvironmentSystemManager.OnLucaHeartReplacePrefabChange`** (token `0x6034fee`, RVA `0xa3d8150`; listener của event này): lấy singleton env mgr tại static slot **`0x5312328`** (`[base+0x5312328]`); nếu mgr && `[mgr+0x10] != 0`: gọi `0x9c8f3b0(mgr)` (early-return nếu `[mgr+0x84] != 1`; bên trong `0x9c8d470`, virtual call, `0x9c8f690`, duyệt `[mgr+0xf8]`), rồi `0xa3cfbd0(mgr, arg)` → (trong đó `0x9c8e470` gọi `LucaHeartData.GetReplacePrefabPath(path)` → `EffectExecute.GetReplacePrefabPath(acc, path)` (RVA `0xac258c0`, token `0x6008b77`) → id list `0xcba2c10(acc)` → thay prefab nước/sông theo Luca đang active).

**Nguyên nhân gốc (đã fix):** đường apply local chỉ gọi `ClientEquipLucaHeart` + `Execute()` mà **không cập nhật `ActivatedLucaHeartList`**. Ở scene hành tinh, `0xcba2c10(acc)` trả về chính list đó → list cũ/rỗng → `ApplyLucaEffect` không thấy id → `GetReplacePrefabPath` trả path gốc → nước không đổi (dù quả trên cây đổi). Đường notify thật ghi list này trước khi gọi `Execute()`.

**Cách fix (trong `src/luca_runtime.inl`):**

- Bind `heartActivatedOffset` (field `ActivatedLucaHeartList`, type `System.Collections.Generic.List<System.UInt32>` trên `LucaHeartData`) + `heartListClear` (`List<UInt32>.Clear()`) / `heartListAdd` (`List<UInt32>.Add(uint)`), resolve lúc `EnsureLucaApply` và lazy-resolve lần nữa trong `LucaHeartSetActivated` nếu cần.
- Helpers: `LucaHeartActivatedList(heart)`, `LucaHeartReadActivated(heart, ids)`, `LucaHeartSetActivated(heart, ids, how)` — gọi managed `Clear` rồi `Add` từng id; nếu không được thì fallback ghi thẳng buffer `List<T>` (`_items` + `_size`, cần capacity đủ); đọc lại và so sánh; `how` = `managed` / `direct` / mã lỗi.
- `LucaApplyState` thêm `heartOriginalActivated` + `heartOriginalActivatedCaptured` (snapshot lần apply đầu).
- `LucaHeartApply` (sau khi equip, **trước** `LucaHeartRunExecute`): snapshot list gốc; `LucaHeartSetActivated(heart, {id})`; note thêm `activated=[...](managed|direct)`.
- `LucaHeartRestore` (**trước** `LucaHeartRunExecute`): `LucaHeartSetActivated(heart, heartOriginalActivated)`; clear captured flag; note thêm `activated=[...]`.
- Restore cũng trả `bUnlock`, `bEquiped`, `slotIdx` của từng `SingleLucaHeartData` theo snapshot.

**Hành vi hiện tại (đã test):** Apply 201018 → quả đổi + `equippedIds=[201018]` + `ActivatedLucaHeartList=[201018]` → nước/sông đổi ngay; Restore original → mọi thứ về cũ ngay. Không có gì gửi server; relog/restart là sạch.

### 7.5 Các token/RVA Luca đã xác minh (dùng cho `table.method`)

| Token | RVA | Hàm |
| --- | --- | --- |
| `0x6008b77` | `0xac258c0` | `LucaHeartEffectExecute.GetReplacePrefabPath(acc, path)` |
| `0x6008b78` | `0xac25d90` | `ExecuteMethodImpl(ids, method, phase, acc, args)` |
| `0x6008b79` | `0xac26390` | `WaitLucaEffectApplyDone(effect)` → IEnumerator |
| `0x6008b7a` | `0xac26470` | `UnApplyAllLucaEffects(acc, phase, args)` |
| `0x6008b7b` | `0xac26970` | `ExecuteMethod` |
| `0x6008b7c` | `0xac26a60` | `InitEffect` |
| `0x6008b7d` | `0xac27020` | `IsEquippedLucaEffectUpdateAllowedInScene()` |
| `0x6008b7e` | `0xac270c0` | `<Execute>b__3_0` |
| `0x6008b7f` | `0xac27190` | `Execute()` |
| `0x6008b80` | `0xac274c0` | `ApplyLucaEffect(acc, phase, args)` |
| `0x6008b81` | `0xac27720` | `ApplyLucaEffect(ids, phase, args)` |
| `0x6008b82` | `0xac26460` | `.ctor` |
| `0x6008b83` | `0xac27900` | `Dispose` |
| `0x6008b84` | `0xac27910` | `WaitLucaEffectApplyDone.MoveNext` |
| `0x601df0c` | `0xcbffa60` | `GameSceneAccessor(int sceneId)` (8 byte trong rax) |
| `0x601df44` | `0xcc4dd60` | `sceneType()` |
| `0x601d784` | `0xcba22b0` | gate `(acc)` — scene valid & `[scene+0x58]+0x54==2` |
| `0x601d787` | `0xcba2c10` | id list getter `(acc)` → `List<UInt32>` |
| `0x601d785` | `0xcba2500` | nhánh dựng list theo scene |
| `0x601d786` | `0xcba2ae0` | coalesce list |
| `0x6034fee` | `0xa3d8150` | `EnvironmentSystemManager.OnLucaHeartReplacePrefabChange` |
| `0x602f3a3` | `0x995c3e0` | `LucaHeart.IsLucaEffectEquip` |
| `0x602f3a4` | `0x995c530` | `LucaHeart.GetEquipedLucaByEffectId` |
| `0x6028d10` | `0x8da8530` | `MonoLucaHeartSceneTool.SetLucaPrefab` (chỉ XLua gọi) |
| `0x6028d18` | `0x8da8890` | `SetLinkEffect` |
| `0x6028cff` | `0x8da6370` | `FindSlot` |
| `0x6028d09` | `0x8da78b0` | `ClearSlot` |
| `0x602ee87` | `0x98b6d90` | `LucaHeartData.FindLucaHeartDataById` |
| `0x602ee84` | `0x98b6cc0` | `ClientEquipLucaHeart` |
| `0x602ee83` | `0x98b6ab0` | `GetEquippedLucaIds` |
| `0x602ee91` | `0x98b8d60` | `LucaHeartData.GetReplacePrefabPath(string)` |
| `0x601477c` | `0xbdb60e0` | XLua wrap `_m_SetLucaPrefab` |
| `0x60007295` | — | token của `LucaHeartEffectSetData` |
| `0x6035074..77` | — | `SingleLucaHeartData`: `.ctor`, `ClientEquip`, `RefreshData`, `ClientUnEquip` |

Helper raw không có token trong probe (RVA trực tiếp, có thể đổi nếu game update): `0xe231c0` object_new(klass), `0xe5d7e0` array_new(klass,len), `0x8bfd750` lấy scene theo sceneId, `0x8c01e90` scene hợp lệ, `0xb58c4a0` check sceneType, `0xeb6e610` dict TryGetValue scene, `0x117eb490` class-init check, `0xba910e0` metadata-init check, `0x12068d00` Dictionary.TryGetValue, `0x962e9e0` ExecuteMethodImpl bản shared-generic, `0x969b060` / `0x96aede0` / `0x90c43a0` các bản generic dùng chung của UnApplyAll/Apply/ids getter, `0xd531ba0` runner schedule, `0xc086910` StartCoroutine, `0xc087120` WaitForSeconds, `0xcddfff0` event subscribe, `0xef72bd0` invoke event (int), `0xcdc9c70` raise event, `0xd533610`, `0xd102a10`, `0x9c8f3b0`/`0x9c8d470`/`0x9c8f690`/`0x9c8e470`/`0xa3cfbd0`/`0xa3ccdf0`/`0xa3d0090` (env manager refresh), `0x90d0930` body của IsEquippedLucaEffectUpdateAllowedInScene.

Static slots/constants: `0x50f68a8` (LucaHeartModule singleton chain), `0x5312328` (EnvironmentSystemManager singleton ptr), `0x5102a28` (class phần tử args array coroutine), `0x50ccf60` (`Object[]` class), `0x50ccff8` (args array cho phase 2), `0x50f8d78` (coroutine runner static), data RVA `0xf9e140` (struct 16 byte `{0,0,0,1.0f}`), `0xf9e12c` (float `0.15f`).

### 7.6 Probe `luca-probe.txt`

- Đường dẫn: `C:\Users\khong\AppData\Local\PetitPlanetGM\luca-probe.txt`; Operator hay copy vào root repo để gửi.
- Cấu trúc: header; dump class (field + offset, method + token) theo anchor; `[Section: Luca config tables]`; `[Section: Luca apply state]`.
- Trong `[Section: Luca apply state]` hiện có: `tree`, `layout`, `dataListOffset`, `slot i id=...`, `data slot=... id=... active=...`, `unlockedSlots`, `_tempGo`, `_lucaOnBranch`, `_lucaTempSwapTarget/Snapshot`, `dataListField`, `LucaHeartData`, `equippedIds=[...]`, `heartDatasOffset`, `effectExecute`, `effectsDictOffset`, **`ActivatedLucaHeartList offset=0x20 list=... ok=1 ids=[...] clear=... add=...`**, `heartDatas count=...`, `heart id=... slot=... eq=... unlock=... pt=... cfg=[...] effectCfgs=...`, `FindLucaHeartDataById(201018)`, `effect 1..13 equipped=[...]`, `effectsDict entriesOffset=... entries=... count=... keys=[...]`, **`sceneDiag ran=1 exception=0x0 tableReady=1 sceneType=... acc=... gate=1 idList=...`**, `sceneDiag idList type=... ok=1 ids=[...]`, `sceneDiag envMgr=... envMgr+0x10=... envMgr+0x84=... envMgr+0xf8=...`.
- Probe chạy read-only trong tick; phần `sceneDiag` gọi raw 4 hàm qua `table.method` trong SEH guard (`LucaReadSceneDiag`/`GuardLucaSceneDiag`).

### 7.7 Các điểm chưa xác định (nếu cần đào sâu)

- Ý nghĩa chính xác của các `phase` (0, 2, 3) trong `ExecuteMethodImpl` và của `LucaHeartEffectSetData`/`LucaHeartEffectData.ImplDatas`.
- Các event id khác: `0x82b` (SingleLucaHeartData.ClientEquip `0xa3df0f0`), `0x82c` (ClientUnEquip `0xa3df3b0`), `0x87b` (coroutine state 3), `0x8a2` (notify — không tìm thấy caller tĩnh), `0x8a3` (`0x8d5a9c0`, `0xd4969d0`).
- Vai trò đầy đủ của `MonoLucaHeartSceneTool.SetLucaPrefab` (chỉ đường Lua/UI đặt prefab, không phải đường effect).

---

## 8. Pitfalls / những cái từng sai (đừng lặp lại)

- `global-metadata.dat` bị obfuscate → không grep tên class offline được; luôn dùng runtime probe.
- `Object[]` class slot là `0x50ccf60` (không phải `0x5102f60`).
- Static slot `0x50f68a8` trỏ `LucaHeartModule` singleton (chain 5 lần deref), không phải list struct.
- `0xcba2c10(acc)` ở scene `+0x54==2` trả **`ActivatedLucaHeartList`**, không phải list static mặc định.
- `List<T>`: size ở `+0x18`; `Dictionary`: `_entries` ở `+0x18`, `_count` `+0x20`, `_freeCount` `+0x28`; entry 24 byte.
- Trong `EnsureLucaApply`, biến `heartClass` là **class** `LucaHeartData`; muốn đọc field của instance phải lấy instance qua `lucaApplyApi.getHeart` (đừng `memcpy` từ class).
- Đừng bảo Operator xem `GMTool.log` — build này `Log()` là no-op.
- Build khi game đang chạy sẽ fail (DLL locked); bảo Operator đóng game hoặc tự kiểm tra process trước.
- `GMStart.exe` cần quyền admin, nếu không lỗi `Launch failed: 740`.
- Shell có thể bị policy chặn ngẫu nhiên → retry thay vì kết luận.

---

## 9. Checklist trước khi báo "done"

1. `.\build.ps1` exit 0 và in `ALL CONTRACT TESTS PASSED`; xoá `build.log` nếu có.
2. Test mới cho logic thuần (nếu thêm) nằm trong `tests/<feature>_tests.hpp` và được gọi trong `tests/contracts.cpp`.
3. Tính năng client-only: không gửi request server; Restore trả lại đúng trạng thái gốc (kể cả field ẩn như `ActivatedLucaHeartList`).
4. Nếu gọi raw native: chỉ qua `table.method(token)`/`table.find`, kiểm `Executable`, bọc SEH, và thêm dòng diagnostics vào probe/panel message.
5. Nói rõ với Operator cái gì đã chạy thật, cái gì chỉ là giả thuyết; yêu cầu test + export probe khi cần xác nhận trên game thật.
6. Trả lời bắt đầu bằng `[N3ON]`, gọi "Operator", tiếng Việt, kết quả trước.
