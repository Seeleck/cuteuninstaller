// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstdint>

#include "app_entry.h"
#include "ui/color_id.h"
#include "ui/geometry.h"

namespace cutefish_apps {

enum class AppColorId : uint16_t {
    SurfaceCard = uint16_t(cutefish::ui::ColorId::ApplicationFirst),
    SurfaceCardBorder,
    DetailPanelBackground,
    RowHoverBackground,
    HeaderBarBackground,
    SecondaryText,
    DestructiveSolid,
    DestructiveSolidHover,
    DestructiveSolidPressed,

    BadgeAptBg,
    BadgeAptText,
    BadgeAptBorder,
    BadgeAptDot,

    BadgeFlatpakBg,
    BadgeFlatpakText,
    BadgeFlatpakBorder,
    BadgeFlatpakDot,

    BadgeSnapBg,
    BadgeSnapText,
    BadgeSnapBorder,
    BadgeSnapDot,

    BadgeAppImageBg,
    BadgeAppImageText,
    BadgeAppImageBorder,
    BadgeAppImageDot,

    BadgeCargoBg,
    BadgeCargoText,
    BadgeCargoBorder,
    BadgeCargoDot,

    BadgeLocalBg,
    BadgeLocalText,
    BadgeLocalBorder,
    BadgeLocalDot,
};

struct BadgeColors
{
    cutefish::ui::Color bg;
    cutefish::ui::Color text;
    cutefish::ui::Color border;
    cutefish::ui::Color dot;
};

void registerAppColorsAndGlyphs();
BadgeColors badgeColorsFor(PackageManager manager, bool selected = false);

} // namespace cutefish_apps
