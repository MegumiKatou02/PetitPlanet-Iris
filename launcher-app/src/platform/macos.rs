//! macOS backend: a GUI around `packaging/mac/meguri-mac.command`.
//! Pressing Inject runs that exact script (bundled in the .app's Resources) with
//! /bin/bash and streams its output into the log; every check, decision and
//! message comes from the script, nothing is re-implemented here.

use crate::core::{Lang, Outcome, Progress, Snapshot, State};
use crate::util::{self, Config};
use std::io::{BufRead, BufReader};
use std::path::{Path, PathBuf};
use std::process::{Command, Stdio};
use std::sync::mpsc;

const SCRIPT_NAME: &str = "meguri-mac.command";

pub fn snapshot(_config: &Config, lang: Lang) -> Snapshot {
    let mut snapshot = Snapshot::new(util::PLATFORM_NAME);
    let script = script_path();
    snapshot.game_state = State::Ready;
    snapshot.game_detail = lang.t(
        "Bấm Inject để chạy injector (giống meguri-mac.command). Mở game bằng yaagl trước, vào trong thế giới.",
        "Press Inject to run the injector (same as meguri-mac.command). Start the game through yaagl first, get into the world.",
    );
    if let Some(path) = &script {
        snapshot.extra_lines = vec![(lang.t("Script", "Script"), path.display().to_string())];
    }
    snapshot.warning = Some(lang.t(
        "Đường macOS/yaagl chưa được kiểm chứng với game thật (Wine + DXMT).",
        "The macOS/yaagl path has not been verified with the real game (Wine + DXMT).",
    ));
    // The script itself reports a missing yaagl/wine/wineprefix/game, so the
    // button stays enabled and there is no file picker on macOS.
    snapshot.can_pick = false;
    snapshot.can_inject = script.is_some();
    snapshot
}

/// No file picker on macOS: meguri-mac.command locates the game itself.
pub fn pick_game(_lang: Lang) -> Option<PathBuf> {
    None
}

/// The bundled script: `Contents/Resources/` next to the binary's `MacOS`
/// folder, beside the binary, or the repo's `packaging/mac` during development.
fn script_path() -> Option<PathBuf> {
    let exe = std::env::current_exe().ok()?;
    let macos_dir = exe.parent()?; // .../Contents/MacOS
    let resources = macos_dir.parent()?.join("Resources").join(SCRIPT_NAME);
    if resources.is_file() {
        return Some(resources);
    }
    for candidate in [
        macos_dir.join(SCRIPT_NAME),
        PathBuf::from(concat!(env!("CARGO_MANIFEST_DIR"), "/../packaging/mac")).join(SCRIPT_NAME),
    ] {
        if candidate.is_file() {
            return Some(candidate);
        }
    }
    None
}

pub fn inject(_game: &Path, lang: Lang, report: &mut dyn FnMut(Progress)) -> Outcome {
    let Some(script) = script_path() else {
        return Outcome {
            ok: false,
            message: lang.t(
                "Không thấy meguri-mac.command đi kèm app.",
                "The bundled meguri-mac.command is missing.",
            ),
            log: Vec::new(),
        };
    };
    let dir = script.parent().map(Path::to_path_buf).unwrap_or_default();
    report(Progress::Line(format!(
        "$ /bin/bash {}",
        script.display()
    )));
    // /bin/bash so the script does not need the executable bit; stdin is closed
    // so its closing "press any key" returns immediately instead of hanging.
    let mut child = match Command::new("/bin/bash")
        .arg(&script)
        .current_dir(&dir)
        .stdin(Stdio::null())
        .stdout(Stdio::piped())
        .stderr(Stdio::piped())
        .spawn()
    {
        Ok(child) => child,
        Err(error) => {
            return Outcome {
                ok: false,
                message: format!(
                    "{}: {error}",
                    lang.t("Không chạy được script", "Could not run the script")
                ),
                log: Vec::new(),
            };
        }
    };
    // Stream stdout and stderr line by line into the log.
    let (sender, receiver) = mpsc::channel::<String>();
    let mut readers = Vec::new();
    if let Some(stdout) = child.stdout.take() {
        let sender = sender.clone();
        readers.push(std::thread::spawn(move || {
            for line in BufReader::new(stdout).lines().map_while(Result::ok) {
                let _ = sender.send(line);
            }
        }));
    }
    if let Some(stderr) = child.stderr.take() {
        let sender = sender.clone();
        readers.push(std::thread::spawn(move || {
            for line in BufReader::new(stderr).lines().map_while(Result::ok) {
                let _ = sender.send(line);
            }
        }));
    }
    drop(sender);
    for line in receiver {
        if !line.trim().is_empty() {
            report(Progress::Line(line));
        }
    }
    for reader in readers {
        let _ = reader.join();
    }
    let status = child.wait();
    let code = match status {
        Ok(status) => status.code().unwrap_or(-1),
        Err(error) => {
            return Outcome {
                ok: false,
                message: format!(
                    "{}: {error}",
                    lang.t("Script kết thúc bất thường", "The script ended abnormally")
                ),
                log: Vec::new(),
            };
        }
    };
    // The script exits with the wine/GMStart.exe status (die() = 1), so the
    // shared exit-code table applies; the script's own messages (yaagl/wine/game
    // paths, [LOI] ..., "Xong", "GMStart tra ve ma loi N") are already in the log.
    let message = match util::exit_code_text(code) {
        Some(entry) => lang.t(entry.text_vi, entry.text_en),
        None => format!("GMStart.exe -> {code}"),
    };
    Outcome { ok: code == 0, message, log: Vec::new() }
}

pub fn open_log_folder() {
    let dir = util::app_dir();
    let _ = std::fs::create_dir_all(&dir);
    let _ = Command::new("open").arg(dir).spawn();
}

/// Opens a link in the user's default browser through Launch Services.
pub fn open_url(url: &str) {
    let _ = Command::new("open").arg(url).spawn();
}
