//! Platform dispatch: exactly one backend is compiled per target.

#[cfg(target_os = "windows")]
mod windows;
#[cfg(target_os = "windows")]
pub use windows::{inject, open_log_folder, open_url, pick_game, snapshot};

#[cfg(target_os = "macos")]
mod macos;
#[cfg(target_os = "macos")]
pub use macos::{inject, open_log_folder, open_url, pick_game, snapshot};

#[cfg(not(any(target_os = "windows", target_os = "macos")))]
mod unsupported;
#[cfg(not(any(target_os = "windows", target_os = "macos")))]
pub use unsupported::{inject, open_log_folder, open_url, pick_game, snapshot};
