//! GPUI window for the Meguri launcher. All platform work happens in
//! `crate::platform`; this file only renders `Snapshot`s and forwards clicks.

use crate::core::{Lang, Outcome, Progress, Snapshot, State, ui_fonts, APP_VERSION};
use crate::platform;
use crate::util::{self, Config};
use gpui::{
    Context, FontWeight, InteractiveElement, IntoElement, ObjectFit, ParentElement,
    Render, StatefulInteractiveElement, Styled, StyledImage, Window, div, img,
    prelude::FluentBuilder, px, rgb,
};
use std::path::PathBuf;
use std::sync::mpsc;

const BG: u32 = 0x14151b;
const PANEL: u32 = 0x1d1f27;
const PANEL_ALT: u32 = 0x2a2d3a;
const LOG_BG: u32 = 0x0f1014;
const TEXT: u32 = 0xe8e9ef;
const MUTED: u32 = 0x9aa0b0;
const ACCENT: u32 = 0xc9a7ff;
const OK: u32 = 0x7ddc93;
const WARN: u32 = 0xf0c674;
const ERROR: u32 = 0xf07a7a;
const BORDER: u32 = 0x33364a;
const BRAND_ICON: &[u8] = include_bytes!("../../assets/meguri-icon1.png");

pub struct Launcher {
    lang: Lang,
    config: Config,
    snapshot: Snapshot,
    lines: Vec<String>,
    busy: bool,
    status: Option<(bool, String)>,
    choosing_language: bool,
    // Keep the mapping from the embedded icon to a temp file alive; the PNG
    // itself is written once on startup.
    icon_path: Option<PathBuf>,
}

impl Launcher {
    pub fn new(config: Config) -> Self {
        // First launch asks which language to use; afterwards the config wins.
        let choosing_language = !config.language_chosen;
        let lang = if config.language_chosen { Lang::from_str(&config.lang) } else { Lang::En };
        let snapshot = platform::snapshot(&config, lang);
        let mut launcher = Launcher {
            lang,
            config,
            snapshot,
            lines: Vec::new(),
            busy: false,
            status: None,
            choosing_language,
            icon_path: None,
        };
        launcher.icon_path = write_icon_temp();
        launcher.remember_game_path();
        launcher
    }

    fn remember_game_path(&mut self) {
        if let Some(game) = self.snapshot.game_path.clone() {
            if game.is_file() {
                let text = game.display().to_string();
                if self.config.game_path != text {
                    self.config.game_path = text;
                    self.persist();
                }
            }
        }
    }

    fn persist(&mut self) {
        self.config.lang = self.lang.as_str().to_string();
        self.config.save();
    }

    fn refresh(&mut self) {
        self.snapshot = platform::snapshot(&self.config, self.lang);
        self.remember_game_path();
    }

    fn push_line(&mut self, line: String) {
        if self.lines.len() >= 300 {
            self.lines.remove(0);
        }
        self.lines.push(line);
    }

    fn choose_lang(&mut self, lang: Lang, cx: &mut Context<Self>) {
        self.lang = lang;
        self.config.language_chosen = true;
        self.choosing_language = false;
        self.persist();
        self.refresh();
        cx.notify();
    }

    fn pick_game(&mut self, cx: &mut Context<Self>) {
        if let Some(game) = platform::pick_game(self.lang) {
            self.config.game_path = game.display().to_string();
            self.persist();
            self.push_line(format!(
                "{}: {}",
                self.lang.t("Đã chọn game", "Game selected"),
                game.display()
            ));
            self.refresh();
            cx.notify();
        }
    }

