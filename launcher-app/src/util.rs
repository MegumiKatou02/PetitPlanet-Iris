//! Small helpers shared by the platform backends: config file, log helpers.

use crate::core::GAME_EXE;
use serde::{Deserialize, Serialize};
use std::path::{Path, PathBuf};

#[cfg(target_os = "windows")]
pub const PLATFORM_NAME: &str = "Windows";
#[cfg(target_os = "macos")]
pub const PLATFORM_NAME: &str = "macOS (yaagl)";
#[cfg(not(any(target_os = "windows", target_os = "macos")))]
pub const PLATFORM_NAME: &str = "Unsupported";

/// The launcher app has no crate directory baked in at runtime, so it always
/// resolves the config next to the user's application data.
#[derive(Clone, Default, Serialize, Deserialize)]
pub struct Config {
    #[serde(default)]
    pub lang: String,
    #[serde(default)]
    pub game_path: String,
    /// "ready" once the user picked the window language explicitly.
    #[serde(default)]
    pub language_chosen: bool,
}

impl Config {
    pub fn load() -> Config {
        let path = config_path();
        std::fs::read_to_string(&path)
            .ok()
            .and_then(|text| serde_json::from_str(&text).ok())
            .unwrap_or_default()
    }

    pub fn save(&self) {
        let path = config_path();
        if let Some(parent) = path.parent() {
            let _ = std::fs::create_dir_all(parent);
        }
        if let Ok(text) = serde_json::to_string_pretty(self) {
            let _ = std::fs::write(path, text);
        }
    }
}

fn config_path() -> PathBuf {
    app_dir().join("launcher-config.json")
}

/// `%LOCALAPPDATA%\PetitPlanetGM` on Windows, `~/Library/Application Support/Meguri`
/// on macOS. Both mirror where the DLL keeps `menu-settings.ini` / `GMTool.log`.
pub fn app_dir() -> PathBuf {
    #[cfg(target_os = "windows")]
    {
        if let Some(local) = std::env::var_os("LOCALAPPDATA") {
            return PathBuf::from(local).join("PetitPlanetGM");
        }
    }
    let home = std::env::var_os("HOME")
        .or_else(|| std::env::var_os("USERPROFILE"))
        .map(PathBuf::from)
        .unwrap_or_else(|| PathBuf::from("."));
    #[cfg(target_os = "macos")]
    {
        return home.join("Library/Application Support/PetitPlanetGM");
    }
    #[cfg(not(target_os = "macos"))]
    home.join("PetitPlanetGM")
}

/// The DLL log written by GMStart.exe / PetitPlanetGM.dll (Windows UI hint only).
#[cfg_attr(not(target_os = "windows"), allow(dead_code))]
pub fn game_log_path() -> PathBuf {
    app_dir().join("GMTool.log")
}

/// Checks a candidate game path without requiring the file to exist yet (Windows only).
#[cfg_attr(not(target_os = "windows"), allow(dead_code))]
pub fn is_game_exe(path: &Path) -> bool {
    path.file_name()
        .and_then(|name| name.to_str())
        .map(|name| name.eq_ignore_ascii_case(GAME_EXE))
        .unwrap_or(false)
}

/// Vietnamese-friendly description of one `inject` outcome code from launcher.cpp.
pub struct ExitCodeText {
    pub code: i32,
    pub text_vi: &'static str,
    pub text_en: &'static str,
}

pub const EXIT_CODES: &[ExitCodeText] = &[
    ExitCodeText {
        code: 0,
        text_vi: "Đã inject. Bấm Insert trong game để hiện / ẩn panel Meguri.",
        text_en: "Injected. Press Insert in the game to toggle the Meguri panel.",
    },
    ExitCodeText {
        code: 1,
        text_vi: "Không tìm được game hoặc bạn đã huỷ hộp thoại chọn PetitPlanet.exe.",
        text_en: "No game found, or the PetitPlanet.exe picker was cancelled.",
    },
    ExitCodeText {
        code: 2,
        text_vi: "Không khởi động được game. Kiểm tra đường dẫn PetitPlanet.exe.",
        text_en: "Could not launch the game. Check the PetitPlanet.exe path.",
    },
    ExitCodeText {
        code: 3,
        text_vi: "Inject thất bại hoặc DLL không load. Xem GMTool.log.",
        text_en: "Injection or DLL load failed. See GMTool.log.",
    },
];

pub fn exit_code_text(code: i32) -> Option<&'static ExitCodeText> {
    EXIT_CODES.iter().find(|entry| entry.code == code)
}
