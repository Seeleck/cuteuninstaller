// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <memory>
#include <string>
#include <unordered_set>
#include <vector>

#include "app_entry.h"
#include "base/signal.h"
#include "base/thread_pool.h"
#include "package_uninstaller.h"
#include "ui/window.h"

namespace cutefish::ui {
class AboutDialog;
class ComboBox;
class ConfirmDialog;
class HeaderBackdrop;
class Label;
class ListView;
class Menu;
class SearchField;
class Toast;
class View;
class WindowHeader;
}

namespace cutefish_apps {

class DetailPanel;
class MasterCheckBox;
class PillButton;

class MainWindow
{
public:
    MainWindow();
    ~MainWindow();

    cutefish::ui::Window& window() { return m_window; }
    void show();
    void refreshApps(bool notifyToast = false);
    void retranslateUi();
    void scrollListTo(double y);
    void checkFirstAppsForTest(size_t count);
    void showAboutDialog();
    cutefish::ui::Window* aboutWindowForTest() const;
    bool isScanning() const { return m_scanning; }
    size_t visibleCount() const { return m_visibleApps.size(); }

private:
    class RootView;
    class ColumnHeaderView;
    class DetailSplitDivider;
    class EmptyStateView;

    void buildUi();
    void buildMainMenu();
    void showRowContextMenu(const std::string& appId, cutefish::ui::PointF windowPos);
    void applyFilterAndSort();
    void updateSelectionAndSummary();
    void updateBulkDeleteButton();
    void updateMasterCheckBox();
    void toggleSort(SortField field);
    void toggleSortDirection();
    void selectAllVisible();
    void deselectAll();
    void resetFilters();

    void confirmUninstallApps(std::vector<InstalledApp> targets);
    void executeUninstall(std::vector<InstalledApp> targets);

    cutefish::ui::Window m_window;
    std::unique_ptr<cutefish::ui::Toast> m_toast;
    std::unique_ptr<cutefish::ui::ConfirmDialog> m_confirmDialog;
    std::unique_ptr<cutefish::ui::AboutDialog> m_aboutDialog;
    std::unique_ptr<cutefish::ui::Menu> m_mainMenu;
    std::unique_ptr<cutefish::ui::Menu> m_contextMenu;
    cutefish::base::Subscription m_themeChangedSub;
    cutefish::base::Subscription m_languageChangedSub;

    // Data & state
    std::vector<InstalledApp> m_allApps;
    std::vector<InstalledApp> m_visibleApps;
    std::unordered_set<std::string> m_checkedIds;
    std::string m_selectedAppId;

    PackageManager m_filterManager = PackageManager::All;
    SortField m_sortField = SortField::Size;
    bool m_sortAscending = false;
    std::string m_searchQuery;
    bool m_scanning = false;
    bool m_uninstalling = false;
    bool m_pendingToastAfterScan = false;
    double m_detailWidth = 360.0;

    cutefish::base::Job m_scanJob;
    PackageUninstaller m_uninstaller;

    // Header widgets
    cutefish::ui::WindowHeader* m_header = nullptr;
    cutefish::ui::Label* m_titleLabel = nullptr;
    PillButton* m_bulkDeleteBtn = nullptr;
    PillButton* m_refreshBtn = nullptr;
    cutefish::ui::ComboBox* m_managerCombo = nullptr;
    cutefish::ui::ComboBox* m_sortCombo = nullptr;
    cutefish::ui::SearchField* m_searchField = nullptr;

    // Body widgets
    RootView* m_rootView = nullptr;
    cutefish::ui::ListView* m_listView = nullptr;
    cutefish::ui::HeaderBackdrop* m_topBackdrop = nullptr;
    cutefish::ui::HeaderBackdrop* m_bottomBackdrop = nullptr;
    ColumnHeaderView* m_colHeader = nullptr;
    MasterCheckBox* m_masterCheck = nullptr;
    EmptyStateView* m_emptyState = nullptr;
    cutefish::ui::View* m_footerView = nullptr;
    cutefish::ui::Label* m_footerCountLabel = nullptr;
    cutefish::ui::Label* m_footerSizeLabel = nullptr;
    DetailSplitDivider* m_divider = nullptr;
    DetailPanel* m_detailPanel = nullptr;
};

} // namespace cutefish_apps
