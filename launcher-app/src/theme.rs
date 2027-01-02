//! Design tokens for the Meguri launcher.
//!
//! Every color, spacing, radius, type and motion value the window uses lives
//! here. Components only read tokens; no element hardcodes a color or size.
//! The palette mirrors the in-game menu palette (`src/menu_ui.hpp`,
//! `namespace palette` + the ImGui style block) so the launcher and the
//! overlay read as one product.

use gpui::{
    BoxShadow, DefiniteLength, Font, FontFallbacks, FontFeatures, FontStyle, FontWeight, Hsla,
    Pixels, SharedString, font, hsla, px, relative,
};

/// `0xRRGGBB` -> [`Hsla`], evaluated at compile time.
pub const fn hex(rgb: u32) -> Hsla {
    let r = ((rgb >> 16) & 0xff) as f32 / 255.;
    let g = ((rgb >> 8) & 0xff) as f32 / 255.;
    let b = (rgb & 0xff) as f32 / 255.;
    let max = if r > g { if r > b { r } else { b } } else if g > b { g } else { b };
    let min = if r < g { if r < b { r } else { b } } else if g < b { g } else { b };
    let delta = max - min;
    let l = (max + min) / 2.;
    let s = if delta == 0. { 0. } else { delta / (1. - (2. * l - 1.).abs()) };
    let h = if delta == 0. {
        0.
    } else if max == r {
        {
            // `rem_euclid` is not const-callable, so fold the one negative
            // branch of the formula by hand.
            let t = (g - b) / delta;
            (if t < 0. { t + 6. } else { t }) / 6.
        }
    } else if max == g {
        ((b - r) / delta + 2.) / 6.
    } else {
        ((r - g) / delta + 4.) / 6.
    };
    hsla(h, s, l, 1.)
}

/// Surfaces, from the window itself up to a raised control.
pub mod surface {
    use super::{hex, Hsla};

    /// Window background (`ImGuiCol_WindowBg`).
    pub const BASE: Hsla = hex(0x161324);
    /// One step up: the status panel (`ImGuiCol_ChildBg`).
    pub const RAISED: Hsla = hex(0x201b31);
    /// Recessed well: the log view. Darker than the window so it reads as a
    /// hole cut into the panel instead of another card on top of it.
    pub const SUNKEN: Hsla = hex(0x120f1d);
    /// Neutral control at rest (`ImGuiCol_Button`).
    pub const CONTROL: Hsla = hex(0x33294c);
    /// Neutral control under the pointer (`ImGuiCol_ButtonHovered`).
    pub const CONTROL_HOVER: Hsla = hex(0x483660);
    /// Neutral control being pressed (`ImGuiCol_ButtonActive`).
    pub const CONTROL_ACTIVE: Hsla = hex(0x563f75);
}

/// Brand purple, the same values the in-game menu paints with
/// (`namespace palette` in `src/menu_ui.hpp`).
pub mod accent {
    use super::{hex, Hsla};

    /// Lavender for text and icons on dark surfaces (`palette::Accent`).
    pub const INK: Hsla = hex(0xcbbeff);
    /// Filled-button purple (`palette::Primary`).
    pub const PRIMARY: Hsla = hex(0xab95f4);
    /// `palette::PrimaryHover`.
    pub const PRIMARY_HOVER: Hsla = hex(0xc0acff);
    /// `palette::PrimaryActive`.
    pub const PRIMARY_ACTIVE: Hsla = hex(0x9c84e1);
    /// Foreground on a filled purple button (`palette::PrimaryInk`).
    pub const ON_PRIMARY: Hsla = hex(0x201530);
    /// Hairline around a raised surface (`ImGuiCol_Border`).
    pub const BORDER: Hsla = hex(0x403552);
    /// Quieter hairline for the window edge and the log well.
    pub const HAIRLINE: Hsla = hex(0x2a2138);
}

