//! Reusable components for the Meguri launcher.
//!
//! Everything here is a thin, stateless wrapper over GPUI primitives that
//! reads its look from [`crate::theme`]. Views describe *what* a control is
//! (primary button, status dot, spinner) and never *how* it is painted, so the
//! whole window can be restyled from the token file.

use crate::theme::{
    accent, mono_font, motion, panel_shadow, primary_shadow, status, surface, text, type_scale,
};
use gpui::{
    Animation, AnimationExt as _, AnyElement, App, ClickEvent, DefiniteLength, ElementId,
    FontWeight, Hsla, InteractiveElement, IntoElement, MouseButton, MouseDownEvent, MouseMoveEvent,
    MouseUpEvent, ParentElement, RenderOnce, Role, SharedString, StatefulInteractiveElement, Styled,
    StyledImage, TimedTransformation, Transformation, Window, WindowControlArea, div, ease_in_out,
    img, prelude::FluentBuilder as _, px, relative, svg,
};

// ---------------------------------------------------------------------------
// Icons
// ---------------------------------------------------------------------------

/// Vendored Lucide glyphs (ISC, see `assets/icons/LICENSE-LUCIDE`). They are
/// compiled into the binary so the app stays a single file, and they are
/// painted as alpha masks tinted by `text_color`.
#[derive(Clone, Copy, PartialEq, Eq, Debug)]
pub enum Icon {
    Play,
    Loader,
    FolderSearch,
    FolderOpen,
    Languages,
    Check,
    Cross,
    Warning,
    Refresh,
    ScrollText,
    ChevronDown,
    Minus,
    Square,
    Close,
}

impl Icon {
    fn bytes(self) -> &'static [u8] {
        match self {
            Icon::Play => include_bytes!("../assets/icons/play.svg"),
            Icon::Loader => include_bytes!("../assets/icons/loader-circle.svg"),
            Icon::FolderSearch => include_bytes!("../assets/icons/folder-search.svg"),
            Icon::FolderOpen => include_bytes!("../assets/icons/folder-open.svg"),
            Icon::Languages => include_bytes!("../assets/icons/languages.svg"),
            Icon::Check => include_bytes!("../assets/icons/circle-check.svg"),
            Icon::Cross => include_bytes!("../assets/icons/circle-x.svg"),
            Icon::Warning => include_bytes!("../assets/icons/triangle-alert.svg"),
            Icon::Refresh => include_bytes!("../assets/icons/refresh-cw.svg"),
            Icon::ScrollText => include_bytes!("../assets/icons/scroll-text.svg"),
            Icon::ChevronDown => include_bytes!("../assets/icons/chevron-down.svg"),
            Icon::Minus => include_bytes!("../assets/icons/minus.svg"),
            Icon::Square => include_bytes!("../assets/icons/square.svg"),
            Icon::Close => include_bytes!("../assets/icons/x.svg"),
        }
    }
}

/// A square, single-color icon. Lucide is drawn on a 24px grid with a 2px
/// stroke, which keeps 14–16px legible.
#[derive(IntoElement)]
pub struct Glyph {
    icon: Icon,
    size: f32,
    color: Hsla,
    transformation: Option<Transformation>,
}

impl Glyph {
    pub fn new(icon: Icon) -> Self {
        Glyph {
            icon,
            size: 16.,
            color: text::MUTED,
            transformation: None,
        }
    }

    pub fn size(mut self, size: f32) -> Self {
        self.size = size;
        self
    }

    pub fn color(mut self, color: Hsla) -> Self {
        self.color = color;
        self
    }

    /// Paint the glyph rotated/scaled. Used with `with_animation` to animate a
    /// chevron between states.
    pub fn transformed(mut self, transformation: Transformation) -> Self {
        self.transformation = Some(transformation);
        self
    }
}

