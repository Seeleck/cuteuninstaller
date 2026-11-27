// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "app_entry.h"
#include "ui/view.h"

namespace cutefish::ui {
class Icon;
class Label;
class ScrollView;
}

namespace cutefish_apps {

class PillButton;

class DetailPanel : public cutefish::ui::View
{
public:
    DetailPanel();

    void setApp(std::optional<InstalledApp> app);
    void setApps(std::vector<InstalledApp> apps);
    void setBusy(bool busy);
    void retranslateUi();

    std::function<void(const InstalledApp& app)> onUninstallRequested;
    std::function<void(const std::vector<InstalledApp>& apps)> onUninstallMultipleRequested;

protected:
    void layout() override;
    void paint(cutefish::ui::Painter& painter) override;

private:
    class ContentView;

    std::vector<InstalledApp> m_apps;
    bool m_busy = false;

    cutefish::ui::ScrollView* m_scrollView;
    ContentView* m_content;
    cutefish::ui::View* m_footerBar;
    PillButton* m_deleteBtn;

    // Empty state
    cutefish::ui::Icon* m_emptyIcon;
    cutefish::ui::Label* m_emptyLabel;
};

} // namespace cutefish_apps
