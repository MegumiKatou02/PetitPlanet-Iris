//! Shared types, configuration and log state for the Meguri launcher app.
//! No UI or platform code lives here so both backends stay easy to test.

use std::path::PathBuf;

/// Release version shown in the UI. `build.rs` sets it from `MEGURI_APP_VERSION`
/// (passed by `build.ps1` / `package.ps1`: `1.4.0`, `ttxm1.4.0`, ...); building the
/// crate by hand without the variable falls back to the crate's own version.
pub const APP_VERSION: &str = env!("MEGURI_APP_VERSION");
#[cfg_attr(not(target_os = "windows"), allow(dead_code))]
pub const GAME_EXE: &str = "PetitPlanet.exe";

#[derive(Clone, Copy, PartialEq, Eq, Debug)]
pub enum Lang {
    Vi,
    En,
}

impl Lang {
    /// Picks a text for the current language. Takes both `&'static str` and
    /// `String` (the Windows backend builds messages with interpolated paths).
    pub fn t(&self, vi: impl Into<String>, en: impl Into<String>) -> String {
        match self {
            Lang::Vi => vi.into(),
            Lang::En => en.into(),
        }
    }

    pub fn as_str(&self) -> &'static str {
        match self {
            Lang::Vi => "vi",
            Lang::En => "en",
        }
    }

    pub fn from_str(value: &str) -> Lang {
        match value {
            "en" => Lang::En,
            _ => Lang::Vi,
        }
    }
}

/// User-facing state of the game / injection environment.
#[derive(Clone, Copy, PartialEq, Eq, Debug)]
pub enum State {
    Ready,
    /// Only the Windows backend detects a running game up front; the macOS
    /// script checks it itself.
    #[cfg_attr(not(target_os = "windows"), allow(dead_code))]
    GameRunning,
    Missing,
}

/// Everything the window shows. Kept separate from the entity so the platform
/// backends can build it without knowing about GPUI.
#[derive(Clone, Debug)]
pub struct Snapshot {
    pub platform: &'static str,
    pub game_state: State,
    pub game_detail: String,
    pub extra_lines: Vec<(String, String)>,
    pub game_path: Option<PathBuf>,
    pub can_pick: bool,
    pub can_inject: bool,
    pub warning: Option<String>,
}

impl Snapshot {
    pub fn new(platform: &'static str) -> Self {
        Snapshot {
            platform,
            game_state: State::Missing,
            game_detail: String::new(),
            extra_lines: Vec::new(),
            game_path: None,
            can_pick: false,
            can_inject: false,
            warning: None,
        }
    }
}

/// Result of one inject attempt, mapped onto the exit codes of GMStart.exe.
#[derive(Clone, Debug)]
pub struct Outcome {
    pub ok: bool,
    pub message: String,
    pub log: Vec<String>,
}

/// What the background inject task reports back to the UI.
#[derive(Clone, Debug)]
pub enum Progress {
    Line(String),
    Done(Outcome),
}

/// Font search list (macOS/Linux names come from `menu_ui.hpp` `LoadFonts`).
pub fn ui_fonts() -> &'static [&'static str] {
    &[
        "Microsoft YaHei UI",
        "Microsoft YaHei",
        "Yu Gothic UI",
        "Segoe UI",
        "Arial Unicode MS",
        "Arial",
        "PingFang SC",
        "PingFang TC",
        "Hiragino Sans GB",
        "Heiti SC",
        "Tahoma",
        "Verdana",
    ]
}