impl RenderOnce for Glyph {
    fn render(self, _window: &mut Window, _cx: &mut App) -> impl IntoElement {
        svg()
            .data(self.icon.bytes())
            .flex_none()
            .size(px(self.size))
            .text_color(self.color)
            .when_some(self.transformation, |svg, transformation| {
                svg.with_transformation(transformation)
            })
    }
}

/// A spinner: one thin arc that turns once per cycle. The rotation is driven
/// by the SVG's timed transformation (painted once, moved by the compositor),
/// and GPUI leaves it still under reduced motion.
#[derive(IntoElement)]
pub struct Spinner {
    size: f32,
    color: Hsla,
}

impl Spinner {
    pub fn new() -> Self {
        Spinner {
            size: 14.,
            color: accent::PRIMARY,
        }
    }

    pub fn size(mut self, size: f32) -> Self {
        self.size = size;
        self
    }

    pub fn color(mut self, color: Hsla) -> Self {
        self.color = color;
        self
    }
}

impl RenderOnce for Spinner {
    fn render(self, _window: &mut Window, _cx: &mut App) -> impl IntoElement {
        svg()
            .data(Icon::Loader.bytes())
            .flex_none()
            .size(px(self.size))
            .text_color(self.color)
            .with_timed_transformation(TimedTransformation::rotation(
                motion::SPINNER,
                Transformation::default(),
            ))
    }
}

// ---------------------------------------------------------------------------
// Button
// ---------------------------------------------------------------------------

/// How a button signals its importance.
#[derive(Clone, Copy, PartialEq, Eq, Debug)]
pub enum ButtonKind {
    /// The one action the window exists for.
    Primary,
    /// Everything else: neutral fill, no border.
    Secondary,
    /// Borderless, for tertiary actions that sit next to real content.
    Ghost,
}

/// Size preset. Height is fixed so rows of buttons align on a baseline even
/// when only some of them carry an icon.
#[derive(Clone, Copy, PartialEq, Eq, Debug)]
pub enum ButtonSize {
    Normal,
}

impl ButtonSize {
    fn height(self) -> f32 {
        match self {
            ButtonSize::Normal => 34.,
        }
    }

    fn padding(self) -> f32 {
        match self {
            ButtonSize::Normal => 14.,
        }
    }

    fn gap(self) -> f32 {
        match self {
            ButtonSize::Normal => 8.,
        }
    }

    fn icon(self) -> f32 {
        match self {
            ButtonSize::Normal => 15.,
        }
    }
}

/// A button with the full state set: hover and pressed (own fill per state,
/// pressed also travels down 1px), focus-visible (a 1px inset ring drawn only
/// for keyboard focus), disabled and loading (spinner replaces the icon,
/// clicks are swallowed).
///
/// Activation: pointer click, or Enter/Space while focused. Both come from
/// GPUI's stateful div, so the component only forwards the callback.
#[derive(IntoElement)]
pub struct Button {
    id: ElementId,
    label: Option<SharedString>,
    accessible_name: SharedString,
    icon: Option<Icon>,
    kind: ButtonKind,
    size: ButtonSize,
    disabled: bool,
    loading: bool,
    tab_index: isize,
    selected: bool,
    on_click: Option<Box<dyn Fn(&ClickEvent, &mut Window, &mut App) + 'static>>,
}

impl Button {
    pub fn new(id: impl Into<ElementId>, label: impl Into<SharedString>) -> Self {
        let label = label.into();
        Button {
            id: id.into(),
            accessible_name: label.clone(),
            label: Some(label),
            icon: None,
            kind: ButtonKind::Secondary,
            size: ButtonSize::Normal,
            disabled: false,
            loading: false,
            tab_index: 0,
            selected: false,
            on_click: None,
        }
    }

    /// Icon-only button; `label` becomes the accessible name.
    #[allow(dead_code)]
    pub fn icon_only(id: impl Into<ElementId>, label: impl Into<SharedString>, icon: Icon) -> Self {
        let mut button = Button::new(id, label);
        button.label = None;
        button.icon = Some(icon);
        button
    }

