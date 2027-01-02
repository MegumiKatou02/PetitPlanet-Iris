//! GPUI window for the Meguri launcher. All platform work happens in
//! `crate::platform`; this file renders `Snapshot`s and forwards clicks.
//!
//! Layout, top to bottom:
//!   titlebar  app-drawn bar: mark + name + version line, download + rescan +
//!             VI/EN tail, Windows caption buttons
//!   content   status panel, actions, outcome line, collapsible log
//!
//! The log is collapsed to a single summary row by default and only renders
//! its lines when opened, so the window stays quiet until something happens.
//! The window height follows the content (see `fit_to_content`): collapsing
//! the log shrinks the whole window, opening it grows it back.
//!
//! A successful inject closes the app after a short beat (`CLOSE_AFTER_INJECT`):
//! once the injector is done the launcher has nothing left to do.

use crate::components::{
    BarButton, Button, Glyph, Icon, Label, StatusDot, TitleBar, Tone, enter, hairline, key_value,
    panel, with_root_font,
};
use crate::core::{APP_VERSION, Lang, Outcome, Progress, Snapshot, State};
use crate::platform;
use crate::theme::{accent, motion, surface, text, type_scale};
use crate::util::{self, Config};
use crate::{Tab, TabPrev};
use gpui::{
    Animation, AnimationExt as _, Bounds, ClickEvent, Context, ElementId, FocusHandle,
    InteractiveElement, IntoElement, MouseButton, ObjectFit, ParentElement, Pixels, Render, Role,
    ScrollHandle, SharedString, StatefulInteractiveElement, Styled, StyledImage, Transformation,
    Window, div, ease_in_out, img, percentage, prelude::FluentBuilder, px, relative, size,
};
use std::path::PathBuf;
use std::sync::mpsc;
use std::time::Duration;

/// Brand mark embedded in the binary and written to a temp file once so GPUI's
/// image loader can show it without shipping it next to the exe.
const BRAND_ICON: &[u8] = include_bytes!("../../assets/meguri-icon1.png");

const SCREEN_PAD: f32 = 20.;
const SCREEN_GAP: f32 = 14.;
/// Height of the detail well when the log is open.
const LOG_OPEN_HEIGHT: f32 = 190.;
/// Where the title bar's download button sends the user.
const DOWNLOAD_URL: &str = "https://github.com/MegumiKatou02/PetitPlanet-Meguri/tags";
/// A successful inject closes the launcher: the job is done, the window is no
/// longer useful. The pause lets the outcome line land first.
const CLOSE_AFTER_INJECT: Duration = Duration::from_millis(1500);

pub struct Launcher {
    lang: Lang,
    config: Config,
    snapshot: Snapshot,
    lines: Vec<String>,
    busy: bool,
    status: Option<(bool, String)>,
    retrying: bool,
    choosing_language: bool,
    /// Detail log is collapsed by default; the summary row is always visible.
    log_open: bool,
    log_scroll: ScrollHandle,
    /// Focus owner that receives the Tab / Shift-Tab actions and delegates to
    /// the window's tab-stop ring.
    focus: FocusHandle,
    // Keep the mapping from the embedded icon to a temp file alive; the PNG
    // itself is written once on startup.
    icon_path: Option<PathBuf>,
}

