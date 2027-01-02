//! Fallback backend for targets other than Windows and macOS (Linux, *BSD).
//! The app still starts and explains the situation instead of failing to build.

use crate::core::{Lang, Outcome, Snapshot, State};
use crate::util::{self, Config};
use std::path::PathBuf;

pub fn snapshot(_config: &Config, lang: Lang) -> Snapshot {
    let mut snapshot = Snapshot::new(util::PLATFORM_NAME);
    snapshot.game_state = State::Missing;
    snapshot.game_detail = lang.t(
        "Meguri chỉ hỗ trợ Windows và macOS. Nền tảng này chưa có injector.",
        "Meguri supports Windows and macOS only. This platform has no injector.",
    );
    snapshot
}

pub fn pick_game(_lang: Lang) -> Option<PathBuf> {
    None
}

pub fn inject(_game: &std::path::Path, lang: Lang, _report: &mut dyn FnMut(crate::core::Progress)) -> Outcome {
    Outcome {
        ok: false,
        message: lang.t(
            "Nền tảng này không được hỗ trợ.",
            "This platform is not supported.",
        ),
        log: Vec::new(),
    }
}

pub fn open_log_folder() {
    let dir = util::app_dir();
    let _ = std::fs::create_dir_all(&dir);
}

pub fn open_url(_url: &str) {}
