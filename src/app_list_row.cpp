// SPDX-License-Identifier: BSD-3-Clause

#include "app_list_row.h"

#include <algorithm>

#include "pill_button.h"
#include "ui/color_id.h"
#include "ui/color_provider.h"
#include "ui/icon_image.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "ui/theme.h"
#include "ui_theme_colors.h"

namespace cutefish_apps {

using namespace cutefish::ui;

AppListRow::AppListRow()
{
    m_check = addChild<MasterCheckBox>();
    m_check->onToggled = [this](bool checked) {
        if (onToggleCheck && !m_appId.empty())
            onToggleCheck(m_appId, checked);
    };

    m_icon = addChild<IconImage>("", 32);
    m_icon->setFallbackName("application-x-executable");

    m_nameLabel = addChild<Label>();
    m_nameLabel->setFontSize(13.0);
    m_nameLabel->setWeight(500);
    m_nameLabel->setElide(Label::Elide::Right);

    m_subtitleLabel = addChild<Label>();
    m_subtitleLabel->setFontSize(11.0);
    m_subtitleLabel->setElide(Label::Elide::Right);

    m_sizeLabel = addChild<Label>();
    m_sizeLabel->setFontSize(12.0);
    m_sizeLabel->setWeight(400);
    m_sizeLabel->setFontFeatures({{"tnum", 1}});
    m_sizeLabel->setTextAlignment(Label::TextAlignment::Right);
    m_sizeLabel->setVerticallyCentered(true);

    m_dateLabel = addChild<Label>();
    m_dateLabel->setFontSize(12.0);
    m_dateLabel->setFontFeatures({{"tnum", 1}});
    m_dateLabel->setTextAlignment(Label::TextAlignment::Right);
    m_dateLabel->setVerticallyCentered(true);

    m_badgeLabel = addChild<Label>();
    m_badgeLabel->setFontSize(11.0);
    m_badgeLabel->setWeight(600);
    m_badgeLabel->setVerticallyCentered(true);
}

void AppListRow::bind(const InstalledApp& app, bool selected, bool checked, bool alternate)
{
    m_appId = app.id;
    m_manager = app.manager;
    m_selected = selected;
    m_alternate = alternate;

    m_check->setState(checked ? MasterCheckState::Checked : MasterCheckState::Unchecked);
    m_check->setOnHighlight(selected);

    m_icon->setName(app.iconName.empty() ? "application-x-executable" : app.iconName);

    m_nameLabel->setText(app.name);
    std::string subtitle = app.packageName;
    if (!app.version.empty() && app.version != "—")
        subtitle += " · v" + app.version;
    m_subtitleLabel->setText(std::move(subtitle));

    m_sizeLabel->setText(formatSize(app.sizeBytes));
    m_dateLabel->setText(formatDate(app.installTimestamp));
    m_badgeLabel->setText(packageManagerName(app.manager));

    const BadgeColors badge = badgeColorsFor(app.manager, selected);
    if (selected) {
        m_nameLabel->setColor(ColorId::HighlightedText);
        m_subtitleLabel->setColor(withAlpha(ColorId::HighlightedText, 0.80));
        m_sizeLabel->setColor(withAlpha(ColorId::HighlightedText, 0.92));
        m_dateLabel->setColor(withAlpha(ColorId::HighlightedText, 0.85));
    } else {
        m_nameLabel->setColor(ColorId::Text);
        m_subtitleLabel->setColor(ColorId::DisabledText);
        m_sizeLabel->setColor(ColorId::DisabledText);
        m_dateLabel->setColor(ColorId::DisabledText);
    }
    m_badgeLabel->setColor(badge.text);

    requestLayout();
    requestPaint();
}

void AppListRow::layout()
{
    const RectF r = localRect();
    const double padX = 10.0;

    m_check->setGeometry({padX + (kCheckColWidth - 17.0) * 0.5, (r.height - 17.0) * 0.5, 17.0, 17.0});

    const double rightEdge = r.width - padX;
    const double badgeX = rightEdge - kBadgeColWidth;
    const double dateX = badgeX - kDateColWidth;
    const double sizeX = dateX - kSizeColWidth;

    const double nameStartX = padX + kCheckColWidth + 4.0;
    m_icon->setGeometry({nameStartX, (r.height - 32.0) * 0.5, 32.0, 32.0});

    const double textX = nameStartX + 42.0;
    const double textW = std::max(40.0, sizeX - textX - 10.0);
    const double nameH = m_nameLabel->sizeHint().height;
    const double subH = m_subtitleLabel->sizeHint().height;
    const double totalTextH = nameH + 1.0 + subH;
    const double textTop = (r.height - totalTextH) * 0.5;
    m_nameLabel->setGeometry({textX, textTop, textW, nameH});
    m_subtitleLabel->setGeometry({textX, textTop + nameH + 1.0, textW, subH});

    m_sizeLabel->setGeometry({sizeX, 0, kSizeColWidth - 10.0, r.height});
    m_dateLabel->setGeometry({dateX, 0, kDateColWidth - 10.0, r.height});

    const double badgeTextW = m_badgeLabel->sizeHint().width;
    const double pillW = std::min(kBadgeColWidth - 4.0, badgeTextW + 28.0);
    const double pillX = rightEdge - pillW;
    m_badgeLabel->setGeometry({pillX + 18.0, 0, std::max(10.0, pillW - 26.0), r.height});
}

void AppListRow::paint(Painter& painter)
{
    const RectF r = localRect();
    const ColorProvider& cp = ColorProvider::current();
    const double rowRadius = Theme::current().smallRadius;

    // Native Cutefish Files zebra striping + rounded row highlight
    if (m_selected) {
        painter.fillRoundedRect(r, rowRadius, cp.get(ColorId::Highlight));
    } else if (m_hovered) {
        painter.fillRoundedRect(r, rowRadius, cp.get(AppColorId::RowHoverBackground));
    } else if (m_alternate) {
        const Color alt = cp.darkMode() ? cp.get(ColorId::AlternateBackground).withAlpha(0.45)
                                        : cp.get(ColorId::AlternateBackground);
        painter.fillRoundedRect(r, rowRadius, alt);
    }

    // Badge pill background + dot
    const BadgeColors badge = badgeColorsFor(m_manager, m_selected);
    const double padX = 10.0;
    const double rightEdge = r.width - padX;
    const double badgeTextW = m_badgeLabel->sizeHint().width;
    const double pillW = std::min(kBadgeColWidth - 4.0, badgeTextW + 28.0);
    const double pillH = 22.0;
    const double pillX = rightEdge - pillW;
    const double pillY = (r.height - pillH) * 0.5;
    const RectF pillRect{pillX, pillY, pillW, pillH};

    painter.drawRoundedRect(pillRect, {pillH * 0.5, 0, Corners::Circular}, badge.bg, 1.0, badge.border);
    painter.fillEllipse({pillX + 8.5, pillY + (pillH - 6.0) * 0.5, 6.0, 6.0}, badge.dot);
}

void AppListRow::pointerEnter()
{
    m_hovered = true;
    requestPaint();
}

void AppListRow::pointerLeave()
{
    m_hovered = false;
    m_pressed = false;
    requestPaint();
}

void AppListRow::pointerPress(const PointerEvent& event)
{
    if (event.button == MouseButton::Left) {
        m_pressed = true;
    } else if (event.button == MouseButton::Right && onContextMenu && !m_appId.empty()) {
        if (onSelect)
            onSelect(m_appId);
        onContextMenu(m_appId, mapToWindow(event.position));
    }
}

void AppListRow::pointerRelease(const PointerEvent& event)
{
    if (event.button != MouseButton::Left)
        return;
    const bool trigger = m_pressed && localRect().contains(event.position);
    m_pressed = false;
    if (trigger && onSelect && !m_appId.empty())
        onSelect(m_appId);
}

} // namespace cutefish_apps
