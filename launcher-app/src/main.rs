mod core;
mod platform;
mod ui;
mod util;

use gpui::{
    App, AppContext, Bounds, QuitMode, TaskExt, TitlebarOptions, WindowBounds, WindowOptions, px,
    size,
};
use ui::Launcher;
use util::Config;

fn main() {
    let config = Config::load();
    let app = gpui_platform::application().with_quit_mode(QuitMode::LastWindowClosed);
    app.run(move |cx: &mut App| {
        let bounds = Bounds::centered(None, size(px(560.), px(560.)), cx);
        let config_for_view = config.clone();
        let opened = cx.open_window(
            WindowOptions {
                window_bounds: Some(WindowBounds::Windowed(bounds)),
                titlebar: Some(TitlebarOptions {
                    title: Some("Petit Planet Meguri".into()),
                    ..Default::default()
                }),
                is_resizable: false,
                window_min_size: Some(size(px(560.), px(560.))),
                ..Default::default()
            },
            move |_window, cx| cx.new(|_| Launcher::new(config_for_view)),
        );
        opened.detach_and_log_err(cx);
        cx.activate(true);
    });
}