    pub fn primary(mut self) -> Self {
        self.kind = ButtonKind::Primary;
        self
    }

    pub fn ghost(mut self) -> Self {
        self.kind = ButtonKind::Ghost;
        self
    }

    pub fn icon(mut self, icon: Icon) -> Self {
        self.icon = Some(icon);
        self
    }

    /// Marks the button as the current choice in a set (e.g. the active
    /// language). Pairs with `aria_selected`.
    pub fn selected(mut self, selected: bool) -> Self {
        self.selected = selected;
        self
    }

    pub fn disabled(mut self, disabled: bool) -> Self {
        self.disabled = disabled;
        self
    }

    pub fn loading(mut self, loading: bool) -> Self {
        self.loading = loading;
        self
    }

    pub fn tab_index(mut self, index: isize) -> Self {
        self.tab_index = index;
        self
    }

    pub fn on_click(
        mut self,
        listener: impl Fn(&ClickEvent, &mut Window, &mut App) + 'static,
    ) -> Self {
        self.on_click = Some(Box::new(listener));
        self
    }
}

/// Resolved colors for one button state.
struct ButtonPalette {
    bg: Hsla,
    bg_hover: Hsla,
    bg_active: Hsla,
    fg: Hsla,
    ring: Hsla,
}

impl ButtonKind {
    fn palette(self, disabled: bool, selected: bool) -> ButtonPalette {
        if disabled {
            return match self {
                ButtonKind::Primary => ButtonPalette {
                    bg: accent::PRIMARY.opacity(0.28),
                    bg_hover: accent::PRIMARY.opacity(0.28),
                    bg_active: accent::PRIMARY.opacity(0.28),
                    fg: accent::ON_PRIMARY.opacity(0.55),
                    ring: surface::CONTROL_ACTIVE,
                },
                ButtonKind::Secondary | ButtonKind::Ghost => ButtonPalette {
                    bg: surface::CONTROL.opacity(0.45),
                    bg_hover: surface::CONTROL.opacity(0.45),
                    bg_active: surface::CONTROL.opacity(0.45),
                    fg: text::FAINT,
                    ring: text::FAINT,
                },
            };
        }
        if selected {
            return ButtonPalette {
                bg: accent::PRIMARY,
                bg_hover: accent::PRIMARY_HOVER,
                bg_active: accent::PRIMARY_ACTIVE,
                fg: accent::ON_PRIMARY,
                // Dark ring: lavender on lavender is unreadable at 1px.
                ring: accent::ON_PRIMARY,
            };
        }
        match self {
            ButtonKind::Primary => ButtonPalette {
                bg: accent::PRIMARY,
                bg_hover: accent::PRIMARY_HOVER,
                bg_active: accent::PRIMARY_ACTIVE,
                fg: accent::ON_PRIMARY,
                ring: accent::ON_PRIMARY,
            },
            ButtonKind::Secondary => ButtonPalette {
                bg: surface::CONTROL,
                bg_hover: surface::CONTROL_HOVER,
                bg_active: surface::CONTROL_ACTIVE,
                fg: text::PRIMARY,
                ring: accent::INK,
            },
            ButtonKind::Ghost => ButtonPalette {
                bg: Hsla::transparent_black(),
                bg_hover: surface::CONTROL.opacity(0.7),
                bg_active: surface::CONTROL_ACTIVE,
                fg: text::MUTED,
                ring: accent::INK,
            },
        }
    }
}

