// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <functional>
#include <optional>
#include <string>

#include "ui/color_mixer.h"
#include "ui/view.h"

namespace cutefish::ui {
class BusyIndicator;
class Icon;
class Label;
}

namespace cutefish_apps {

class PillButton : public cutefish::ui::View
{
public:
    enum class Style {
        Secondary,
        Destructive,
        IconOnly,
    };

    explicit PillButton(std::string text = {}, Style style = Style::Secondary);

    void setText(std::string text);
    void setGlyph(std::string glyph, double size = 14);
    void setGlyphColor(std::optional<cutefish::ui::ColorRecipe> color);
    void setBusy(bool busy);
    void setStyle(Style style);
    void setFixedWidth(double width);

    cutefish::ui::SizeF sizeHint() const override;
    cutefish::ui::RectF visualRect() const override;
    bool acceptsPointer() const override { return true; }
    bool acceptsFocus() const override { return true; }
    cutefish::ui::CursorShape cursorShape() const override
    {
        return isEnabled() ? cutefish::ui::CursorShape::Pointer : cutefish::ui::CursorShape::Default;
    }

    std::function<void()> onClicked;

protected:
    void layout() override;
    void paint(cutefish::ui::Painter& painter) override;
    void enabledChanged() override;
    void pointerEnter() override;
    void pointerLeave() override;
    void pointerPress(const cutefish::ui::PointerEvent& event) override;
    void pointerRelease(const cutefish::ui::PointerEvent& event) override;
    bool keyPress(const cutefish::ui::KeyEvent& event) override;
    bool keyRelease(const cutefish::ui::KeyEvent& event) override;

private:
    void updateAppearance();

    Style m_style;
    cutefish::ui::Icon* m_icon;
    cutefish::ui::BusyIndicator* m_busyIndicator;
    cutefish::ui::Label* m_label;
    std::optional<cutefish::ui::ColorRecipe> m_customGlyphColor;
    double m_fixedWidth = -1;
    bool m_hasGlyph = false;
    bool m_busy = false;
    bool m_hovered = false;
    bool m_pressed = false;
};

enum class MasterCheckState {
    Unchecked,
    Checked,
    Mixed,
};

class MasterCheckBox : public cutefish::ui::View
{
public:
    MasterCheckBox();

    void setState(MasterCheckState state);
    MasterCheckState state() const { return m_state; }
    void setOnHighlight(bool onHighlight);

    cutefish::ui::SizeF sizeHint() const override { return {17, 17}; }
    bool acceptsPointer() const override { return true; }
    cutefish::ui::CursorShape cursorShape() const override { return cutefish::ui::CursorShape::Pointer; }

    std::function<void(bool checked)> onToggled;

protected:
    void paint(cutefish::ui::Painter& painter) override;
    void pointerEnter() override;
    void pointerLeave() override;
    void pointerPress(const cutefish::ui::PointerEvent& event) override;
    void pointerRelease(const cutefish::ui::PointerEvent& event) override;

private:
    MasterCheckState m_state = MasterCheckState::Unchecked;
    bool m_onHighlight = false;
    bool m_hovered = false;
    bool m_pressed = false;
};

} // namespace cutefish_apps