impl Launcher {
    pub fn new(config: Config, cx: &mut Context<Self>) -> Self {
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
            retrying: false,
            choosing_language,
            log_open: false,
            log_scroll: ScrollHandle::new(),
            focus: cx.focus_handle(),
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
        // Keep the newest line in view whenever the detail log is open.
        if self.log_open {
            self.log_scroll.scroll_to_bottom();
        }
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
                                launcher.finish(outcome, cx);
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

    fn finish(&mut self, outcome: Outcome, cx: &mut Context<Self>) {
        for line in &outcome.log {
            self.push_line(line.clone());
        }
        self.push_line(outcome.message.clone());
        self.status = Some((outcome.ok, outcome.message));
        self.busy = false;
        self.refresh();
        // The injector succeeded, so the launcher has nothing left to do. Quit
        // after a beat so the outcome line is readable first; a failed inject
        // keeps the window open for the log.
        if outcome.ok {
            cx.spawn(async move |_this, cx| {
                cx.background_executor().timer(CLOSE_AFTER_INJECT).await;
                cx.update(|cx| cx.quit());
            })
            .detach();
        }
    }

    fn open_log_folder(&mut self) {
        platform::open_log_folder();
        self.push_line(format!(
            "{}: {}",
            self.lang.t("Thư mục log", "Log folder"),
            util::app_dir().display()
        ));
    }

    /// The download button opens the release list in the default browser, so
    /// the app never has to know what the newest tag is.
    fn open_downloads(&mut self) {
        platform::open_url(DOWNLOAD_URL);
        self.push_line(
            self.lang
                .t(
                    "Đã mở trang tải bản mới trong trình duyệt.",
                    "Opened the download page in the browser.",
                )
                .to_string(),
        );
    }

    /// Manual rescan from the header button. The state is re-read immediately;
    /// the icon spins for a beat so the click has visible feedback.
    fn rescan(&mut self, cx: &mut Context<Self>) {
        if self.retrying {
            return;
        }
        self.retrying = true;
        self.refresh();
        cx.notify();
        cx.spawn(async move |this, cx| {
            cx.background_executor()
                .timer(std::time::Duration::from_millis(600))
                .await;
            let _ = this.update(cx, |launcher, cx| {
                launcher.retrying = false;
                launcher.refresh();
                cx.notify();
            });
        })
        .detach();
    }

    // -----------------------------------------------------------------------
    // Pieces
    // -----------------------------------------------------------------------

    /// Logo + product name, used by the first-run chooser.
    fn brand(&self) -> impl IntoElement {
        let icon = self.icon_path.clone().map(|path| {
            img(path)
                .w(px(56.))
                .h(px(56.))
                .flex_none()
                .object_fit(ObjectFit::Contain)
        });
        div()
            .flex()
            .flex_col()
            .items_center()
            .gap(px(10.))
            .when_some(icon, |col, icon| col.child(icon))
            .child(
                div()
                    .flex()
                    .flex_col()
                    .items_center()
                    .gap(px(2.))
                    .child(Label::display("Meguri"))
                    .child(
                        Label::caption(format!("Petit Planet · v{APP_VERSION}"))
                            .color(text::MUTED),
                    ),
            )
    }

    /// App-drawn title bar. The product identity replaces the OS caption, and
    /// the rescan / language controls ride along before the window buttons.
    fn titlebar(&self, cx: &mut Context<Self>) -> TitleBar {
        let toggle_text = match self.lang {
            Lang::Vi => "EN",
            Lang::En => "VI",
        };
        let toggle = BarButton::new(
            "lang",
            self.lang.t("Đổi ngôn ngữ", "Switch language"),
            Icon::Languages,
        )
        .text(toggle_text)
        .on_click(cx.listener(|this: &mut Self, _: &ClickEvent, _: &mut Window, cx| {
            this.choosing_language = true;
            cx.notify();
        }));

        let rescan = BarButton::new(
            "refresh",
            self.lang.t("Quét lại trạng thái", "Rescan state"),
            Icon::Refresh,
        )
        .spinning(self.retrying)
        .on_click(cx.listener(|this: &mut Self, _: &ClickEvent, _: &mut Window, cx| {
            this.rescan(cx);
        }));

        let download = BarButton::new(
            "download",
            self.lang.t("Tải bản mới trên GitHub", "Download the latest release"),
            Icon::Download,
        )
        .on_click(cx.listener(|this: &mut Self, _: &ClickEvent, _: &mut Window, cx| {
            this.open_downloads();
            cx.notify();
        }));

        TitleBar::new(
            self.icon_path.clone(),
            "Meguri",
            format!("Petit Planet · v{APP_VERSION} · {}", self.snapshot.platform),
        )
        .tail(
            div()
                .flex()
                .flex_row()
                .items_center()
                .gap(px(2.))
                .child(download)
                .child(rescan)
                .child(toggle),
        )
    }

    fn status_block(&self) -> impl IntoElement {
        let (tone, pulsing) = match self.snapshot.game_state {
            State::GameRunning => (Tone::Ok, true),
            State::Ready => (Tone::Warn, false),
            State::Missing => (Tone::Error, false),
        };

        let mut body = div()
            .flex()
            .flex_col()
            .gap(px(10.))
            .flex_none()
            .child(
                div()
                    .flex()
                    .flex_row()
                    .items_start()
                    .gap(px(10.))
                    // Keep the dot on the first text line's optical center.
                    .child(div().pt(px(5.)).child(StatusDot::new(tone).pulsing(pulsing)))
                    .child(
                        div()
                            .flex_1()
                            .min_w(px(0.))
                            .child(Label::body(self.snapshot.game_detail.clone())),
                    ),
            );

        let mut rows: Vec<gpui::AnyElement> = Vec::new();
        if let Some(game) = &self.snapshot.game_path {
            rows.push(
                key_value(
                    self.lang.t("Đường dẫn", "Path"),
                    game.display().to_string(),
                    true,
                )
                .into_any_element(),
            );
        }
        for (label, value) in &self.snapshot.extra_lines {
            rows.push(key_value(label.clone(), value.clone(), true).into_any_element());
        }
        if let Some(warning) = &self.snapshot.warning {
            rows.push(
                div()
                    .flex()
                    .flex_row()
                    .items_start()
                    .gap(px(8.))
                    .child(Glyph::new(Icon::Warning).size(14.).color(Tone::Warn.color()))
                    .child(
                        div()
                            .flex_1()
                            .min_w(px(0.))
                            .child(Label::caption(warning.clone()).color(Tone::Warn.color())),
                    )
                    .into_any_element(),
            );
        }
        if !rows.is_empty() {
            body = body.child(hairline()).child(
                div()
                    .flex()
                    .flex_col()
                    .gap(px(2.))
                    .children(rows),
            );
        }

        panel().p(px(14.)).child(body)
    }

    /// Outcome of the last inject attempt, if any.
    fn status_line(&self) -> Option<impl IntoElement> {
        let (ok, message) = self.status.as_ref()?;
        let tone = if *ok { Tone::Ok } else { Tone::Error };
        Some(enter(
            div()
                .flex()
                .flex_row()
                .items_start()
                .gap(px(8.))
                .px(px(2.))
                .child(Glyph::new(tone.icon()).size(14.).color(tone.color()))
                .child(
                    div()
                        .flex_1()
                        .min_w(px(0.))
                        .child(Label::caption(message.clone()).color(tone.color())),
                ),
        ))
    }

    /// Summary row that is always visible, plus the detail well when open.
    ///
    /// Collapsed, it reads as one line: label, last activity, line count and a
    /// chevron. Open, the same row stays as the header and the monospace well
    /// appears below it. Keeping the header in both states means toggling never
    /// moves the pointer out from under the click.
    fn log_view(&self, cx: &mut Context<Self>) -> impl IntoElement {
        let count = self.lines.len();
        let open = self.log_open;
        let toggle = cx.listener(|this: &mut Self, _: &ClickEvent, _: &mut Window, cx| {
            this.log_open = !this.log_open;
            if this.log_open {
                this.log_scroll.scroll_to_bottom();
            }
            cx.notify();
        });

        let latest = self.lines.last().cloned().unwrap_or_else(|| {
            self.lang
                .t("Chưa có hoạt động nào.", "No activity yet.")
                .to_string()
        });
        let summary = div()
            .flex()
            .flex_1()
            .min_w(px(0.))
            .truncate()
            .child(if count > 0 {
                Label::caption(latest).mono().color(text::MUTED).into_any_element()
            } else {
                Label::caption(latest).color(text::FAINT).into_any_element()
            });

        let chevron = Glyph::new(Icon::ChevronDown)
            .size(14.)
            .color(if open { text::MUTED } else { text::FAINT })
            .with_animation(
                ElementId::Name(SharedString::new_static("log-chevron")),
                Animation::new(motion::NORMAL).with_easing(ease_in_out),
                move |this, delta| {
                    // Collapsed 0deg, open 180deg; the animation eases whatever
                    // state the toggle just left behind.
                    let turn = if open { 0.5 * delta } else { 0.5 - 0.5 * delta };
                    this.transformed(Transformation::rotate(percentage(turn)))
                },
            );

        let header = div()
            .id("log-toggle")
            .role(Role::Button)
            .aria_label(self.lang.t("Bật/tắt log chi tiết", "Toggle detail log"))
            .aria_expanded(open)
            .flex()
            .flex_row()
            .items_center()
            .gap(px(10.))
            .flex_none()
            .px(px(12.))
            .h(px(34.))
            .cursor_pointer()
            .text_color(text::MUTED)
            .hover(|style| style.bg(surface::CONTROL.opacity(0.5)))
            .active(|style| style.bg(surface::CONTROL))
            .on_mouse_down(MouseButton::Left, |_, window, _| window.prevent_default())
            .on_click(toggle)
            .child(Glyph::new(Icon::ScrollText).size(13.).color(text::FAINT))
            .child(Label::micro("LOG").color(text::FAINT))
            .when(count > 0, |row| {
                row.child(
                    div()
                        .flex_none()
                        .child(Label::micro(format!("{count}")).mono().color(text::FAINT)),
                )
            })
            .child(summary)
            .child(chevron);

        let body = if count == 0 {
            Label::caption(self.lang.t("Log hiển thị ở đây.", "Log appears here."))
                .color(text::FAINT)
                .into_any_element()
        } else {
            div()
                .flex()
                .flex_col()
                .gap(px(2.))
                .children(self.lines.iter().map(|line| {
                    div()
                        .w(relative(1.))
                        .text_size(type_scale::CAPTION.size)
                        .font_weight(type_scale::CAPTION.weight)
                        .line_height(type_scale::CAPTION.line_height())
                        .text_color(text::PRIMARY)
                        .child(Label::caption(line.clone()).mono().color(text::PRIMARY))
                        .into_any_element()
                }))
                .into_any_element()
        };

        // Collapsed: one row tall. Open: a fixed well height, so the window
        // grows by exactly that much and keeps status and actions in place.
        // Only the body scrolls; the header stays put.
        div()
            .id("log")
            .flex()
            .flex_col()
            .w_full()
            .rounded(px(10.))
            .bg(surface::SUNKEN)
            .border_1()
            .border_color(accent::HAIRLINE)
            .overflow_hidden()
            .child(header)
            .child(
                div()
                    .flex()
                    .flex_col()
                    .w_full()
                    .when(!open, |well| well.flex_none().h(px(0.)))
                    .when(open, |well| well.h(px(LOG_OPEN_HEIGHT)))
                    .overflow_hidden()
                    .when(open, |well| {
                        well.child(
                            enter(
                                div()
                                    .id("log-body")
                                    .flex()
                                    .flex_col()
                                    .w_full()
                                    .h_full()
                                    .p(px(12.))
                                    .overflow_y_scroll()
                                    .track_scroll(&self.log_scroll)
                                    .child(body),
                            )
                            .into_any_element(),
                        )
                    }),
            )
    }

    /// Make the window height follow the content.
    ///
    /// Attached to the root as `on_children_prepainted`: the root has a single
    /// child (the current screen, wrapped in a fitted container), so its
    /// bounds give the height the content actually wants. Collapsing the log
    /// shrinks the window to that height, opening it grows it back. The width
    /// is the user's; the window is skipped while maximized / fullscreen, and
    /// never shrinks below the screen's natural height (the log in `body`).
    ///
    /// The listener has no view context, so it talks to the platform window
    /// directly. Resizing inside prepaint is fine: the new size arrives as a
    /// normal resize event and the next frame lays out at it.
    fn fit_to_content(window: &mut Window, children: Vec<Bounds<Pixels>>) {
        if window.is_maximized() || window.is_fullscreen() {
            return;
        }
        let Some(top) = children.iter().map(|b| b.origin.y).min() else {
            return;
        };
        let bottom = children
            .iter()
            .map(|b| b.origin.y + b.size.height)
            .max()
            .unwrap_or(top);
        let current = window.viewport_size();
        let wanted = (bottom - top).max(crate::theme::window::MIN_HEIGHT);
        if (wanted - current.height).abs() < px(0.5) {
            return;
        }
        window.resize(size(current.width, wanted));
    }

    // -----------------------------------------------------------------------
    // Screens
    // -----------------------------------------------------------------------

    /// First-run language choice shown instead of the main panel.
    fn chooser(&self, cx: &mut Context<Self>) -> impl IntoElement {
        let vi = Button::new("lang-vi", "Tiếng Việt")
            .selected(self.lang == Lang::Vi)
            .tab_index(0)
            .on_click(cx.listener(|this: &mut Self, _: &gpui::ClickEvent, _: &mut Window, cx| {
                this.choose_lang(Lang::Vi, cx);
            }));
        let en = Button::new("lang-en", "English")
            .selected(self.lang == Lang::En)
            .tab_index(0)
            .on_click(cx.listener(|this: &mut Self, _: &gpui::ClickEvent, _: &mut Window, cx| {
                this.choose_lang(Lang::En, cx);
            }));

        div()
            .flex()
            .flex_col()
            .w_full()
            .items_center()
            .py(px(48.))
            .px(px(SCREEN_PAD))
            .child(
                div()
                    .flex()
                    .flex_col()
                    .items_center()
                    .gap(px(16.))
                    .child(self.brand())
                    .child(
                        Label::body("Chọn ngôn ngữ  /  Choose your language")
                            .color(text::MUTED),
                    )
                    .child(
                        div()
                            .flex()
                            .flex_row()
                            .gap(px(10.))
                            .mt(px(4.))
                            .child(vi)
                            .child(en),
                    )
                    .child(
                        Label::caption(
                            "Bạn có thể đổi lại sau bằng nút VI / EN ở góc trên phải.",
                        )
                        .color(text::FAINT),
                    ),
            )
    }

    fn panel(&self, cx: &mut Context<Self>) -> impl IntoElement {
        let busy = self.busy;
        let can_pick = self.snapshot.can_pick && !busy;
        let can_inject = self.snapshot.can_inject && !busy;

        let inject_label = if busy {
            self.lang.t("Đang inject…", "Injecting…")
        } else {
            self.lang.t("Inject vào game", "Inject into game")
        };
        let inject = Button::new("inject", inject_label)
            .primary()
            .icon(Icon::Play)
            .disabled(!can_inject)
            .loading(busy)
            .tab_index(0)
            .on_click(cx.listener(|this: &mut Self, _: &gpui::ClickEvent, _: &mut Window, cx| {
                this.inject(cx);
            }));

        let pick = Button::new(
            "pick",
            self.lang.t("Chọn PetitPlanet.exe…", "Choose PetitPlanet.exe…"),
        )
        .icon(Icon::FolderSearch)
        .disabled(!can_pick)
        .tab_index(1)
        .on_click(cx.listener(|this: &mut Self, _: &gpui::ClickEvent, _: &mut Window, cx| {
            this.pick_game(cx);
        }));

        let log_button = Button::new("log", self.lang.t("Mở thư mục log", "Open log folder"))
            .ghost()
            .icon(Icon::FolderOpen)
            .tab_index(2)
            .on_click(cx.listener(|this: &mut Self, _: &gpui::ClickEvent, _: &mut Window, _cx| {
                this.open_log_folder();
            }));

        // Content column, padded; its height is what the window fits to.
        div()
            .flex()
            .flex_col()
            .w_full()
            .p(px(SCREEN_PAD))
            .gap(px(SCREEN_GAP))
            .child(self.status_block())
            .child(
                div()
                    .flex()
                    .flex_row()
                    .items_center()
                    .gap(px(8.))
                    .flex_none()
                    .child(inject)
                    .when(self.snapshot.can_pick, |row| row.child(pick))
                    .child(div().flex_1())
                    .child(log_button),
            )
            .when_some(self.status_line(), |root, line| root.child(line))
            .child(self.log_view(cx))
    }
}

impl Render for Launcher {
    fn render(&mut self, _window: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        with_root_font(
            div()
                // Single fitted child: `on_children_prepainted` reports its
                // bounds, which `fit_to_content` turns into the window height.
                // Must be set on the `Div` before `.id()` turns it stateful.
                .on_children_prepainted(|bounds, window, _cx| {
                    Self::fit_to_content(window, bounds);
                })
                .id("root")
                .track_focus(&self.focus)
                .on_action(cx.listener(|this, _: &Tab, window, cx| {
                    let _ = this;
                    window.focus_next(cx);
                }))
                .on_action(cx.listener(|this, _: &TabPrev, window, cx| {
                    let _ = this;
                    window.focus_prev(cx);
                }))
                .relative()
                .size_full()
                .bg(surface::BASE)
                .child(self.titlebar(cx))
                .on_mouse_down(
                    gpui::MouseButton::Left,
                    cx.listener(|this, _: &gpui::MouseDownEvent, _: &mut Window, cx| {
                        // Any click refreshes the detected game state.
                        this.refresh();
                        cx.notify();
                    }),
                )
                .child(
                    div().flex().flex_col().w_full().when(self.choosing_language, |col| {
                        col.child(self.chooser(cx))
                    }).when(!self.choosing_language, |col| col.child(self.panel(cx))),
                ),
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