impl RenderOnce for Button {
    fn render(self, window: &mut Window, cx: &mut App) -> impl IntoElement {
        let Button {
            id,
            label,
            accessible_name,
            icon,
            kind,
            size,
            disabled,
            loading,
            tab_index,
            selected,
            on_click,
        } = self;

        // A loading button stays vivid: the work is in flight, not unavailable,
        // so it keeps its normal palette and merely stops taking clicks.
        let hoverable = !disabled && !loading;
        let filled = kind == ButtonKind::Primary || (selected && kind != ButtonKind::Ghost);
        let palette = kind.palette(disabled && !loading, selected);
        let focus_handle = window
            .use_keyed_state(id.clone(), cx, |_, cx| cx.focus_handle())
            .read(cx)
            .clone();
        let focus_handle = focus_handle.tab_index(tab_index).tab_stop(hoverable);
        let icon_size = size.icon();

        let mut content = div()
            .flex()
            .flex_row()
            .items_center()
            .justify_center()
            .h(px(size.height()))
            .min_w(px(size.height()))
            .gap(px(size.gap()))
            .px(px(size.padding()))
            .text_size(type_scale::BUTTON.size)
            .font_weight(type_scale::BUTTON.weight)
            .line_height(relative(1.))
            .whitespace_nowrap();

        if let Some(icon) = icon {
            if loading {
                content = content.child(Spinner::new().size(icon_size).color(palette.fg));
            } else {
                content = content.child(Glyph::new(icon).size(icon_size).color(palette.fg));
            }
        } else if loading {
            content = content.child(Spinner::new().size(icon_size).color(palette.fg));
        }
        if let Some(label) = label {
            content = content.child(label);
        }

        let mut button = div()
            .id(id)
            .role(Role::Button)
            .aria_label(accessible_name)
            .aria_selected(selected)
            .flex_none()
            .rounded(px(9.))
            .bg(palette.bg)
            .text_color(palette.fg)
            .cursor_pointer()
            .track_focus(&focus_handle)
            // The ring's border is always laid out, only its color changes, so
            // focusing never nudges the layout.
            .border_2()
            .border_color(Hsla::transparent_black())
            .when(filled && !disabled, |this| this.shadow(primary_shadow()))
            .when(hoverable, |this| this.hover(|style| style.bg(palette.bg_hover)))
            .when(hoverable, |this| {
                // Pressed: darker fill and the lift shadow gone. No travel, so a
                // press never shifts the row around it.
                this.active(|style| style.bg(palette.bg_active).shadow_none())
            })
            // Keyboard-only ring: a 2px line in the button's own bounds, so it
            // reads at any DPI and never bleeds outside the control.
            .focus_visible(|style| style.border_color(palette.ring))
            .when(!hoverable, |this| this.cursor_default())
            .child(content);

        if let Some(on_click) = on_click {
            if !disabled && !loading {
                button = button.on_click(on_click);
            }
        }

        button
    }
}

// ---------------------------------------------------------------------------
// Text
// ---------------------------------------------------------------------------

/// A run of text at one point of the type ramp. Use this instead of setting
/// `text_size`/`text_color` by hand so the ramp stays consistent.
#[derive(IntoElement)]
pub struct Label {
    text: SharedString,
    size: gpui::Pixels,
    weight: FontWeight,
    line_height: DefiniteLength,
    color: Hsla,
    mono: bool,
}

impl Label {
    pub fn new(text: impl Into<SharedString>, token: &crate::theme::TextToken) -> Self {
        Label {
            text: text.into(),
            size: token.size,
            weight: token.weight,
            line_height: token.line_height(),
            color: text::PRIMARY,
            mono: false,
        }
    }

    pub fn display(text: impl Into<SharedString>) -> Self {
        Self::new(text, &type_scale::DISPLAY)
    }

    pub fn body(text: impl Into<SharedString>) -> Self {
        Self::new(text, &type_scale::BODY)
    }

    pub fn caption(text: impl Into<SharedString>) -> Self {
        Self::new(text, &type_scale::CAPTION)
    }

    pub fn micro(text: impl Into<SharedString>) -> Self {
        Self::new(text, &type_scale::MICRO)
    }

    pub fn color(mut self, color: Hsla) -> Self {
        self.color = color;
        self
    }

    /// Render in the monospace face (paths, log lines, version strings).
    pub fn mono(mut self) -> Self {
        self.mono = true;
        self
    }
}