/// Foreground text colors.
pub mod text {
    use super::{hex, Hsla};

    /// Primary text (`ImGuiCol_Text`).
    pub const PRIMARY: Hsla = hex(0xf0ebfa);
    /// Secondary text and captions (`ImGuiCol_TextDisabled`).
    pub const MUTED: Hsla = hex(0xada2c0);
    /// Tertiary: micro labels, placeholders, line counts.
    pub const FAINT: Hsla = hex(0x7d7391);
}

/// Semantic state colors. The overlay ships connected and attention; the
/// launcher adds a red from the same ramp for failures.
pub mod status {
    use super::{hex, Hsla};

    /// Game attached / inject succeeded (`palette::Connected`).
    pub const OK: Hsla = hex(0xa2dabf);
    /// Waiting for the game or for the user (`palette::Attention`).
    pub const WARN: Hsla = hex(0xf0bc7c);
    /// Missing path / failed inject.
    pub const ERROR: Hsla = hex(0xf08a8a);
    /// Close-window hover: a muted crimson that belongs to the same ramp.
    pub const DANGER: Hsla = hex(0xc94f5e);
    /// Close-window press: one step deeper.
    pub const DANGER_ACTIVE: Hsla = hex(0xa83c4c);
}

/// One step of the type ramp: size in px, weight and line height multiple.
pub struct TextToken {
    pub size: Pixels,
    pub weight: FontWeight,
    line: f32,
}

impl TextToken {
    const fn new(size: f32, weight: FontWeight, line: f32) -> Self {
        TextToken {
            size: px(size),
            weight,
            line,
        }
    }

    /// Line height as a multiple of the font size.
    pub fn line_height(&self) -> DefiniteLength {
        relative(self.line)
    }
}

pub mod type_scale {
    use super::{FontWeight, TextToken};

    /// 28px / semibold: brand name on the first-run chooser.
    pub const DISPLAY: TextToken = TextToken::new(28., FontWeight::SEMIBOLD, 1.2);
    /// 13px / semibold: the product name inside the title bar.
    pub const BAR_TITLE: TextToken = TextToken::new(13., FontWeight::SEMIBOLD, 1.2);
    /// 13px / semibold: primary buttons.
    pub const BUTTON: TextToken = TextToken::new(13., FontWeight::SEMIBOLD, 1.2);
    /// 13px / medium: body copy, status detail.
    pub const BODY: TextToken = TextToken::new(13., FontWeight::MEDIUM, 1.45);
    /// 12px / medium: captions, key-value rows.
    pub const CAPTION: TextToken = TextToken::new(12., FontWeight::MEDIUM, 1.45);
    /// 11px / semibold: micro labels and state tags.
    pub const MICRO: TextToken = TextToken::new(11., FontWeight::SEMIBOLD, 1.2);
}

/// Spacing scale (4px base). Layouts pick from here instead of inventing
/// values.
#[allow(dead_code)]
pub mod space {
    use gpui::{Pixels, px};

    pub const XS: Pixels = px(4.);
    pub const SM: Pixels = px(8.);
    pub const MD: Pixels = px(12.);
    pub const LG: Pixels = px(16.);
    pub const XL: Pixels = px(24.);
    pub const XXL: Pixels = px(32.);
}

/// Window geometry. The launcher is resizable between these bounds; the
/// default is wide enough for the three action buttons in either language.
/// The height is not fixed: `ui::Launcher::fit_to_content` grows and shrinks
/// the window vertically as the log opens and closes, clamped to these bounds.
pub mod window {
    use gpui::{Pixels, px};

    pub const WIDTH: Pixels = px(600.);
    pub const HEIGHT: Pixels = px(700.);
    pub const MIN_WIDTH: Pixels = px(600.);
    pub const MIN_HEIGHT: Pixels = px(220.);
}

