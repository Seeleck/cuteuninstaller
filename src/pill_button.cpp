// SPDX-License-Identifier: BSD-3-Clause

#include "pill_button.h"

#include <algorithm>

#include "ui/color_id.h"
#include "ui/color_provider.h"
#include "ui/icon.h"
#include "ui/keys.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "ui/progress_bar.h"
#include "ui/theme.h"
#include "ui/window_controls.h"
#include "ui_theme_colors.h"

namespace cutefish_apps {

using namespace cutefish::ui;

PillButton::PillButton(std::string text, Style style)
    : m_style(style)
{
    m_icon = addChild<Icon>("", 14);
    m_icon->setVisible(false);

    m_busyIndicator = addChild<BusyIndicator>();
    m_busyIndicator->setRunning(false);
    m_busyIndicator->setVisible(false);

    m_label = addChild<Label>(std::move(text));
    m_label->setFontSize(12.5);
    m_label->setWeight(500);
    m_label->setVerticallyCentered(true);
    m_label->setFadesWhenDisabled(false);

    updateAppearance();
}

void PillButton::setText(std::string text)
{
    m_label->setText(std::move(text));
    m_label->setVisible(!m_label->text().empty() && m_style != Style::IconOnly);
    requestLayout();
    requestPaint();
}

void PillButton::setGlyph(std::string glyph, double size)
{
    m_hasGlyph = !glyph.empty();
    m_icon->setIconName(std::move(glyph));
    m_icon->setSize(size);
    m_icon->setVisible(m_hasGlyph && !m_busy);
    requestLayout();
    requestPaint();
}

void PillButton::setGlyphColor(std::optional<ColorRecipe> color)
{
    m_customGlyphColor = std::move(color);
    updateAppearance();
}

void PillButton::setBusy(bool busy)
{
    if (m_busy == busy)
        return;
    m_busy = busy;
    m_busyIndicator->setRunning(busy);
    m_busyIndicator->setVisible(busy);
    m_icon->setVisible(m_hasGlyph && !busy);
    updateAppearance();
    requestLayout();
    requestPaint();
}

void PillButton::setStyle(Style style)
{
    if (m_style == style)
        return;
    m_style = style;
    m_label->setVisible(!m_label->text().empty() && m_style != Style::IconOnly);
    updateAppearance();
    requestLayout();
    requestPaint();
}

void PillButton::setFixedWidth(double width)
{
    m_fixedWidth = width;
    requestLayout();
}

void PillButton::updateAppearance()
{
    if (m_style == Style::Destructive) {
        if (isEnabled()) {
            m_label->setWeight(600);
            m_label->setColor(ColorId::DestructiveAction);
            m_icon->setColor(ColorId::DestructiveAction);
            m_busyIndicator->setColor(ColorProvider::current().get(ColorId::DestructiveAction));
        } else {
            m_label->setWeight(500);
            m_label->setColor(ColorId::DisabledText);
            m_icon->setColor(ColorId::DisabledText);
            m_busyIndicator->setColor(ColorProvider::current().get(ColorId::DisabledText));
        }
    } else {
        m_label->setWeight(500);
        m_label->setColor(isEnabled() ? ColorRecipe(ColorId::Text) : ColorRecipe(ColorId::DisabledText));
        if (m_customGlyphColor && isEnabled()) {
            m_icon->setColor(*m_customGlyphColor);
            m_busyIndicator->setColor(m_customGlyphColor->resolve());
        } else {
            m_icon->setColor(isEnabled() ? ColorRecipe(ColorId::Text) : ColorRecipe(ColorId::DisabledText));
            m_busyIndicator->setColor(ColorProvider::current().get(ColorId::Highlight));
        }
    }
}

RectF PillButton::visualRect() const
{
    return localRect().adjusted(-window_controls::kShadowMargin, -window_controls::kShadowMargin,
                                 window_controls::kShadowMargin, window_controls::kShadowMargin);
}

SizeF PillButton::sizeHint() const
{
    if (m_style == Style::IconOnly)
        return {30, 30};

    double width = 24;
    if (m_hasGlyph || m_busy)
        width += 15 + (m_label->text().empty() ? 0 : 6);
    if (!m_label->text().empty())
        width += m_label->sizeHint().width;
    if (m_fixedWidth > 0)
        width = m_fixedWidth;
    return {width, 30};
}

void PillButton::layout()
{
    const RectF r = localRect();
    const bool showIcon = m_hasGlyph && !m_busy;
    const bool showBusy = m_busy;
    const bool showText = m_style != Style::IconOnly && !m_label->text().empty();

    const double iconW = (showIcon || showBusy) ? 14.0 : 0.0;
    const double gap = ((showIcon || showBusy) && showText) ? 6.0 : 0.0;
    const double textW = showText ? std::min(m_label->sizeHint().width, std::max(0.0, r.width - 20 - iconW - gap)) : 0.0;
    const double totalW = iconW + gap + textW;
    double x = std::max(8.0, (r.width - totalW) * 0.5);

    if (showIcon) {
        const SizeF isz = m_icon->sizeHint();
        m_icon->setGeometry({x, (r.height - isz.height) * 0.5, isz.width, isz.height});
    }
    if (showBusy) {
        m_busyIndicator->setGeometry({x - 1, (r.height - 16) * 0.5, 16, 16});
    }
    if (showText) {
        const double lx = x + iconW + gap;
        m_label->setGeometry({lx, 0, std::max(0.0, r.width - lx - 8), r.height});
    }
}

void PillButton::paint(Painter& painter)
{
    const RectF r = localRect();
    const double radius = r.height * 0.5;
    const ColorProvider& cp = ColorProvider::current();
    const bool dark = cp.darkMode();

    // Native Cutefish glass plate base (same plate + shadow as window controls & HeaderButtonGroup)
    window_controls::paintGroupPlate(painter, r, dark);

    if (m_style == Style::Destructive) {
        if (isEnabled()) {
            const Color red = cp.get(ColorId::DestructiveAction);
            const double fillAlpha = dark ? (m_pressed ? 0.34 : (m_hovered ? 0.26 : 0.18))
                                          : (m_pressed ? 0.24 : (m_hovered ? 0.17 : 0.11));
            const double borderAlpha = dark ? (m_hovered ? 0.55 : 0.40) : (m_hovered ? 0.45 : 0.30);
            painter.drawRoundedRect(r, {radius, 0, Corners::Circular}, red.withAlpha(fillAlpha), 1.0,
                                    red.withAlpha(borderAlpha));
        } else if (m_hovered) {
            const Color tint = dark ? Color::rgb(0xFFFFFF).withAlpha(0.06) : Color::rgb(0x000000).withAlpha(0.04);
            painter.fillRoundedRect(r, radius, tint);
        }
        return;
    }

    if (isEnabled() && (m_pressed || m_hovered)) {
        const double alpha = dark ? (m_pressed ? 0.08 : 0.14) : (m_pressed ? 0.16 : 0.08);
        const Color overlay = dark ? Color::rgb(0xFFFFFF).withAlpha(alpha) : Color::rgb(0x000000).withAlpha(alpha);
        painter.fillRoundedRect(r, radius, overlay);
    }
}

void PillButton::enabledChanged()
{
    updateAppearance();
    requestPaint();
}

void PillButton::pointerEnter()
{
    m_hovered = true;
    requestPaint();
}

void PillButton::pointerLeave()
{
    m_hovered = false;
    m_pressed = false;
    requestPaint();
}

void PillButton::pointerPress(const PointerEvent& event)
{
    if (event.button == MouseButton::Left && isEnabled()) {
        m_pressed = true;
        requestPaint();
    }
}

void PillButton::pointerRelease(const PointerEvent& event)
{
    if (event.button != MouseButton::Left)
        return;
    const bool inside = localRect().contains(event.position);
    const bool trigger = m_pressed && inside && isEnabled();
    m_pressed = false;
    requestPaint();
    if (trigger && onClicked)
        onClicked();
}

bool PillButton::keyPress(const KeyEvent& event)
{
    if (!isEnabled())
        return false;
    if (event.key == key::Space || event.key == key::Return || event.key == key::KeypadEnter) {
        m_pressed = true;
        requestPaint();
        return true;
    }
    return false;
}

bool PillButton::keyRelease(const KeyEvent& event)
{
    if (!isEnabled())
        return false;
    if ((event.key == key::Space || event.key == key::Return || event.key == key::KeypadEnter) && m_pressed) {
        m_pressed = false;
        requestPaint();
        if (onClicked)
            onClicked();
        return true;
    }
    return false;
}

// --- MasterCheckBox ---

MasterCheckBox::MasterCheckBox() = default;

void MasterCheckBox::setState(MasterCheckState state)
{
    if (m_state == state)
        return;
    m_state = state;
    requestPaint();
}

void MasterCheckBox::setOnHighlight(bool onHighlight)
{
    if (m_onHighlight == onHighlight)
        return;
    m_onHighlight = onHighlight;
    requestPaint();
}

void MasterCheckBox::paint(Painter& painter)
{
    const RectF r = localRect();
    const ColorProvider& cp = ColorProvider::current();
    const bool active = m_state != MasterCheckState::Unchecked;

    const Color accent = cp.get(ColorId::Highlight);
    Color fill;
    Color border;
    Color mark;

    if (m_onHighlight) {
        fill = active ? Color::rgb(0xFFFFFF) : (m_hovered ? Color::rgb(0xFFFFFF).withAlpha(0.18) : Color{0, 0, 0, 0});
        border = active ? Color::rgb(0xFFFFFF) : Color::rgb(0xFFFFFF).withAlpha(0.75);
        mark = accent;
    } else {
        fill = active
                   ? (m_pressed ? accent.darker(1.1) : cp.get(ColorId::ToggleBackgroundChecked))
                   : (m_hovered ? cp.get(ColorId::ButtonBackgroundHovered) : cp.get(ColorId::ToggleBackground));
        border = active
                     ? cp.get(ColorId::ToggleBorderChecked)
                     : (m_hovered ? accent : cp.get(ColorId::ToggleBorder));
        mark = cp.get(ColorId::ToggleMark);
    }

    painter.drawRoundedRect(r, {5.0, 0, Corners::Circular}, fill, 1.5, border);

    if (m_state == MasterCheckState::Checked) {
        painter.drawLine({r.x + 4.0, r.y + 8.8}, {r.x + 7.2, r.y + 12.0}, mark, 2.0);
        painter.drawLine({r.x + 7.2, r.y + 12.0}, {r.x + 13.0, r.y + 5.2}, mark, 2.0);
    } else if (m_state == MasterCheckState::Mixed) {
        painter.drawLine({r.x + 4.2, r.y + r.height * 0.5}, {r.x + r.width - 4.2, r.y + r.height * 0.5}, mark, 2.0);
    }
}

void MasterCheckBox::pointerEnter()
{
    m_hovered = true;
    requestPaint();
}

void MasterCheckBox::pointerLeave()
{
    m_hovered = false;
    m_pressed = false;
    requestPaint();
}

void MasterCheckBox::pointerPress(const PointerEvent& event)
{
    if (event.button == MouseButton::Left) {
        m_pressed = true;
        requestPaint();
    }
}

void MasterCheckBox::pointerRelease(const PointerEvent& event)
{
    if (event.button != MouseButton::Left)
        return;
    const bool inside = localRect().contains(event.position);
    const bool trigger = m_pressed && inside;
    m_pressed = false;
    requestPaint();
    if (trigger && onToggled) {
        const bool nextChecked = (m_state != MasterCheckState::Checked);
        onToggled(nextChecked);
    }
}

} // namespace cutefish_apps