    fn inject(&mut self, cx: &mut Context<Self>) {
        if self.busy {
            return;
        }
        // Only the Windows backend needs a PetitPlanet.exe path; the macOS
        // backend runs meguri-mac.command, which locates the game itself.
        let game = match self.snapshot.game_path.clone() {
            Some(game) => game,
            None if !self.snapshot.can_pick => std::path::PathBuf::new(),
            None => {
                self.status = Some((
                    false,
                    self.lang
                        .t(
                            "Chưa có đường dẫn PetitPlanet.exe. Chọn file trước.",
                            "No PetitPlanet.exe path yet. Choose the file first.",
                        ),
                ));
                cx.notify();
                return;
            }
        };
        self.busy = true;
        self.status = None;
        self.refresh();
        self.push_line(format!(
            "── {} ──",
            self.lang.t("Bắt đầu inject", "Inject started")
        ));
        let lang = self.lang;
        let (sender, receiver) = mpsc::channel::<Progress>();
        std::thread::spawn(move || {
            let outcome = platform::inject(&game, lang, &mut |progress| {
                let _ = sender.send(progress);
            });
            let _ = sender.send(Progress::Done(outcome));
        });
        // Drain the worker's messages on the UI thread a few times a second.
        cx.spawn(async move |this, cx| {
            loop {
                while let Ok(progress) = receiver.try_recv() {
                    match progress {
                        Progress::Line(line) => {
                            let _ = this.update(cx, |launcher, cx| {
                                launcher.push_line(line);
                                cx.notify();
                            });
                        }
                        Progress::Done(outcome) => {
                            let _ = this.update(cx, |launcher, cx| {
                                launcher.finish(outcome);
                                cx.notify();
                            });
                            return;
                        }
                    }
                }
                cx.background_executor().timer(std::time::Duration::from_millis(100)).await;
                if this.update(cx, |launcher, _| !launcher.busy).unwrap_or(true) {
                    return;
                }
            }
        })
        .detach();
        cx.notify();
    }

    fn finish(&mut self, outcome: Outcome) {
        for line in &outcome.log {
            self.push_line(line.clone());
        }
        self.push_line(outcome.message.clone());
        self.status = Some((outcome.ok, outcome.message));
        self.busy = false;
        self.refresh();
    }

    fn open_log_folder(&mut self) {
        platform::open_log_folder();
        self.push_line(format!(
            "{}: {}",
            self.lang.t("Thư mục log", "Log folder"),
            util::app_dir().display()
        ));
    }

    fn button(
        &self,
        id: &'static str,
        label: String,
        primary: bool,
        enabled: bool,
        cx: &mut Context<Self>,
        on_click: impl Fn(&mut Self, &mut Context<Self>) + 'static + Clone,
    ) -> impl IntoElement {
        let (bg, fg) = if !enabled {
            (PANEL_ALT, MUTED)
        } else if primary {
            (ACCENT, BG)
        } else {
            (PANEL_ALT, TEXT)
        };
        let click_cb = on_click.clone();
        let handler = cx.listener(
            move |this: &mut Self, _: &gpui::ClickEvent, _: &mut Window, cx| click_cb(this, cx),
        );
        div()
            .id(id)
            .px(px(14.))
            .py(px(8.))
            .rounded(px(8.))
            .bg(rgb(bg))
            .text_color(rgb(fg))
            .text_sm()
            .font_weight(FontWeight::SEMIBOLD)
            .when(enabled, |element| element.cursor_pointer().on_click(handler))
            .when(!enabled, |element| element.opacity(0.55))
            .child(label)
    }

    fn header(&self, cx: &mut Context<Self>) -> impl IntoElement {
        let icon = self.icon_path.clone().map(|path| {
            img(path)
                .w(px(54.))
                .h(px(36.))
                .object_fit(ObjectFit::Contain)
        });
        let toggle_label = match self.lang {
            Lang::Vi => "EN",
            Lang::En => "VI",
        };
        let toggle_handler = cx.listener(|this: &mut Self, _: &gpui::ClickEvent, _: &mut Window, cx| {
            this.choosing_language = true;
            cx.notify();
        });
        let toggle = div()
            .id("lang")
            .px(px(10.))
            .py(px(5.))
            .rounded(px(6.))
            .bg(rgb(PANEL_ALT))
            .text_xs()
            .font_weight(FontWeight::SEMIBOLD)
            .text_color(rgb(ACCENT))
            .cursor_pointer()
            .on_click(toggle_handler)
            .child(toggle_label);
        div()
            .flex()
            .flex_row()
            .items_center()
            .gap(px(12.))
            .when(icon.is_some(), |row| row.child(icon.unwrap()))
            .child(
                div()
                    .flex()
                    .flex_col()
                    .child(
                        div()
                            .text_2xl()
                            .font_weight(FontWeight::BOLD)
                            .text_color(rgb(TEXT))
                            .child("Meguri"),
                    )
                    .child(
                        div()
                            .text_xs()
                            .text_color(rgb(MUTED))
                            .child(format!(
                                "Petit Planet · v{APP_VERSION} · {}",
                                self.snapshot.platform
                            )),
                    ),
            )
            .child(div().flex_1())
            .child(toggle)
    }

