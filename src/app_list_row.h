// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <functional>
#include <string>

#include "app_entry.h"
#include "ui/view.h"

namespace cutefish::ui {
class IconImage;
class Label;
}

namespace cutefish_apps {

class MasterCheckBox;

class AppListRow : public cutefish::ui::View
{
public:
    static constexpr double kCheckColWidth = 38.0;
    static constexpr double kSizeColWidth = 88.0;
    static constexpr double kDateColWidth = 104.0;
    static constexpr double kBadgeColWidth = 98.0;

    AppListRow();

    void bind(const InstalledApp& app, bool selected, bool checked, bool alternate);

    bool acceptsPointer() const override { return true; }

    std::function<void(const std::string& id)> onSelect;
    std::function<void(const std::string& id, bool checked)> onToggleCheck;
    std::function<void(const std::string& id, cutefish::ui::PointF windowPos)> onContextMenu;

protected:
    void layout() override;
    void paint(cutefish::ui::Painter& painter) override;
    void pointerEnter() override;
    void pointerLeave() override;
    void pointerPress(const cutefish::ui::PointerEvent& event) override;
    void pointerRelease(const cutefish::ui::PointerEvent& event) override;

private:
    std::string m_appId;
    PackageManager m_manager = PackageManager::Apt;
    bool m_selected = false;
    bool m_alternate = false;
    bool m_hovered = false;
    bool m_pressed = false;

    MasterCheckBox* m_check;
    cutefish::ui::IconImage* m_icon;
    cutefish::ui::Label* m_nameLabel;
    cutefish::ui::Label* m_subtitleLabel;
    cutefish::ui::Label* m_sizeLabel;
    cutefish::ui::Label* m_dateLabel;
    cutefish::ui::Label* m_badgeLabel;
};

} // namespace cutefish_apps
