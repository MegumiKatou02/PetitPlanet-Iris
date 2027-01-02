//! Windows backend: embeds GMStart.exe, finds PetitPlanet.exe and runs the
//! injector elevated so the existing, tested launcher logic stays untouched.

use crate::core::{GAME_EXE, Lang, Outcome, Progress, Snapshot, State};
use crate::util::{self, Config};
use std::path::{Path, PathBuf};
use windows_sys::Win32::Foundation::{CloseHandle, ERROR_CANCELLED, FALSE, INVALID_HANDLE_VALUE};
use windows_sys::Win32::System::Diagnostics::ToolHelp::{
    CreateToolhelp32Snapshot, PROCESSENTRY32W, Process32FirstW, Process32NextW, TH32CS_SNAPPROCESS,
};
use windows_sys::Win32::System::Threading::{
    GetExitCodeProcess, OpenProcess, PROCESS_QUERY_LIMITED_INFORMATION,
    QueryFullProcessImageNameW, WaitForSingleObject,
};
use windows_sys::Win32::UI::Shell::{
    SEE_MASK_NOCLOSEPROCESS, SHELLEXECUTEINFOW, ShellExecuteExW, ShellExecuteW,
};
use windows_sys::Win32::UI::WindowsAndMessaging::SW_SHOWNORMAL;

/// GMStart.exe is copied here by build.ps1 / package.ps1 and embedded so the
/// app ships as a single file, like the old zip.
const EMBEDDED_GMSTART: &[u8] =
    include_bytes!(concat!(env!("CARGO_MANIFEST_DIR"), "/resources/GMStart.exe"));

pub struct Found {
    pub game: Option<PathBuf>,
    pub running: bool,
}

pub fn detect(config: &Config) -> Found {
    let running = running_game_path();
    // Same preference order as GMStart.exe: a running game first, then the saved
    // path, then the usual HoYoPlay install folders (what the user would pick in
    // GMStart's dialog).
    let game = running
        .clone()
        .or_else(|| {
            let saved = PathBuf::from(&config.game_path);
            saved.is_file().then_some(saved)
        })
        .or_else(|| default_game_candidates().into_iter().next());
    Found { game, running: running.is_some() }
}

pub fn snapshot(config: &Config, lang: Lang) -> Snapshot {
    let found = detect(config);
    let mut snapshot = Snapshot::new(util::PLATFORM_NAME);
    snapshot.game_path = found.game.clone();
    snapshot.game_state = if found.running {
        State::GameRunning
    } else if found.game.is_some() {
        State::Ready
    } else {
        State::Missing
    };
    snapshot.game_detail = if found.running {
        lang.t(
            "Game đang chạy — bấm Inject để attach (không mở game lần nữa).",
            "Game is running — press Inject to attach (the game is not relaunched).",
        )
    } else if let Some(game) = &found.game {
        format!(
            "{} ({})",
            lang.t("Game chưa chạy — Inject sẽ mở game rồi inject", "Game not running — Inject launches it and injects"),
            game.file_name().map(|n| n.to_string_lossy()).unwrap_or_default()
        )
    } else {
        lang.t(
            "Không tìm thấy PetitPlanet.exe. Bấm \"Chọn PetitPlanet.exe…\".",
            "PetitPlanet.exe not found. Press \"Choose PetitPlanet.exe…\".",
        )
    };
    snapshot.can_pick = true;
    snapshot.can_inject = found.running || found.game.is_some();
    snapshot
}

/// Lets the user pick PetitPlanet.exe through the native file dialog.
pub fn pick_game(lang: Lang) -> Option<PathBuf> {
    let dialog = rfd::FileDialog::new()
        .set_title(lang.t("Chọn PetitPlanet.exe", "Select PetitPlanet.exe"))
        .add_filter("PetitPlanet.exe", &["exe"]);
    let mut dialog = dialog;
    let start = detect(&Config::default())
        .game
        .and_then(|p| p.parent().map(Path::to_path_buf))
        .or_else(|| default_game_candidates().first().and_then(|p| p.parent().map(Path::to_path_buf)));
    if let Some(dir) = start {
        dialog = dialog.set_directory(dir);
    }
    dialog.pick_file().filter(|path| util::is_game_exe(path))
}