/// Custom title bar metrics. Windows' caption buttons follow the Fluent
/// convention (46 x 32 hit targets); macOS draws its own traffic lights and
/// only needs start padding so the bar content clears them.
pub mod titlebar {
    use gpui::{Pixels, px};

    /// Height of the bar drawn by the app on every platform. Matches macOS's
    /// native titlebar so the traffic lights sit on their usual line.
    pub const HEIGHT: Pixels = px(38.);
    /// Left inset that clears the macOS traffic lights.
    #[cfg(target_os = "macos")]
    pub const MAC_LEADING: Pixels = px(78.);
    #[cfg(not(target_os = "macos"))]
    pub const MAC_LEADING: Pixels = px(0.);
    /// Where macOS puts the close button: (left, top) of the traffic-light
    /// group, measured from the window's top-left.
    pub const TRAFFIC_LIGHT_X: f32 = 14.;
    pub const TRAFFIC_LIGHT_Y: f32 = 13.;
}

/// Motion tokens. Short enough to feel instant, long enough for the eye to
/// track the change. The spring is only used where momentum reads as
/// physical: color easing on hover.
pub mod motion {
        use std::time::Duration;

    /// One-shot content entrance (status message, screen fade).
    pub const NORMAL: Duration = Duration::from_millis(180);
    /// One full turn of the spinner.
    pub const SPINNER: Duration = Duration::from_millis(750);
    /// One breath of the live status halo.
    pub const PULSE: Duration = Duration::from_millis(2200);

}

/// UI font. `.SystemUIFont` resolves per platform (Segoe UI on Windows, the
/// system UI face on macOS). The fallback list covers glyphs the system face
/// may lack, mainly CJK paths shown in the status panel; it reuses the same
/// list the in-game menu loads.
pub fn ui_font() -> Font {
    Font {
        family: SharedString::new_static(".SystemUIFont"),
        features: FontFeatures::default(),
        fallbacks: Some(FontFallbacks::from_fonts(
            crate::core::ui_fonts()
                .iter()
                .map(|name| (*name).to_string())
                .collect(),
        )),
        weight: FontWeight::MEDIUM,
        style: FontStyle::Normal,
    }
}

/// Preferred monospace family per platform.
#[cfg(target_os = "windows")]
const MONO_PRIMARY: &str = "Cascadia Mono";
#[cfg(target_os = "macos")]
const MONO_PRIMARY: &str = "SF Mono";
#[cfg(not(any(target_os = "windows", target_os = "macos")))]
const MONO_PRIMARY: &str = "monospace";

/// Monospace face for the log and for paths, so columns line up and the log
/// reads as output rather than prose.
pub fn mono_font() -> Font {
    let mut font = font(MONO_PRIMARY);
    font.fallbacks = Some(FontFallbacks::from_fonts(vec![
        "Cascadia Mono".into(),
        "Consolas".into(),
        "SF Mono".into(),
        "Menlo".into(),
        "Courier New".into(),
    ]));
    font.weight = FontWeight::NORMAL;
    font
}

/// Elevation for raised surfaces: one soft ambient shadow. Controls rely on
/// their fill instead of a glow.
pub fn panel_shadow() -> Vec<BoxShadow> {
    vec![
        BoxShadow::new(px(0.), px(1.), hsla(0., 0., 0., 0.30)).blur_radius(px(2.)),
        BoxShadow::new(px(0.), px(10.), hsla(0., 0., 0., 0.24))
            .blur_radius(px(28.))
            .spread_radius(px(-8.)),
    ]
}

/// Lifting shadow for the primary action: a tight drop plus a faint purple
/// tint underneath to tie it to the accent.
pub fn primary_shadow() -> Vec<BoxShadow> {
    vec![
        BoxShadow::new(px(0.), px(1.), hsla(0., 0., 0., 0.35)).blur_radius(px(1.5)),
        BoxShadow::new(px(0.), px(4.), accent::PRIMARY.opacity(0.22)).blur_radius(px(14.)),
    ]
}