impl RenderOnce for Label {
    fn render(self, _window: &mut Window, _cx: &mut App) -> impl IntoElement {
        let mut element = div()
            .text_size(self.size)
            .font_weight(self.weight)
            .line_height(self.line_height)
            .text_color(self.color)
            .child(self.text);
        if self.mono {
            element = element.font(mono_font());
        }
        element
    }
}

// ---------------------------------------------------------------------------
// Status indicator
// ---------------------------------------------------------------------------

#[derive(Clone, Copy, PartialEq, Eq, Debug)]
pub enum Tone {
    Ok,
    Warn,
    Error,
}

impl Tone {
    pub fn color(self) -> Hsla {
        match self {
            Tone::Ok => crate::theme::status::OK,
            Tone::Warn => crate::theme::status::WARN,
            Tone::Error => crate::theme::status::ERROR,
        }
    }

    pub fn icon(self) -> Icon {
        match self {
            Tone::Ok => Icon::Check,
            Tone::Warn => Icon::Warning,
            Tone::Error => Icon::Cross,
        }
    }
}

/// A small dot with a halo that breathes while `pulsing`. Used for the game
/// state, so the window shows "the game is up or in progress" without putting
/// a spinner where no work is running.
#[derive(IntoElement)]
pub struct StatusDot {
    tone: Tone,
    pulsing: bool,
}

impl StatusDot {
    pub fn new(tone: Tone) -> Self {
        StatusDot { tone, pulsing: false }
    }

    pub fn pulsing(mut self, pulsing: bool) -> Self {
        self.pulsing = pulsing;
        self
    }
}

impl RenderOnce for StatusDot {
    fn render(self, _window: &mut Window, _cx: &mut App) -> impl IntoElement {
        let color = self.tone.color();
        let dot = div()
            .flex_none()
            .size(px(8.))
            .rounded(px(4.))
            .bg(color);
        if !self.pulsing {
            return dot.into_any_element();
        }
        let halo = div()
            .absolute()
            .inset(px(-4.))
            .rounded(px(8.))
            .bg(color)
            .with_animation(
                ElementId::Name(SharedString::new_static("status-dot-halo")),
                Animation::new(motion::PULSE).repeat(),
                |this, delta| this.opacity(0.35 * (1. - delta)),
            );
        div()
            .relative()
            .flex_none()
            .size(px(8.))
            .child(dot)
            .child(halo)
            .into_any_element()
    }
}

// ---------------------------------------------------------------------------
// Panels and rows
// ---------------------------------------------------------------------------

/// A raised surface: rounded, hairline edge and one soft shadow. Reserved for
/// the status panel; the log is a sunken well, not another card.
pub fn panel() -> gpui::Div {
    div()
        .flex()
        .flex_col()
        .rounded(px(12.))
        .bg(surface::RAISED)
        .border_1()
        .border_color(accent::BORDER.opacity(0.7))
        .shadow(panel_shadow())
}

/// A 1px hairline that spans the available width.
pub fn hairline() -> gpui::Div {
    div()
        .h(px(1.))
        .w(relative(1.))
        .flex_none()
        .bg(accent::HAIRLINE)
}

/// `LABEL  value` row. The label column is fixed so consecutive rows line up,
/// which is what makes a list of paths readable.
pub fn key_value(label: impl Into<SharedString>, value: impl Into<SharedString>, mono: bool) -> gpui::Div {
    let value = Label::caption(value).color(text::PRIMARY);
    let value = if mono { value.mono() } else { value };
    let label = Label::micro(label).color(text::FAINT);
    div()
        .flex()
        .flex_row()
        .items_start()
        .gap(px(12.))
        .py(px(2.))
        .child(div().w(px(82.)).flex_none().pt(px(1.)).child(label))
        .child(div().flex_1().min_w(px(0.)).truncate().child(value))
}

/// Give a view's root the app's font and idle text color once, instead of on
/// every text element.
pub fn with_root_font<E: Styled>(root: E) -> E {
    root.font(crate::theme::ui_font()).text_color(text::PRIMARY)
}

