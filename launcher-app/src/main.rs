// Release builds are a GUI app: without this attribute Windows links the binary
// as CONSOLE (PE subsystem 3), so double-clicking Meguri.exe leaves a console
// window behind the launcher. `cfg_attr` keeps debug builds on the console so
// `cargo run` and `println!` still work while developing.
#![cfg_attr(not(debug_assertions), windows_subsystem = "windows")]

mod components;
mod core;
mod platform;
mod theme;
mod ui;
mod util;

use gpui::{
    App, AppContext, Bounds, KeyBinding, QuitMode, TaskExt, TitlebarOptions, WindowBounds,
    WindowOptions, actions, size,
};
use theme::window as window_tokens;
use ui::Launcher;
use util::Config;

actions!(meguri, [Tab, TabPrev]);

fn main() {
    let config = Config::load();
    let app = gpui_platform::application().with_quit_mode(QuitMode::LastWindowClosed);
    app.run(move |cx: &mut App| {
        // GPUI has no built-in keyboard focus traversal; Tab / Shift-Tab are
        // routed to the root view, which calls `focus_next` / `focus_prev`.
        cx.bind_keys([
            KeyBinding::new("tab", Tab, None),
            KeyBinding::new("shift-tab", TabPrev, None),
        ]);
        let bounds = Bounds::centered(
            None,
            size(window_tokens::WIDTH, window_tokens::HEIGHT),
            cx,
        );
        let config_for_view = config.clone();
        let opened = cx.open_window(
            WindowOptions {
                window_bounds: Some(WindowBounds::Windowed(bounds)),
                // The window draws its own title bar (see `components::TitleBar`):
                // the system chrome is hidden and the app owns dragging, so the
                // bar behaves like a native one but in the product's own style.
                titlebar: Some(TitlebarOptions {
                    title: Some("Petit Planet Meguri".into()),
                    appears_transparent: true,
                    traffic_light_position: Some(gpui::point(
                        gpui::px(theme::titlebar::TRAFFIC_LIGHT_X),
                        gpui::px(theme::titlebar::TRAFFIC_LIGHT_Y),
                    )),
                }),
                app_owns_titlebar_drag: true,
                // The height follows the content (`fit_to_content`), so the
                // user never resizes the window themselves: no thick frame on
                // Windows, no resize handle on macOS. Programmatic resizes from
                // `Window::resize` still work.
                is_resizable: false,
                window_min_size: Some(size(
                    window_tokens::MIN_WIDTH,
                    window_tokens::MIN_HEIGHT,
                )),
                ..Default::default()
            },
            move |_window, cx| cx.new(|cx| Launcher::new(config_for_view, cx)),
        );
        opened.detach_and_log_err(cx);
        cx.activate(true);
    });
}