    fn status_block(&self) -> impl IntoElement {
        let (dot, text_color) = match self.snapshot.game_state {
            State::GameRunning => (OK, TEXT),
            State::Ready => (WARN, TEXT),
            State::Missing => (ERROR, TEXT),
        };
        let mut block = div()
            .flex()
            .flex_col()
            .gap(px(3.))
            .p(px(12.))
            .rounded(px(10.))
            .bg(rgb(PANEL))
            .border_1()
            .border_color(rgb(BORDER))
            .child(
                div()
                    .flex()
                    .flex_row()
                    .items_start()
                    .gap(px(8.))
                    .child(
                        div()
                            .mt(px(4.))
                            .w(px(8.))
                            .h(px(8.))
                            .flex_none()
                            .rounded(px(4.))
                            .bg(rgb(dot)),
                    )
                    .child(
                        div()
                            .flex_1()
                            .min_w(px(0.))
                            .text_sm()
                            .text_color(rgb(text_color))
                            .line_clamp(3)
                            .child(self.snapshot.game_detail.clone()),
                    ),
            );
        if let Some(game) = &self.snapshot.game_path {
            block = block.child(
                self.kv(
                    &self.lang.t("Đường dẫn", "Path"),
                    &game.display().to_string(),
                ),
            );
        }
        for (label, value) in &self.snapshot.extra_lines {
            block = block.child(self.kv(label, value));
        }
        if let Some(warning) = &self.snapshot.warning {
            block = block.child(
                div()
                    .text_xs()
                    .text_color(rgb(WARN))
                    .child(warning.clone()),
            );
        }
        block
    }

    fn kv(&self, label: &str, value: &str) -> impl IntoElement {
        div()
            .flex()
            .flex_row()
            .gap(px(12.))
            .py(px(1.))
            .child(
                div()
                    .w(px(84.))
                    .flex_none()
                    .text_xs()
                    .text_color(rgb(MUTED))
                    .child(label.to_string()),
            )
            .child(
                div()
                    .flex_1()
                    .text_xs()
                    .text_color(rgb(TEXT))
                    .truncate()
                    .child(value.to_string()),
            )
    }

    fn log_view(&self) -> impl IntoElement {
        let placeholder = self.lang.t("Log hiển thị ở đây.", "Log appears here.");
        div()
            .id("log")
            .flex()
            .flex_col()
            .flex_1()
            .min_h(px(0.))
            .p(px(10.))
            .rounded(px(10.))
            .bg(rgb(LOG_BG))
            .border_1()
            .border_color(rgb(BORDER))
            .overflow_y_scroll()
            .child(if self.lines.is_empty() {
                div().text_xs().text_color(rgb(MUTED)).child(placeholder)
            } else {
                div().flex().flex_col().gap(px(1.)).children(
                    self.lines
                        .iter()
                        .map(|line| div().text_xs().text_color(rgb(TEXT)).child(line.clone())),
                )
            })
    }
}