/// One-shot fade/slide entrance for a block of content (status message, error
/// banner). Under reduced motion GPUI renders the end state immediately.
pub fn enter<E>(element: E) -> AnyElement
where
    E: Styled + IntoElement + 'static,
{
    element
        .with_animation(
            ElementId::Name(SharedString::new_static("enter")),
            Animation::new(motion::NORMAL).with_easing(ease_in_out),
            |this, delta| this.opacity(delta),
        )
        .into_any_element()
}

// ---------------------------------------------------------------------------
// Title bar
// ---------------------------------------------------------------------------

/// Width of a Windows caption button (46px, the Fluent convention).
pub const CAPTION_WIDTH: f32 = 46.;
/// Size of a caption glyph in px.
const CAPTION_GLYPH: f32 = 14.;
/// Glyph size in the title bar's own small buttons.
const BAR_GLYPH: f32 = 15.;

/// A Windows caption button. The platform does the work: the hitbox is
/// registered as a `WindowControlArea`, GPUI answers `WM_NCHITTEST` with
/// `HTMINBUTTON` / `HTMAXBUTTON` / `HTCLOSE`, and Windows runs the action
/// when the caption press is released. No click handler is attached, because
/// a caption press never reaches the client mouse handlers.
#[derive(IntoElement)]
pub struct CaptionButton {
    caption: Caption,
}

#[derive(Clone, Copy, PartialEq, Eq, Debug)]
pub enum Caption {
    Minimize,
    Maximize,
    Close,
}

impl Caption {
    fn icon(self) -> Icon {
        match self {
            Caption::Minimize => Icon::Minus,
            Caption::Maximize => Icon::Square,
            Caption::Close => Icon::Close,
        }
    }

    fn area(self) -> WindowControlArea {
        match self {
            Caption::Minimize => WindowControlArea::Min,
            Caption::Maximize => WindowControlArea::Max,
            Caption::Close => WindowControlArea::Close,
        }
    }

    fn id(self) -> &'static str {
        match self {
            Caption::Minimize => "caption-min",
            Caption::Maximize => "caption-max",
            Caption::Close => "caption-close",
        }
    }

    fn label(self) -> &'static str {
        match self {
            Caption::Minimize => "Minimize",
            Caption::Maximize => "Maximize",
            Caption::Close => "Close",
        }
    }

    fn is_close(self) -> bool {
        matches!(self, Caption::Close)
    }
}

impl CaptionButton {
    pub fn new(caption: Caption) -> Self {
        CaptionButton { caption }
    }
}

impl RenderOnce for CaptionButton {
    fn render(self, _window: &mut Window, _cx: &mut App) -> impl IntoElement {
        let caption = self.caption;
        let (hover_bg, active_bg, fg) = if caption.is_close() {
            (status::DANGER, status::DANGER_ACTIVE, text::PRIMARY)
        } else {
            (surface::CONTROL_HOVER, surface::CONTROL_ACTIVE, text::MUTED)
        };
        div()
            .id(caption.id())
            .role(Role::Button)
            .aria_label(caption.label())
            .flex()
            .flex_none()
            .items_center()
            .justify_center()
            .w(px(CAPTION_WIDTH))
            .h_full()
            .cursor_default()
            .hover(|style| style.bg(hover_bg).text_color(text::PRIMARY))
            .active(|style| style.bg(active_bg).text_color(text::PRIMARY))
            .window_control_area(caption.area())
            // Take the press so a caption click with a pixel of drift stays a
            // click instead of becoming a window drag.
            .on_mouse_down(MouseButton::Left, |_, window, _| window.prevent_default())
            .child(Glyph::new(caption.icon()).size(CAPTION_GLYPH).color(fg))
    }
}

