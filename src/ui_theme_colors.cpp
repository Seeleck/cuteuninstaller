// SPDX-License-Identifier: BSD-3-Clause

#include "ui_theme_colors.h"

#include "ui/color_mixer.h"
#include "ui/color_provider.h"
#include "ui/icon.h"

namespace cutefish_apps {

using namespace cutefish::ui;

namespace {

void mixAppColors(ColorMixer& mixer, const Theme& theme)
{
    const bool dark = theme.darkMode;

    mixer[AppColorId::SurfaceCard] = ColorId::SecondBackground;
    mixer[AppColorId::SurfaceCardBorder] = ColorId::HeaderSeparator;
    mixer[AppColorId::DetailPanelBackground] = ColorId::Background;
    mixer[AppColorId::RowHoverBackground] = dark ? Color::rgb(0xFFFFFF).withAlpha(0.06) : Color::rgb(0x000000).withAlpha(0.04);
    mixer[AppColorId::HeaderBarBackground] = ColorId::SecondBackground;
    mixer[AppColorId::SecondaryText] = ColorId::DisabledText;

    mixer[AppColorId::DestructiveSolid] = Color::rgb(0xFF3B30);
    mixer[AppColorId::DestructiveSolidHover] = Color::rgb(0xE03127);
    mixer[AppColorId::DestructiveSolidPressed] = Color::rgb(0xC82820);

    // APT — Amber
    mixer[AppColorId::BadgeAptBg] = Color::rgb(0xF59E0B).withAlpha(dark ? 0.16 : 0.13);
    mixer[AppColorId::BadgeAptText] = dark ? Color::rgb(0xFCD34D) : Color::rgb(0xB45309);
    mixer[AppColorId::BadgeAptBorder] = Color::rgb(0xF59E0B).withAlpha(0.28);
    mixer[AppColorId::BadgeAptDot] = Color::rgb(0xF59E0B);

    // Flatpak — Sky blue
    mixer[AppColorId::BadgeFlatpakBg] = Color::rgb(0x0EA5E9).withAlpha(dark ? 0.16 : 0.13);
    mixer[AppColorId::BadgeFlatpakText] = dark ? Color::rgb(0x7DD3FC) : Color::rgb(0x0369A1);
    mixer[AppColorId::BadgeFlatpakBorder] = Color::rgb(0x0EA5E9).withAlpha(0.28);
    mixer[AppColorId::BadgeFlatpakDot] = Color::rgb(0x0EA5E9);

    // Snap — Emerald green
    mixer[AppColorId::BadgeSnapBg] = Color::rgb(0x10B981).withAlpha(dark ? 0.16 : 0.13);
    mixer[AppColorId::BadgeSnapText] = dark ? Color::rgb(0x6EE7B7) : Color::rgb(0x047857);
    mixer[AppColorId::BadgeSnapBorder] = Color::rgb(0x10B981).withAlpha(0.28);
    mixer[AppColorId::BadgeSnapDot] = Color::rgb(0x10B981);

    // AppImage — Purple
    mixer[AppColorId::BadgeAppImageBg] = Color::rgb(0xA855F7).withAlpha(dark ? 0.16 : 0.13);
    mixer[AppColorId::BadgeAppImageText] = dark ? Color::rgb(0xD8B4FE) : Color::rgb(0x7E22CE);
    mixer[AppColorId::BadgeAppImageBorder] = Color::rgb(0xA855F7).withAlpha(0.28);
    mixer[AppColorId::BadgeAppImageDot] = Color::rgb(0xA855F7);

    // Cargo — Rose
    mixer[AppColorId::BadgeCargoBg] = Color::rgb(0xF43F5E).withAlpha(dark ? 0.16 : 0.13);
    mixer[AppColorId::BadgeCargoText] = dark ? Color::rgb(0xFDA4AF) : Color::rgb(0xBE123C);
    mixer[AppColorId::BadgeCargoBorder] = Color::rgb(0xF43F5E).withAlpha(0.28);
    mixer[AppColorId::BadgeCargoDot] = Color::rgb(0xF43F5E);

    // Local — Slate
    mixer[AppColorId::BadgeLocalBg] = Color::rgb(0x64748B).withAlpha(dark ? 0.22 : 0.14);
    mixer[AppColorId::BadgeLocalText] = dark ? Color::rgb(0xCBD5E1) : Color::rgb(0x475569);
    mixer[AppColorId::BadgeLocalBorder] = Color::rgb(0x64748B).withAlpha(0.28);
    mixer[AppColorId::BadgeLocalDot] = Color::rgb(0x64748B);
}

void registerGlyphs()
{
    Icon::registerGlyph(
        "app-trash",
        R"(<svg viewBox="0 0 24 24" fill="none" stroke="black" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><polyline points="3 6 5 6 21 6"/><path d="M19 6v14a2 2 0 0 1-2 2H7a2 2 0 0 1-2-2V6m3 0V4a2 2 0 0 1 2-2h4a2 2 0 0 1 2 2v2"/><line x1="10" y1="11" x2="10" y2="17"/><line x1="14" y1="11" x2="14" y2="17"/></svg>)");

    Icon::registerGlyph(
        "app-arrow-down",
        R"(<svg viewBox="0 0 24 24" fill="none" stroke="black" stroke-width="2.2" stroke-linecap="round" stroke-linejoin="round"><path d="M12 5v14M19 12l-7 7-7-7"/></svg>)");

    Icon::registerGlyph(
        "app-arrow-up",
        R"(<svg viewBox="0 0 24 24" fill="none" stroke="black" stroke-width="2.2" stroke-linecap="round" stroke-linejoin="round"><path d="M12 19V5M5 12l7-7 7 7"/></svg>)");

    Icon::registerGlyph(
        "app-sun",
        R"(<svg viewBox="0 0 24 24" fill="none" stroke="black" stroke-width="2.1" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="4.5"/><line x1="12" y1="2" x2="12" y2="4"/><line x1="12" y1="20" x2="12" y2="22"/><line x1="4.93" y1="4.93" x2="6.34" y2="6.34"/><line x1="17.66" y1="17.66" x2="19.07" y2="19.07"/><line x1="2" y1="12" x2="4" y2="12"/><line x1="20" y1="12" x2="22" y2="12"/><line x1="4.93" y1="19.07" x2="6.34" y2="17.66"/><line x1="17.66" y1="6.34" x2="19.07" y2="4.93"/></svg>)");

    Icon::registerGlyph(
        "app-moon",
        R"(<svg viewBox="0 0 24 24" fill="none" stroke="black" stroke-width="2.1" stroke-linecap="round" stroke-linejoin="round"><path d="M21 12.79A9 9 0 1 1 11.21 3 7 7 0 0 0 21 12.79z"/></svg>)");

    Icon::registerGlyph(
        "app-package",
        R"(<svg viewBox="0 0 24 24" fill="none" stroke="black" stroke-width="1.9" stroke-linecap="round" stroke-linejoin="round"><path d="M21 16V8a2 2 0 0 0-1-1.73l-7-4a2 2 0 0 0-2 0l-7 4A2 2 0 0 0 3 8v8a2 2 0 0 0 1 1.73l7 4a2 2 0 0 0 2 0l7-4A2 2 0 0 0 21 16z"/><polyline points="3.27 6.96 12 12.01 20.73 6.96"/><line x1="12" y1="22.08" x2="12" y2="12"/></svg>)");
}

} // namespace

void registerAppColorsAndGlyphs()
{
    static bool registered = false;
    if (registered)
        return;
    registered = true;
    ColorProvider::addMixer(mixAppColors);
    registerGlyphs();
}

BadgeColors badgeColorsFor(PackageManager manager, bool selected)
{
    if (selected) {
        return {
            Color::rgb(0xFFFFFF).withAlpha(0.22),
            Color::rgb(0xFFFFFF),
            Color::rgb(0xFFFFFF).withAlpha(0.32),
            Color::rgb(0xFFFFFF),
        };
    }

    const ColorProvider& cp = ColorProvider::current();
    switch (manager) {
    case PackageManager::Apt:
        return {cp.get(AppColorId::BadgeAptBg), cp.get(AppColorId::BadgeAptText),
                cp.get(AppColorId::BadgeAptBorder), cp.get(AppColorId::BadgeAptDot)};
    case PackageManager::Flatpak:
        return {cp.get(AppColorId::BadgeFlatpakBg), cp.get(AppColorId::BadgeFlatpakText),
                cp.get(AppColorId::BadgeFlatpakBorder), cp.get(AppColorId::BadgeFlatpakDot)};
    case PackageManager::Snap:
        return {cp.get(AppColorId::BadgeSnapBg), cp.get(AppColorId::BadgeSnapText),
                cp.get(AppColorId::BadgeSnapBorder), cp.get(AppColorId::BadgeSnapDot)};
    case PackageManager::AppImage:
        return {cp.get(AppColorId::BadgeAppImageBg), cp.get(AppColorId::BadgeAppImageText),
                cp.get(AppColorId::BadgeAppImageBorder), cp.get(AppColorId::BadgeAppImageDot)};
    case PackageManager::Cargo:
        return {cp.get(AppColorId::BadgeCargoBg), cp.get(AppColorId::BadgeCargoText),
                cp.get(AppColorId::BadgeCargoBorder), cp.get(AppColorId::BadgeCargoDot)};
    case PackageManager::Local:
    case PackageManager::All:
    default:
        return {cp.get(AppColorId::BadgeLocalBg), cp.get(AppColorId::BadgeLocalText),
                cp.get(AppColorId::BadgeLocalBorder), cp.get(AppColorId::BadgeLocalDot)};
    }
}

} // namespace cutefish_apps