impl Launcher {
    /// First-run language choice shown instead of the main panel.
    fn chooser(&self, cx: &mut Context<Self>) -> impl IntoElement {
        let card = div()
            .flex()
            .flex_col()
            .items_center()
            .gap(px(10.))
            .p(px(24.))
            .rounded(px(14.))
            .bg(rgb(PANEL))
            .border_1()
            .border_color(rgb(BORDER))
            .child(div().text_xl().font_weight(FontWeight::BOLD).child("Meguri"))
            .child(
                div()
                    .text_sm()
                    .text_color(rgb(MUTED))
                    .child(format!("Petit Planet · v{APP_VERSION}")),
            )
            .child(
                div()
                    .mt(px(8.))
                    .text_sm()
                    .text_color(rgb(TEXT))
                    .child("Chọn ngôn ngữ  /  Choose your language"),
            )
            .child(
                div()
                    .flex()
                    .flex_row()
                    .gap(px(10.))
                    .child(
                        div()
                            .id("lang-vi")
                            .px(px(22.))
                            .py(px(10.))
                            .rounded(px(8.))
                            .bg(rgb(ACCENT))
                            .text_color(rgb(BG))
                            .text_sm()
                            .font_weight(FontWeight::SEMIBOLD)
                            .id("vi-btn")
                            .cursor_pointer()
                            .on_click(cx.listener(|this: &mut Self, _: &gpui::ClickEvent, _: &mut Window, cx| {
                                this.choose_lang(Lang::Vi, cx);
                            }))
                            .child("Tiếng Việt"),
                    )
                    .child(
                        div()
                            .id("lang-en")
                            .px(px(22.))
                            .py(px(10.))
                            .rounded(px(8.))
                            .bg(rgb(ACCENT))
                            .text_color(rgb(BG))
                            .text_sm()
                            .font_weight(FontWeight::SEMIBOLD)
                            .id("en-btn")
                            .cursor_pointer()
                            .on_click(cx.listener(|this: &mut Self, _: &gpui::ClickEvent, _: &mut Window, cx| {
                                this.choose_lang(Lang::En, cx);
                            }))
                            .child("English"),
                    ),
            )
            .child(
                div()
                    .text_xs()
                    .text_color(rgb(MUTED))
                    .child("Bạn có thể đổi lại sau bằng nút VI / EN ở góc trên phải."),
            );
        div()
            .flex()
            .flex_col()
            .size_full()
            .bg(rgb(BG))
            .text_color(rgb(TEXT))
            .font_family(ui_fonts().join(", "))
            .justify_center()
            .items_center()
            .child(card)
    }

}

impl Render for Launcher {
    fn render(&mut self, _window: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        div()
            .relative()
            .size_full()
            .bg(rgb(BG))
            .text_color(rgb(TEXT))
            .font_family(ui_fonts().join(", "))
            .when(self.choosing_language, |root| root.child(self.chooser(cx)))
            .when(!self.choosing_language, |root| root.child(self.panel(cx)))
    }
}

impl Launcher {
    fn panel(&self, cx: &mut Context<Self>) -> impl IntoElement {
        let busy = self.busy;
        let can_pick = self.snapshot.can_pick && !busy;
        let can_inject = self.snapshot.can_inject && !busy;

        let pick = self.button(
            "pick",
            self.lang.t("Chọn PetitPlanet.exe…", "Choose PetitPlanet.exe…"),
            false,
            can_pick,
            cx,
            |this, cx| this.pick_game(cx),
        );

        let inject_label = if busy {
            self.lang.t("Đang inject…", "Injecting…")
        } else {
            self.lang.t("Inject vào game", "Inject into game")
        };
        let inject = self.button(
            "inject",
            inject_label,
            true,
            can_inject,
            cx,
            |this, cx| this.inject(cx),
        );
        let log_button = self.button(
            "log",
            self.lang.t("Mở thư mục log", "Open log folder"),
            false,
            true,
            cx,
            |this, _| this.open_log_folder(),
        );

        let status_line = self.status.as_ref().map(|(ok, text)| {
            div()
                .text_xs()
                .text_color(rgb(if *ok { OK } else { ERROR }))
                .child(text.clone())
        });

        div()
            .flex()
            .flex_col()
            .size_full()
            .bg(rgb(BG))
            .text_color(rgb(TEXT))
            .font_family(ui_fonts().join(", " ))
            .p(px(18.))
            .gap(px(12.))
            .child(self.header(cx))
            .child(self.status_block())
            .child(
                div()
                    .flex()
                    .flex_row()
                    .gap(px(8.))
                    .child(inject)
                    .when(self.snapshot.can_pick, |row| row.child(pick))
                    .child(log_button),
            )
            .when_some(status_line, |root, line| root.child(line))
            .child(self.log_view())
            .on_mouse_down(
                gpui::MouseButton::Left,
                cx.listener(|this, _: &gpui::MouseDownEvent, _: &mut Window, cx| {
                    // Any click refreshes the detected game state.
                    this.refresh();
                    cx.notify();
                }),
            )
    }
}

fn write_icon_temp() -> Option<PathBuf> {
    let dir = std::env::temp_dir().join("meguri-launcher");
    std::fs::create_dir_all(&dir).ok()?;
    let path = dir.join("icon.png");
    if std::fs::read(&path).map(|bytes| bytes == BRAND_ICON).unwrap_or(false) {
        return Some(path);
    }
    std::fs::write(&path, BRAND_ICON).ok()?;
    Some(path)
}