/// The app-drawn title bar.
///
/// Composition matters here: the preview (mark + name + subtitle) is wrapped
/// in its own element that owns the `Drag` window-control area, while the
/// tail controls and the caption buttons are siblings of it. If they were
/// children, Windows would report the whole bar as `HTCAPTION` and their
/// clicks would start a window move instead of reaching the app.
///
/// macOS keeps its traffic lights and drags through `start_window_move`; the
/// empty bar area is padded so the lights never overlap the preview.
#[derive(IntoElement)]
pub struct TitleBar {
    icon: Option<std::path::PathBuf>,
    title: SharedString,
    subtitle: SharedString,
    tail: Option<AnyElement>,
    has_captions: bool,
}

impl TitleBar {
    pub fn new(
        icon: Option<std::path::PathBuf>,
        title: impl Into<SharedString>,
        subtitle: impl Into<SharedString>,
    ) -> Self {
        TitleBar {
            icon,
            title: title.into(),
            subtitle: subtitle.into(),
            tail: None,
            has_captions: cfg!(target_os = "windows"),
        }
    }

    /// Controls that sit between the preview and the window buttons. They are
    /// not part of the drag region.
    pub fn tail(mut self, element: impl IntoElement) -> Self {
        self.tail = Some(element.into_any_element());
        self
    }
}

impl RenderOnce for TitleBar {
    fn render(self, window: &mut Window, cx: &mut App) -> impl IntoElement {
        let is_macos = cfg!(target_os = "macos");
        let is_windows = cfg!(target_os = "windows");

        let mark = self.icon.map(|path| {
            img(path)
                .w(px(18.))
                .h(px(18.))
                .flex_none()
                .object_fit(gpui::ObjectFit::Contain)
        });
        let drag_state = window.use_keyed_state("titlebar-drag", cx, |_, _| DragState::default());

        let mut drag = div()
            .id("titlebar-drag")
            .flex()
            .flex_row()
            .items_center()
            .gap(px(9.))
            .flex_1()
            .h_full()
            .min_w(px(0.));
        if is_macos {
            // A press that drifts starts the window move; presses taken by a
            // control (which call `prevent_default`) never do.
            drag = drag
                .on_mouse_down(
                    MouseButton::Left,
                    window.listener_for(&drag_state, |state, _: &MouseDownEvent, window, _cx| {
                        state.should_move = !window.default_prevented();
                    }),
                )
                .on_mouse_up(
                    MouseButton::Left,
                    window.listener_for(&drag_state, |state, _: &MouseUpEvent, _, _| {
                        state.should_move = false;
                    }),
                )
                .on_mouse_down_out(window.listener_for(
                    &drag_state,
                    |state, _: &MouseDownEvent, _, _| state.should_move = false,
                ))
                .on_mouse_move(window.listener_for(
                    &drag_state,
                    |state, event: &MouseMoveEvent, window, cx| {
                        if event.pressed_button != Some(MouseButton::Left) {
                            state.should_move = false;
                            return;
                        }
                        if state.should_move {
                            state.should_move = false;
                            cx.stop_active_drag(window);
                            window.start_window_move();
                        }
                    },
                ))
                .on_mouse_down(
                    MouseButton::Left,
                    // Double click follows the user's Dock preference
                    // (Maximize / Minimize / Do nothing).
                    |event: &MouseDownEvent, window, _cx| {
                        if event.click_count == 2 {
                            window.titlebar_double_click();
                        }
                    },
                );
        }
        if is_windows {
            // Windows moves a caption area itself; a double click there
            // toggles maximize through `DefWindowProc`, as on a real title bar.
            drag = drag.window_control_area(WindowControlArea::Drag);
        }

        let drag = drag
            .when_some(mark, |row, mark| row.child(mark))
            .child(Label::new(self.title, &type_scale::BAR_TITLE).color(text::PRIMARY))
            .child(
                div()
                    .flex()
                    .flex_row()
                    .items_center()
                    .min_w(px(0.))
                    .truncate()
                    .child(Label::micro(self.subtitle).color(text::FAINT)),
            );

        let tail = div()
            .flex()
            .flex_row()
            .items_center()
            .gap(px(2.))
            .flex_none()
            .pr(px(8.))
            .when_some(self.tail, |row, tail| row.child(tail));

        let captions = div()
            .flex()
            .flex_row()
            .items_center()
            .flex_none()
            .h_full()
            .when(self.has_captions, |row| {
                row.child(CaptionButton::new(Caption::Minimize))
                    .child(CaptionButton::new(Caption::Maximize))
                    .child(CaptionButton::new(Caption::Close))
            });

        div()
            .id("titlebar")
            .flex()
            .flex_row()
            .items_center()
            .flex_none()
            .w(relative(1.))
            .h(crate::theme::titlebar::HEIGHT)
            .pl(if is_macos {
                crate::theme::titlebar::MAC_LEADING
            } else {
                px(14.)
            })
            .bg(surface::BASE)
            .border_b_1()
            .border_color(accent::HAIRLINE)
            .child(drag)
            .child(tail)
            .child(captions)
    }
}