/// Usual HoYoPlay / standalone install locations, offered before a dialog.
pub fn default_game_candidates() -> Vec<PathBuf> {
    let mut found = Vec::new();
    for drive in ["C", "D", "E", "F"] {
        for relative in [
            "HoYoPlay/games/Petit Planet Game",
            "Program Files/HoYoPlay/games/Petit Planet Game",
            "Program Files (x86)/HoYoPlay/games/Petit Planet Game",
        ] {
            let candidate = PathBuf::from(format!("{drive}:/")).join(relative).join(GAME_EXE);
            if candidate.is_file() {
                found.push(candidate);
            }
        }
    }
    found
}

/// Finds a running PetitPlanet.exe and returns its image path (mirrors
/// `FindProcesses` + `QueryImagePath` in src/launcher.cpp).
fn running_game_path() -> Option<PathBuf> {
    unsafe {
        let snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if snapshot == INVALID_HANDLE_VALUE {
            return None;
        }
        let mut entry: PROCESSENTRY32W = std::mem::zeroed();
        entry.dwSize = std::mem::size_of::<PROCESSENTRY32W>() as u32;
        let mut result = None;
        let mut ok = Process32FirstW(snapshot, &mut entry) != 0;
        while ok {
            // szExeFile is a fixed NUL-padded buffer, so compare only up to the
            // first NUL, case-insensitively (same as _wcsicmp in launcher.cpp).
            let end = entry
                .szExeFile
                .iter()
                .position(|&c| c == 0)
                .unwrap_or(entry.szExeFile.len());
            let exe = String::from_utf16_lossy(&entry.szExeFile[..end]);
            if exe.eq_ignore_ascii_case(GAME_EXE) {
                if let Some(path) = image_path(entry.th32ProcessID) {
                    result = Some(path);
                    break;
                }
            }
            ok = Process32NextW(snapshot, &mut entry) != 0;
        }
        CloseHandle(snapshot);
        result
    }
}

unsafe fn image_path(pid: u32) -> Option<PathBuf> {
    unsafe {
        let process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if process.is_null() {
            return None;
        }
        let mut buffer = [0u16; 32768];
        let mut size = buffer.len() as u32;
        let ok = QueryFullProcessImageNameW(process, 0, buffer.as_mut_ptr(), &mut size) != 0;
        CloseHandle(process);
        if !ok || size == 0 {
            return None;
        }
        Some(PathBuf::from(String::from_utf16_lossy(&buffer[..size as usize])))
    }
}

/// Extracts GMStart.exe to `%LOCALAPPDATA%\PetitPlanetGM\GMStart.exe`.
fn extract_gmstart() -> Result<PathBuf, String> {
    let dir = util::app_dir();
    std::fs::create_dir_all(&dir).map_err(|e| e.to_string())?;
    let target = dir.join("GMStart.exe");
    if std::fs::read(&target).map(|bytes| bytes == EMBEDDED_GMSTART).unwrap_or(false) {
        return Ok(target);
    }
    let temporary = dir.join(format!("GMStart.{}.tmp", std::process::id()));
    std::fs::write(&temporary, EMBEDDED_GMSTART).map_err(|e| e.to_string())?;
    match std::fs::rename(&temporary, &target) {
        Ok(()) => Ok(target),
        Err(_) => {
            // Target locked (GMStart.exe still running): use a unique copy instead.
            let unique = dir.join(format!("GMStart-{}.exe", std::process::id()));
            std::fs::rename(&temporary, &unique).map_err(|e| e.to_string())?;
            Ok(unique)
        }
    }
}