#[derive(Default)]
struct DragState {
    should_move: bool,
}

/// A small, borderless button sized for the title bar (icon + optional text).
/// Separate from [`Button`] because the bar's controls are not part of the tab
/// ring and never take a focus ring of their own — the keyboard path is the
/// content below it.
#[derive(IntoElement)]
pub struct BarButton {
    id: ElementId,
    label: SharedString,
    text: Option<SharedString>,
    icon: Icon,
    spinning: bool,
    on_click: Option<Box<dyn Fn(&ClickEvent, &mut Window, &mut App) + 'static>>,
}

impl BarButton {
    pub fn new(id: impl Into<ElementId>, label: impl Into<SharedString>, icon: Icon) -> Self {
        BarButton {
            id: id.into(),
            label: label.into(),
            text: None,
            icon,
            spinning: false,
            on_click: None,
        }
    }

    /// Draw a short text label after the icon (the VI/EN toggle).
    pub fn text(mut self, text: impl Into<SharedString>) -> Self {
        self.text = Some(text.into());
        self
    }

    pub fn spinning(mut self, spinning: bool) -> Self {
        self.spinning = spinning;
        self
    }

    pub fn on_click(
        mut self,
        listener: impl Fn(&ClickEvent, &mut Window, &mut App) + 'static,
    ) -> Self {
        self.on_click = Some(Box::new(listener));
        self
    }
}

impl RenderOnce for BarButton {
    fn render(self, _window: &mut Window, _cx: &mut App) -> impl IntoElement {
        let glyph = if self.spinning {
            Spinner::new().size(BAR_GLYPH).color(text::MUTED).into_any_element()
        } else {
            Glyph::new(self.icon).size(BAR_GLYPH).color(text::MUTED).into_any_element()
        };
        let mut content = div()
            .flex()
            .flex_row()
            .items_center()
            .justify_center()
            .gap(px(6.))
            .h(px(26.))
            .px(px(8.))
            .rounded(px(7.))
            .child(glyph);
        if let Some(text) = self.text {
            content = content.child(
                div()
                    .text_size(type_scale::MICRO.size)
                    .font_weight(type_scale::MICRO.weight)
                    .line_height(relative(1.))
                    .child(text),
            );
        }
        let mut button = div()
            .id(self.id)
            .role(Role::Button)
            .aria_label(self.label)
            .flex()
            .flex_none()
            .cursor_pointer()
            .rounded(px(7.))
            .text_color(text::MUTED)
            .hover(|style| style.bg(surface::CONTROL).text_color(text::PRIMARY))
            .active(|style| style.bg(surface::CONTROL_ACTIVE).text_color(text::PRIMARY))
            // Controls in the bar must claim the press, or a drag gesture on
            // the bar would start from them.
            .on_mouse_down(MouseButton::Left, |_, window, _| window.prevent_default())
            .child(content);
        if let Some(on_click) = self.on_click {
            button = button.on_click(on_click);
        }
        button
    }
}