/// Runs GMStart.exe via the `runas` verb and waits for its exit code.
pub fn inject(game: &Path, lang: Lang, report: &mut dyn FnMut(Progress)) -> Outcome {
    let mut log = vec![format!(
        "{}: {}",
        &lang.t("Game", "Game"),
        game.display()
    )];
    if !game.is_file() {
        return Outcome {
            ok: false,
            message: lang
                .t(
                    "Không thấy PetitPlanet.exe ở đường dẫn này. Chọn lại file.",
                    "PetitPlanet.exe is not at this path. Pick it again.",
                ),
            log,
        };
    }
    let exe = match extract_gmstart() {
        Ok(path) => path,
        Err(error) => {
            return Outcome {
                ok: false,
                message: format!(
                    "{}: {error}",
                    &lang.t("Không ghi được GMStart.exe", "Could not write GMStart.exe")
                ),
                log,
            };
        }
    };
    log.push(format!(
        "{}: {}",
        &lang.t("Injector", "Injector"),
        exe.display()
    ));
    report(Progress::Line(
        lang.t("Đang chờ hộp thoại UAC…", "Waiting for the UAC prompt…"),
    ));
    match run_elevated(&exe, game) {
        Ok(code) => {
            let message = match util::exit_code_text(code) {
                Some(entry) => {
                    let base = lang.t(entry.text_vi, entry.text_en);
                    if code == 0 {
                        base.to_string()
                    } else {
                        format!("{base} ({} {code})", lang.t("mã lỗi", "exit code"))
                    }
                }
                None => format!(
                    "{} ({code})",
                    lang.t("GMStart trả về mã không xác định.", "GMStart returned an unknown code.")
                ),
            };
            if code != 0 {
                log.push(format!(
                    "{}: {}",
                    &lang.t("Xem log", "See log"),
                    util::game_log_path().display()
                ));
            }
            Outcome { ok: code == 0, message, log }
        }
        Err((code, detail)) => {
            let message = if code == ERROR_CANCELLED as i64 {
                lang.t(
                    "Bạn đã huỷ hộp thoại UAC, nên chưa inject gì cả.",
                    "The UAC prompt was cancelled, so nothing was injected.",
                )
            } else {
                format!(
                    "{}: {detail}",
                    lang.t("Không chạy được GMStart.exe", "Could not start GMStart.exe")
                )
            };
            log.push(detail);
            Outcome { ok: false, message, log }
        }
    }
}

fn to_wide(value: &str) -> Vec<u16> {
    value.encode_utf16().chain(std::iter::once(0)).collect()
}

fn run_elevated(exe: &Path, game: &Path) -> Result<i32, (i64, String)> {
    let file = to_wide(&exe.to_string_lossy());
    let parameters = to_wide(&format!("\"{}\"", game.display()));
    let verb = to_wide("runas");
    let directory = to_wide(&exe.parent().map(|p| p.display().to_string()).unwrap_or_default());
    let mut info: SHELLEXECUTEINFOW = unsafe { std::mem::zeroed() };
    info.cbSize = std::mem::size_of::<SHELLEXECUTEINFOW>() as u32;
    info.fMask = SEE_MASK_NOCLOSEPROCESS;
    info.lpVerb = verb.as_ptr();
    info.lpFile = file.as_ptr();
    info.lpParameters = parameters.as_ptr();
    info.lpDirectory = directory.as_ptr();
    info.nShow = SW_SHOWNORMAL as i32;
    unsafe {
        if ShellExecuteExW(&mut info) == 0 {
            let error = std::io::Error::last_os_error();
            let code = error.raw_os_error().unwrap_or(0) as i64;
            return Err((code, error.to_string()));
        }
        if info.hProcess.is_null() {
            return Ok(0);
        }
        WaitForSingleObject(info.hProcess, u32::MAX);
        let mut code = 0u32;
        GetExitCodeProcess(info.hProcess, &mut code);
        CloseHandle(info.hProcess);
        Ok(code as i32)
    }
}

/// Opens the folder that holds GMTool.log / menu-settings.ini.
pub fn open_log_folder() {
    let dir = util::app_dir();
    let _ = std::fs::create_dir_all(&dir);
    let _ = std::process::Command::new("explorer").arg(dir).spawn();
}

/// Opens a link in the user's default browser. `ShellExecuteW` is the shell's
/// own "open" verb, so it honours whatever browser is registered instead of
/// spawning an exe (and it takes UTF-16, so no console encoding games).
pub fn open_url(url: &str) {
    let url = to_wide(url);
    let operation = to_wide("open");
    unsafe {
        ShellExecuteW(
            std::ptr::null_mut(),
            operation.as_ptr(),
            url.as_ptr(),
            std::ptr::null(),
            std::ptr::null(),
            SW_SHOWNORMAL,
        );
    }
}
