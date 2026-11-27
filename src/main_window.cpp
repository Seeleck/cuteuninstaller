// SPDX-License-Identifier: BSD-3-Clause

#include "main_window.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <filesystem>

#include "app_list_row.h"
#include "base/i18n.h"
#include "base/locale.h"
#include "base/paths.h"
#include "base/process.h"
#include "base/strings.h"
#include "detail_panel.h"
#include "package_scanner.h"
#include "pill_button.h"
#include "ui/about_dialog.h"
#include "ui/application.h"
#include "ui/clipboard.h"
#include "ui/color_id.h"
#include "ui/color_provider.h"
#include "ui/combo_box.h"
#include "ui/dialog_window.h"
#include "ui/header_backdrop.h"
#include "ui/icon.h"
#include "ui/keys.h"
#include "ui/label.h"
#include "ui/layout.h"
#include "ui/list_view.h"
#include "ui/menu.h"
#include "ui/painter.h"
#include "ui/search_field.h"
#include "ui/theme.h"
#include "ui/toast.h"
#include "ui/window_controls.h"
#include "ui/window_header.h"
#include "ui_theme_colors.h"

namespace fs = std::filesystem;

namespace cutefish_apps {

using namespace cutefish::ui;
using cutefish::i18n::format;
using cutefish::i18n::tr;
using cutefish::i18n::trn;

namespace {

bool containsCaseInsensitive(std::string_view haystack, std::string_view needle)
{
    if (needle.empty())
        return true;
    return cutefish::base::strings::contains(haystack, needle, cutefish::base::strings::CaseSensitivity::Insensitive);
}

LayoutHints centeredHints(double width = -1, double height = -1)
{
    LayoutHints hints;
    hints.alignment = Alignment::Center;
    hints.preferredWidth = width;
    hints.preferredHeight = height;
    return hints;
}

std::string resolveAppIconPath()
{
    std::error_code ec;
#ifdef CUTEFISH_APPS_INSTALLED_ICON_PATH
    if (fs::exists(CUTEFISH_APPS_INSTALLED_ICON_PATH, ec))
        return CUTEFISH_APPS_INSTALLED_ICON_PATH;
#endif
#ifdef CUTEFISH_APPS_ICON_PATH
    if (fs::exists(CUTEFISH_APPS_ICON_PATH, ec))
        return CUTEFISH_APPS_ICON_PATH;
#endif
    return "cuteuninstaller";
}

std::string formattedBuildDate()
{
    constexpr const char* kMonths[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                       "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    const char* raw = __DATE__;
    int month = 0;
    for (int i = 0; i < 12; ++i) {
        if (std::strncmp(raw, kMonths[i], 3) == 0) {
            month = i + 1;
            break;
        }
    }
    const int day = std::atoi(raw + 4);
    const int year = std::atoi(raw + 7);
    if (month > 0 && day > 0 && year > 0) {
        cutefish::base::CalendarDate date{year, month, day};
        return cutefish::base::Locale::system().toString(date, "d MMM yyyy");
    }
    return raw;
}

class ClickableHeaderLabel : public View
{
public:
    ClickableHeaderLabel(std::string text, Label::TextAlignment align)
    {
        m_label = addChild<Label>(std::move(text));
        m_label->setFontSize(12.0);
        m_label->setWeight(500);
        m_label->setTextAlignment(align);
        m_label->setVerticallyCentered(true);
        m_label->setColor(ColorId::DisabledText);
    }

    void setText(std::string text) { m_label->setText(std::move(text)); }

    bool acceptsPointer() const override { return true; }
    CursorShape cursorShape() const override { return CursorShape::Pointer; }

    std::function<void()> onClicked;

protected:
    void layout() override { m_label->setGeometry(localRect()); }
    void pointerEnter() override { m_label->setColor(ColorId::Text); }
    void pointerLeave() override
    {
        m_pressed = false;
        m_label->setColor(ColorId::DisabledText);
    }
    void pointerPress(const PointerEvent& event) override
    {
        if (event.button == MouseButton::Left)
            m_pressed = true;
    }
    void pointerRelease(const PointerEvent& event) override
    {
        if (event.button != MouseButton::Left)
            return;
        const bool trigger = m_pressed && localRect().contains(event.position);
        m_pressed = false;
        if (trigger && onClicked)
            onClicked();
    }

private:
    Label* m_label;
    bool m_pressed = false;
};

class GlassComboBox : public ComboBox
{
public:
    using ComboBox::ComboBox;

    RectF visualRect() const override
    {
        return localRect().adjusted(-window_controls::kShadowMargin, -window_controls::kShadowMargin,
                                     window_controls::kShadowMargin, window_controls::kShadowMargin);
    }

protected:
    void paint(Painter& painter) override
    {
        const RectF r = localRect();
        const bool dark = ColorProvider::current().darkMode();
        window_controls::paintGroupPlate(painter, r, dark);

        if (isEnabled() && (m_pressed || m_hovered || isMenuOpen())) {
            const double alpha =
                dark ? (m_pressed || isMenuOpen() ? 0.08 : 0.14) : (m_pressed || isMenuOpen() ? 0.16 : 0.08);
            const Color overlay = dark ? Color::rgb(0xFFFFFF).withAlpha(alpha) : Color::rgb(0x000000).withAlpha(alpha);
            painter.fillRoundedRect(r, r.height * 0.5, overlay);
        }
    }

    void pointerEnter() override
    {
        m_hovered = true;
        ComboBox::pointerEnter();
        requestPaint();
    }

    void pointerLeave() override
    {
        m_hovered = false;
        m_pressed = false;
        ComboBox::pointerLeave();
        requestPaint();
    }

    void pointerPress(const PointerEvent& event) override
    {
        if (event.button == MouseButton::Left)
            m_pressed = true;
        ComboBox::pointerPress(event);
        requestPaint();
    }

    void pointerRelease(const PointerEvent& event) override
    {
        m_pressed = false;
        ComboBox::pointerRelease(event);
        requestPaint();
    }

private:
    bool m_hovered = false;
    bool m_pressed = false;
};

} // namespace

class MainWindow::DetailSplitDivider : public View
{
public:
    static constexpr double kWidth = 9.0;

    DetailSplitDivider(double minWidth, double maxWidth, double defaultWidth)
        : m_minWidth(minWidth)
        , m_maxWidth(maxWidth)
        , m_defaultWidth(defaultWidth)
        , m_width(defaultWidth)
    {
    }

    void setDetailWidth(double width) { m_width = width; }
    void setMaxWidth(double maxWidth) { m_maxWidth = std::max(m_minWidth, maxWidth); }

    bool acceptsPointer() const override { return true; }
    CursorShape cursorShape() const override { return CursorShape::ResizeHorizontal; }

    std::function<void(double width)> onResized;
    std::function<void(double width)> onFinished;

protected:
    void pointerPress(const PointerEvent& event) override
    {
        if (event.button != MouseButton::Left)
            return;
        if (event.clickCount == 2) {
            m_dragging = false;
            m_width = std::clamp(m_defaultWidth, m_minWidth, m_maxWidth);
            if (onFinished)
                onFinished(m_width);
            return;
        }
        m_dragging = true;
        m_startWidth = m_width;
        m_startWinX = mapToWindow(event.position).x;
    }

    void pointerMove(const PointerEvent& event) override
    {
        if (!m_dragging)
            return;
        // Dragging right (+dx) narrows the right detail panel; dragging left (-dx) widens it
        const double dx = mapToWindow(event.position).x - m_startWinX;
        const double nextWidth = std::clamp(m_startWidth - dx, m_minWidth, m_maxWidth);
        if (nextWidth != m_width) {
            m_width = nextWidth;
            if (onResized)
                onResized(m_width);
        }
    }

    void pointerRelease(const PointerEvent& event) override
    {
        if (event.button != MouseButton::Left || !m_dragging)
            return;
        m_dragging = false;
        if (onFinished)
            onFinished(m_width);
    }

private:
    double m_minWidth;
    double m_maxWidth;
    double m_defaultWidth;
    double m_width;
    bool m_dragging = false;
    double m_startWidth = 0;
    double m_startWinX = 0;
};

class MainWindow::ColumnHeaderView : public View
{
public:
    ColumnHeaderView()
    {
        m_check = addChild<MasterCheckBox>();
        m_appCol = addChild<ClickableHeaderLabel>(tr("Application"), Label::TextAlignment::Left);
        m_sizeCol = addChild<ClickableHeaderLabel>(tr("Size"), Label::TextAlignment::Right);
        m_dateCol = addChild<ClickableHeaderLabel>(tr("Installed"), Label::TextAlignment::Right);
        m_managerCol = addChild<ClickableHeaderLabel>(tr("Manager"), Label::TextAlignment::Right);
    }

    void retranslateUi()
    {
        m_appCol->setText(tr("Application"));
        m_sizeCol->setText(tr("Size"));
        m_dateCol->setText(tr("Installed"));
        m_managerCol->setText(tr("Manager"));
        requestLayout();
    }

    MasterCheckBox* checkBox() const { return m_check; }
    ClickableHeaderLabel* appCol() const { return m_appCol; }
    ClickableHeaderLabel* sizeCol() const { return m_sizeCol; }
    ClickableHeaderLabel* dateCol() const { return m_dateCol; }
    ClickableHeaderLabel* managerCol() const { return m_managerCol; }

protected:
    void layout() override
    {
        const RectF r = localRect();
        const double padX = 18.0;

        m_check->setGeometry({padX + (AppListRow::kCheckColWidth - 17.0) * 0.5, (r.height - 17.0) * 0.5, 17.0, 17.0});

        const double rightEdge = r.width - padX;
        const double badgeX = rightEdge - AppListRow::kBadgeColWidth;
        const double dateX = badgeX - AppListRow::kDateColWidth;
        const double sizeX = dateX - AppListRow::kSizeColWidth;
        const double nameStartX = padX + AppListRow::kCheckColWidth + 4.0;

        m_appCol->setGeometry({nameStartX, 0, std::max(40.0, sizeX - nameStartX - 10.0), r.height});
        m_sizeCol->setGeometry({sizeX, 0, AppListRow::kSizeColWidth - 10.0, r.height});
        m_dateCol->setGeometry({dateX, 0, AppListRow::kDateColWidth - 10.0, r.height});
        m_managerCol->setGeometry({badgeX, 0, AppListRow::kBadgeColWidth - 4.0, r.height});
    }

    void paint(Painter&) override
    {
        // Borderless transparent header bar over HeaderBackdrop
    }

private:
    MasterCheckBox* m_check;
    ClickableHeaderLabel* m_appCol;
    ClickableHeaderLabel* m_sizeCol;
    ClickableHeaderLabel* m_dateCol;
    ClickableHeaderLabel* m_managerCol;
};

class MainWindow::EmptyStateView : public View
{
public:
    EmptyStateView()
    {
        m_icon = addChild<Icon>("search", 36);
        m_icon->setColor(AppColorId::SecondaryText);

        m_title = addChild<Label>(tr("No applications found"));
        m_title->setFontSize(14.0);
        m_title->setWeight(600);
        m_title->setTextAlignment(Label::TextAlignment::Center);

        m_subtitle = addChild<Label>(tr("Try changing the package manager filter or clearing the search."));
        m_subtitle->setFontSize(12.5);
        m_subtitle->setWrap(true);
        m_subtitle->setTextAlignment(Label::TextAlignment::Center);
        m_subtitle->setColor(AppColorId::SecondaryText);

        m_resetBtn = addChild<PillButton>(tr("Reset filters"), PillButton::Style::Secondary);
        m_resetBtn->onClicked = [this]() {
            if (onReset)
                onReset();
        };
    }

    void setScanning(bool scanning)
    {
        m_lastScanning = scanning;
        m_icon->setIconName(scanning ? "refresh" : "search");
        m_title->setText(scanning ? tr("Scanning installed applications...") : tr("No applications found"));
        m_subtitle->setText(scanning ? tr("Analyzing APT, Flatpak, Snap, AppImage, and Cargo packages.")
                                     : tr("Try changing the package manager filter or clearing the search."));
        m_resetBtn->setText(tr("Reset filters"));
        m_resetBtn->setVisible(!scanning);
        requestLayout();
        requestPaint();
    }

    void retranslateUi() { setScanning(m_lastScanning); }

    std::function<void()> onReset;

protected:
    void layout() override
    {
        const RectF r = localRect();
        const double textW = std::min(320.0, std::max(120.0, r.width - 48.0));
        const double titleH = m_title->sizeHint().height;
        const double subH = m_subtitle->heightForWidth(textW);
        const SizeF btnSz = m_resetBtn->sizeHint();

        double totalH = 36.0 + 12.0 + titleH + 6.0 + subH;
        if (m_resetBtn->isVisible())
            totalH += 14.0 + btnSz.height;

        double y = (r.height - totalH) * 0.5;
        m_icon->setGeometry({(r.width - 36.0) * 0.5, y, 36.0, 36.0});
        y += 48.0;
        m_title->setGeometry({(r.width - textW) * 0.5, y, textW, titleH});
        y += titleH + 6.0;
        m_subtitle->setGeometry({(r.width - textW) * 0.5, y, textW, subH});
        y += subH + 14.0;
        if (m_resetBtn->isVisible())
            m_resetBtn->setGeometry({(r.width - btnSz.width) * 0.5, y, btnSz.width, btnSz.height});
    }

private:
    bool m_lastScanning = false;
    Icon* m_icon;
    Label* m_title;
    Label* m_subtitle;
    PillButton* m_resetBtn;
};

class MainWindow::RootView : public View
{
public:
    std::function<void(const RectF& bounds)> onLayout;
    double splitX = 0;

protected:
    void layout() override
    {
        if (onLayout)
            onLayout(localRect());
    }

    void paint(Painter& painter) override
    {
        const RectF r = localRect();
        const ColorProvider& cp = ColorProvider::current();
        const double leftW = (splitX > 0 && splitX < r.width) ? splitX : r.width;

        // Left list area uses bright SecondBackground (#FFFFFF light / #2C2C2D dark), matching Cutefish Files
        painter.fillRect({0, 0, leftW, r.height}, cp.get(ColorId::SecondBackground));

        if (splitX > 0 && splitX < r.width) {
            painter.fillRect({splitX, 0, r.width - splitX, r.height}, cp.get(ColorId::Background));
            painter.drawHorizontalLine(splitX, 47.0, r.width - splitX, cp.get(ColorId::HeaderSeparator), 1);
        }
    }
};

MainWindow::MainWindow()
{
    buildUi();
    buildMainMenu();

    m_themeChangedSub = Theme::changed().connect([this]() {
        m_listView->setBottomCornerRadius(Theme::current().windowRadius);
        m_listView->reload();
        updateSelectionAndSummary();
        updateBulkDeleteButton();
        updateMasterCheckBox();
        m_window.requestPaint();
    });

    if (Application* app = Application::instance()) {
        m_languageChangedSub = app->languageChanged.connect([this]() { retranslateUi(); });
    }

    m_uninstaller.onProgress = [this](const std::string& statusText) {
        if (m_toast)
            m_toast->show(statusText, Toast::Short);
    };

    m_uninstaller.onFinished = [this](const UninstallResult& result) {
        m_uninstalling = false;
        m_detailPanel->setBusy(false);
        m_refreshBtn->setEnabled(true);
        m_refreshBtn->setBusy(false);
        updateBulkDeleteButton();

        if (result.removedCount > 0) {
            m_checkedIds.clear();
            m_toast->show(result.summary, Toast::Normal);
            // Mandatory reload of the entire app list after removing one or more apps
            refreshApps(false);
        } else {
            const std::string msg = result.errorDetails.empty()
                                        ? tr("Could not uninstall the selection.")
                                        : result.errorDetails;
            m_toast->show(msg, Toast::Long);
            refreshApps(false);
        }
    };
}

MainWindow::~MainWindow()
{
    if (Application* app = Application::instance()) {
        if (app->mainMenu() == m_mainMenu.get())
            app->setMainMenu(nullptr);
    }
}

void MainWindow::buildUi()
{
    m_window.setTitle("CuteUninstaller");
    m_window.setMinimumSize({880, 560});
    m_window.resize({1180, 740});
    m_window.setRestoresSize("CuteUninstaller");

    auto root = std::make_unique<RootView>();
    m_rootView = root.get();

    m_listView = m_rootView->addChild<ListView>();
    m_listView->setRowHeight(54.0);
    m_listView->setSpacing(2.0);
    m_listView->setMargins({8.0, 78.0, 8.0, 34.0});
    m_listView->setVerticalBarPadding(78.0, 34.0);
    m_listView->setBottomCornerRadius(Theme::current().windowRadius);
    m_listView->createItem = [this]() {
        auto row = std::make_unique<AppListRow>();
        row->onSelect = [this](const std::string& id) {
            m_selectedAppId = id;
            m_listView->reload();
            updateSelectionAndSummary();
        };
        row->onToggleCheck = [this](const std::string& id, bool checked) {
            if (checked)
                m_checkedIds.insert(id);
            else
                m_checkedIds.erase(id);
            m_selectedAppId = id;
            m_listView->reload();
            updateSelectionAndSummary();
            updateMasterCheckBox();
            updateBulkDeleteButton();
        };
        row->onContextMenu = [this](const std::string& id, PointF windowPos) { showRowContextMenu(id, windowPos); };
        return row;
    };
    m_listView->bindItem = [this](View* item, size_t rowIndex) {
        if (rowIndex >= m_visibleApps.size())
            return;
        auto* row = static_cast<AppListRow*>(item);
        const InstalledApp& app = m_visibleApps[rowIndex];
        row->bind(app, app.id == m_selectedAppId, m_checkedIds.contains(app.id), (rowIndex % 2) == 1);
    };

    m_emptyState = m_rootView->addChild<EmptyStateView>();
    m_emptyState->setVisible(false);
    m_emptyState->onReset = [this]() { resetFilters(); };

    // Native Cutefish frosted glass backdrops over the scrolling list (borderless)
    m_topBackdrop = m_rootView->addChild<HeaderBackdrop>(m_listView, HeaderBackdrop::Edge::Top);
    m_topBackdrop->setSeparatorVisible(false);
    m_topBackdrop->setBaseColor(ColorId::SecondBackground);
    m_topBackdrop->setTintColor(ColorId::SecondBackground);

    m_bottomBackdrop = m_rootView->addChild<HeaderBackdrop>(m_listView, HeaderBackdrop::Edge::Bottom);
    m_bottomBackdrop->setSeparatorVisible(false);
    m_bottomBackdrop->setBaseColor(ColorId::SecondBackground);
    m_bottomBackdrop->setTintColor(ColorId::SecondBackground);

    // Borderless transparent Column Header sitting over the top frosted backdrop
    m_colHeader = m_rootView->addChild<ColumnHeaderView>();
    m_masterCheck = m_colHeader->checkBox();
    m_masterCheck->onToggled = [this](bool checked) {
        if (checked)
            selectAllVisible();
        else
            deselectAll();
    };
    m_colHeader->appCol()->onClicked = [this]() { toggleSort(SortField::Name); };
    m_colHeader->sizeCol()->onClicked = [this]() { toggleSort(SortField::Size); };
    m_colHeader->dateCol()->onClicked = [this]() { toggleSort(SortField::InstallDate); };
    m_colHeader->managerCol()->onClicked = [this]() { toggleSort(SortField::Manager); };

    // Borderless transparent Footer Bar sitting over the bottom frosted backdrop
    m_footerView = m_rootView->addChild<View>();
    m_footerCountLabel = m_footerView->addChild<Label>();
    m_footerCountLabel->setFontSize(12.0);
    m_footerCountLabel->setWeight(400);
    m_footerCountLabel->setColor(ColorId::DisabledText);
    m_footerCountLabel->setVerticallyCentered(true);

    m_footerSizeLabel = m_footerView->addChild<Label>();
    m_footerSizeLabel->setFontSize(12.0);
    m_footerSizeLabel->setWeight(400);
    m_footerSizeLabel->setColor(ColorId::DisabledText);
    m_footerSizeLabel->setFontFeatures({{"tnum", 1}});
    m_footerSizeLabel->setTextAlignment(Label::TextAlignment::Right);
    m_footerSizeLabel->setVerticallyCentered(true);

    // Right detail panel + corrected split divider
    m_detailPanel = m_rootView->addChild<DetailPanel>();
    m_detailPanel->onUninstallRequested = [this](const InstalledApp& app) {
        if (!m_uninstalling)
            confirmUninstallApps({app});
    };
    m_detailPanel->onUninstallMultipleRequested = [this](const std::vector<InstalledApp>& apps) {
        if (!m_uninstalling && !apps.empty())
            confirmUninstallApps(apps);
    };

    m_divider = m_rootView->addChild<DetailSplitDivider>(290.0, 480.0, 360.0);
    m_divider->setDetailWidth(m_detailWidth);
    m_divider->onResized = [this](double width) {
        m_detailWidth = width;
        m_rootView->requestLayout();
    };
    m_divider->onFinished = [this](double width) {
        m_detailWidth = width;
        m_rootView->requestLayout();
    };

    // Top WindowHeader (48px), sitting above the top frosted backdrop
    m_header = m_rootView->addChild<WindowHeader>(48.0);
    m_header->setButtonsCentered(true);
    Row* headerRow = m_header->setContent<Row>();
    headerRow->setSpacing(7.0);
    headerRow->setMargins({4.0, 0, 12.0, 0});

    m_titleLabel = headerRow->addChild<Label>("CuteUninstaller");
    m_titleLabel->setFontSize(13.5);
    m_titleLabel->setWeight(400);
    m_titleLabel->setVerticallyCentered(true);
    m_titleLabel->setMovesWindow(true);
    m_titleLabel->setLayoutHints(centeredHints());

    View* dragSpacer = headerRow->addStretch(1);
    dragSpacer->setMovesWindow(true);

    m_bulkDeleteBtn = headerRow->addChild<PillButton>(tr("Uninstall"), PillButton::Style::Destructive);
    m_bulkDeleteBtn->setGlyph("app-trash", 13.5);
    m_bulkDeleteBtn->setEnabled(false);
    m_bulkDeleteBtn->setLayoutHints(centeredHints());
    m_bulkDeleteBtn->onClicked = [this]() {
        if (m_uninstalling || m_checkedIds.empty())
            return;
        std::vector<InstalledApp> targets;
        for (const auto& app : m_allApps) {
            if (m_checkedIds.contains(app.id))
                targets.push_back(app);
        }
        if (!targets.empty())
            confirmUninstallApps(std::move(targets));
    };

    m_refreshBtn = headerRow->addChild<PillButton>(tr("Refresh"), PillButton::Style::Secondary);
    m_refreshBtn->setGlyph("refresh", 13.5);
    m_refreshBtn->setGlyphColor(ColorId::Highlight);
    m_refreshBtn->setLayoutHints(centeredHints());
    m_refreshBtn->onClicked = [this]() { refreshApps(true); };

    m_managerCombo = headerRow->addChild<GlassComboBox>(std::vector<std::string>{
        tr("All"), "APT", "Flatpak", "Snap", "AppImage", "Cargo", tr("Local")
    });
    m_managerCombo->setCurrentIndex(0);
    m_managerCombo->setToolTip(tr("Filter by package manager"));
    m_managerCombo->setLayoutHints(centeredHints(108, 30));
    m_managerCombo->onActivated = [this](int index) {
        static constexpr PackageManager kMap[] = {
            PackageManager::All, PackageManager::Apt, PackageManager::Flatpak,
            PackageManager::Snap, PackageManager::AppImage, PackageManager::Cargo, PackageManager::Local,
        };
        if (index >= 0 && index < 7) {
            m_filterManager = kMap[index];
            applyFilterAndSort();
        }
    };

    m_sortCombo = headerRow->addChild<GlassComboBox>(std::vector<std::string>{
        tr("Size"), tr("Name"), tr("Date"), tr("Manager")
    });
    m_sortCombo->setCurrentIndex(0);
    m_sortCombo->setToolTip(tr("Sort list"));
    m_sortCombo->setLayoutHints(centeredHints(100, 30));
    m_sortCombo->onActivated = [this](int index) {
        if (index == 0)
            m_sortField = SortField::Size;
        else if (index == 1)
            m_sortField = SortField::Name;
        else if (index == 2)
            m_sortField = SortField::InstallDate;
        else if (index == 3)
            m_sortField = SortField::Manager;
        applyFilterAndSort();
    };

    m_searchField = headerRow->addChild<SearchField>(tr("Search apps..."));
    m_searchField->setLayoutHints(centeredHints(185, 30));
    m_searchField->onTextChanged = [this]() {
        m_searchQuery = m_searchField->text();
        applyFilterAndSort();
    };

    // Layout management
    m_rootView->onLayout = [this](const RectF& bounds) {
        const double headerH = 48.0;
        const double colHeaderH = 30.0;
        const double topOverlayH = headerH + colHeaderH;
        const double footerH = 34.0;

        m_header->setGeometry({0, 0, bounds.width, headerH});

        const double bodyY = headerH;
        const double bodyH = std::max(0.0, bounds.height - bodyY);
        const double maxDetailW = std::max(290.0, bounds.width * 0.48);
        const double detailW = std::clamp(m_detailWidth, 290.0, maxDetailW);
        const double leftW = std::max(320.0, bounds.width - detailW);
        m_rootView->splitX = leftW;

        m_listView->setGeometry({0, 0, leftW, bounds.height});
        m_emptyState->setGeometry({0, topOverlayH, leftW, std::max(0.0, bounds.height - topOverlayH - footerH)});

        m_topBackdrop->setGeometry({0, 0, leftW, topOverlayH});
        m_colHeader->setGeometry({0, headerH, leftW, colHeaderH});

        m_bottomBackdrop->setGeometry({0, bounds.height - footerH, leftW, footerH});
        m_footerView->setGeometry({0, bounds.height - footerH, leftW, footerH});
        m_footerCountLabel->setGeometry({18.0, 0, leftW * 0.55 - 18.0, footerH});
        m_footerSizeLabel->setGeometry({leftW * 0.55, 0, leftW * 0.45 - 18.0, footerH});

        m_detailPanel->setGeometry({leftW, bodyY, bounds.width - leftW, bodyH});
        m_divider->setMaxWidth(maxDetailW);
        m_divider->setDetailWidth(bounds.width - leftW);
        m_divider->setGeometry({leftW - DetailSplitDivider::kWidth * 0.5, bodyY, DetailSplitDivider::kWidth, bodyH});
    };

    m_window.setContentView(std::move(root));
    m_toast = std::make_unique<Toast>(&m_window);

    // Shortcuts
    m_window.addShortcut(ControlModifier, key::letter('f'), [this]() { m_searchField->setFocus(); });
    m_window.addShortcut(ControlModifier, key::letter('r'), [this]() { refreshApps(true); });
    m_window.addShortcut(ControlModifier, key::letter('a'), [this]() {
        if (!m_searchField->hasFocus())
            selectAllVisible();
    });
    m_window.addShortcut(ControlModifier, key::letter('q'), [this]() {
        if (Application* app = Application::instance())
            app->quit(0);
    });
    m_window.addShortcut(NoModifier, key::Delete, [this]() {
        if (m_uninstalling || m_searchField->hasFocus())
            return;
        if (!m_checkedIds.empty()) {
            m_bulkDeleteBtn->onClicked();
        } else if (!m_selectedAppId.empty()) {
            for (const auto& app : m_visibleApps) {
                if (app.id == m_selectedAppId) {
                    confirmUninstallApps({app});
                    break;
                }
            }
        }
    });
}

void MainWindow::buildMainMenu()
{
    m_mainMenu = std::make_unique<Menu>();

    Menu* appMenu = m_mainMenu->addSubmenu("CuteUninstaller");
    appMenu->setRole(MenuRole::Application);
    appMenu->addItem(tr("About CuteUninstaller"), [this]() { showAboutDialog(); });
    appMenu->addSeparator();
    const size_t quitIdx = appMenu->addItem(
        tr("Quit"),
        []() {
            if (Application* app = Application::instance())
                app->quit(0);
        },
        "Ctrl+Q");
    appMenu->setItemKeyEquivalent(quitIdx, "q", ControlModifier);

    Menu* fileMenu = m_mainMenu->addSubmenu(tr("File"));
    const size_t refreshIdx = fileMenu->addItem(tr("Refresh List"), [this]() { refreshApps(true); }, "Ctrl+R");
    fileMenu->setItemKeyEquivalent(refreshIdx, "r", ControlModifier);
    fileMenu->addSeparator();
    const size_t selAllIdx = fileMenu->addItem(tr("Select All"), [this]() { selectAllVisible(); }, "Ctrl+A");
    fileMenu->setItemKeyEquivalent(selAllIdx, "a", ControlModifier);
    fileMenu->addItem(tr("Deselect All"), [this]() { deselectAll(); });
    fileMenu->addSeparator();
    const size_t delIdx = fileMenu->addItem(
        tr("Uninstall Selected..."),
        [this]() {
            if (!m_checkedIds.empty() && m_bulkDeleteBtn->onClicked)
                m_bulkDeleteBtn->onClicked();
        },
        "Del");
    fileMenu->onAboutToShow = [this, fileMenu, delIdx]() {
        fileMenu->setItemEnabled(delIdx, !m_uninstalling && !m_checkedIds.empty());
    };

    Menu* viewMenu = m_mainMenu->addSubmenu(tr("View"));
    const size_t sortSizeIdx = viewMenu->addItem(tr("Sort by Size"), [this]() {
        m_sortField = SortField::Size;
        m_sortCombo->setCurrentIndex(0);
        applyFilterAndSort();
    });
    const size_t sortNameIdx = viewMenu->addItem(tr("Sort by Name"), [this]() {
        m_sortField = SortField::Name;
        m_sortCombo->setCurrentIndex(1);
        applyFilterAndSort();
    });
    const size_t sortDateIdx = viewMenu->addItem(tr("Sort by Date"), [this]() {
        m_sortField = SortField::InstallDate;
        m_sortCombo->setCurrentIndex(2);
        applyFilterAndSort();
    });
    const size_t sortMgrIdx = viewMenu->addItem(tr("Sort by Manager"), [this]() {
        m_sortField = SortField::Manager;
        m_sortCombo->setCurrentIndex(3);
        applyFilterAndSort();
    });
    viewMenu->addSeparator();
    const size_t ascIdx = viewMenu->addItem(tr("Ascending Order"), [this]() {
        if (!m_sortAscending)
            toggleSortDirection();
    });
    viewMenu->onAboutToShow = [this, viewMenu, sortSizeIdx, sortNameIdx, sortDateIdx, sortMgrIdx, ascIdx]() {
        viewMenu->setItemChecked(sortSizeIdx, m_sortField == SortField::Size);
        viewMenu->setItemChecked(sortNameIdx, m_sortField == SortField::Name);
        viewMenu->setItemChecked(sortDateIdx, m_sortField == SortField::InstallDate);
        viewMenu->setItemChecked(sortMgrIdx, m_sortField == SortField::Manager);
        viewMenu->setItemChecked(ascIdx, m_sortAscending);
    };

    Menu* helpMenu = m_mainMenu->addSubmenu(tr("Help"));
    helpMenu->setRole(MenuRole::Help);
    helpMenu->addItem(tr("About CuteUninstaller"), [this]() { showAboutDialog(); });

    m_window.setMainMenu(m_mainMenu.get());
    if (Application* app = Application::instance())
        app->setMainMenu(m_mainMenu.get());
}

void MainWindow::showRowContextMenu(const std::string& appId, PointF windowPos)
{
    auto it = std::find_if(m_visibleApps.begin(), m_visibleApps.end(),
                           [&appId](const InstalledApp& a) { return a.id == appId; });
    if (it == m_visibleApps.end())
        return;

    const InstalledApp app = *it;
    const bool isChecked = m_checkedIds.contains(app.id);

    m_contextMenu = std::make_unique<Menu>();
    const size_t uninstallIdx = m_contextMenu->addItem(
        format(tr("Uninstall {name}..."), {{"name", app.name}}),
        [this, app]() { confirmUninstallApps({app}); });
    m_contextMenu->setItemGlyph(uninstallIdx, "app-trash");
    m_contextMenu->setItemEnabled(uninstallIdx, !m_uninstalling);

    m_contextMenu->addSeparator();

    m_contextMenu->addItem(isChecked ? tr("Deselect") : tr("Select"), [this, id = app.id, isChecked]() {
        if (isChecked)
            m_checkedIds.erase(id);
        else
            m_checkedIds.insert(id);
        m_listView->reload();
        updateSelectionAndSummary();
        updateMasterCheckBox();
        updateBulkDeleteButton();
    });

    if (!app.packageName.empty()) {
        m_contextMenu->addItem(tr("Copy Package Name"), [this, pkg = app.packageName]() {
            Clipboard::setText(pkg);
            if (m_toast)
                m_toast->show(format(tr("Copied \"{name}\""), {{"name", pkg}}), Toast::Short);
        });
    }

    const std::string targetPath = !app.executablePath.empty() ? app.executablePath : app.desktopFilePath;
    if (!targetPath.empty()) {
        const fs::path parentDir = fs::path(targetPath).parent_path();
        std::error_code ec;
        if (!parentDir.empty() && fs::exists(parentDir, ec)) {
            m_contextMenu->addItem(tr("Open Location"), [dir = parentDir.string()]() {
                if (!cutefish::base::paths::findExecutable("cutefish-filemanager").empty())
                    cutefish::base::Process::startDetached("cutefish-filemanager", {dir});
                else
                    cutefish::base::Process::startDetached("xdg-open", {dir});
            });
        }
    }

    m_contextMenu->popup(&m_window, windowPos);
}

void MainWindow::showAboutDialog()
{
    m_aboutDialog = std::make_unique<AboutDialog>(&m_window);
    m_aboutDialog->setName("CuteUninstaller");
    m_aboutDialog->setDescription(
        format(tr("Inspect and uninstall applications across APT, Flatpak, Snap, AppImage, and Cargo.\n\nCreator: {author}\nBuild date: {date}"),
               {{"author", "Joseba Gómez"}, {"date", formattedBuildDate()}}));
    m_aboutDialog->setIconSource(resolveAppIconPath());
    m_aboutDialog->setLink("https://www.josebagomez.com");
    m_aboutDialog->show();
}

Window* MainWindow::aboutWindowForTest() const
{
    return m_aboutDialog ? m_aboutDialog->window() : nullptr;
}

void MainWindow::retranslateUi()
{
    m_window.setTitle("CuteUninstaller");
    m_titleLabel->setText("CuteUninstaller");
    m_refreshBtn->setText(tr("Refresh"));
    m_searchField->setPlaceholder(tr("Search apps..."));

    m_managerCombo->setToolTip(tr("Filter by package manager"));
    const int mgrIdx = m_managerCombo->currentIndex();
    m_managerCombo->setItems({tr("All"), "APT", "Flatpak", "Snap", "AppImage", "Cargo", tr("Local")});
    m_managerCombo->setCurrentIndex(mgrIdx);

    m_sortCombo->setToolTip(tr("Sort list"));
    const int sortIdx = m_sortCombo->currentIndex();
    m_sortCombo->setItems({tr("Size"), tr("Name"), tr("Date"), tr("Manager")});
    m_sortCombo->setCurrentIndex(sortIdx);

    m_colHeader->retranslateUi();
    m_emptyState->retranslateUi();
    m_detailPanel->retranslateUi();
    buildMainMenu();

    m_listView->reload();
    updateBulkDeleteButton();
    updateSelectionAndSummary();
    m_header->requestLayout();
}

void MainWindow::show()
{
    m_window.show();
    refreshApps(false);
}

void MainWindow::refreshApps(bool notifyToast)
{
    if (m_scanning)
        return;

    m_scanning = true;
    m_pendingToastAfterScan = notifyToast;
    m_refreshBtn->setBusy(true);
    m_refreshBtn->setEnabled(false);

    if (m_allApps.empty()) {
        m_emptyState->setScanning(true);
        m_emptyState->setVisible(true);
    }

    m_scanJob = cutefish::base::runInThread(
        []() { return PackageScanner::scanAll(); },
        [this](std::vector<InstalledApp> scanned) {
            m_scanning = false;
            m_refreshBtn->setBusy(false);
            m_refreshBtn->setEnabled(!m_uninstalling);
            m_allApps = std::move(scanned);

            std::unordered_set<std::string> validIds;
            validIds.reserve(m_allApps.size());
            for (const auto& a : m_allApps)
                validIds.insert(a.id);

            for (auto it = m_checkedIds.begin(); it != m_checkedIds.end();) {
                if (!validIds.contains(*it))
                    it = m_checkedIds.erase(it);
                else
                    ++it;
            }

            applyFilterAndSort();

            if (m_pendingToastAfterScan && m_toast) {
                m_pendingToastAfterScan = false;
                m_toast->show(trn("Catalog updated: {n} application", "Catalog updated: {n} applications",
                                  m_allApps.size()),
                              Toast::Short);
            }
        });
}

void MainWindow::applyFilterAndSort()
{
    m_visibleApps.clear();
    const std::string_view query = cutefish::base::strings::trimmed(m_searchQuery);

    for (const auto& app : m_allApps) {
        if (m_filterManager != PackageManager::All && app.manager != m_filterManager)
            continue;
        if (!query.empty()) {
            const bool match = containsCaseInsensitive(app.name, query) ||
                               containsCaseInsensitive(app.packageName, query) ||
                               containsCaseInsensitive(packageManagerName(app.manager), query);
            if (!match)
                continue;
        }
        m_visibleApps.push_back(app);
    }

    std::sort(m_visibleApps.begin(), m_visibleApps.end(), [this](const InstalledApp& a, const InstalledApp& b) {
        int cmp = 0;
        switch (m_sortField) {
        case SortField::Size:
            if (a.sizeBytes < b.sizeBytes)
                cmp = -1;
            else if (a.sizeBytes > b.sizeBytes)
                cmp = 1;
            else
                cmp = cutefish::base::strings::compare(a.name, b.name,
                                                       cutefish::base::strings::CaseSensitivity::Insensitive);
            break;
        case SortField::Name:
            cmp = cutefish::base::strings::compare(a.name, b.name,
                                                   cutefish::base::strings::CaseSensitivity::Insensitive);
            break;
        case SortField::InstallDate:
            if (a.installTimestamp < b.installTimestamp)
                cmp = -1;
            else if (a.installTimestamp > b.installTimestamp)
                cmp = 1;
            else
                cmp = cutefish::base::strings::compare(a.name, b.name,
                                                       cutefish::base::strings::CaseSensitivity::Insensitive);
            break;
        case SortField::Manager:
            cmp = cutefish::base::strings::compare(packageManagerName(a.manager), packageManagerName(b.manager),
                                                   cutefish::base::strings::CaseSensitivity::Insensitive);
            if (cmp == 0) {
                cmp = cutefish::base::strings::compare(a.name, b.name,
                                                       cutefish::base::strings::CaseSensitivity::Insensitive);
            }
            break;
        }
        return m_sortAscending ? (cmp < 0) : (cmp > 0);
    });

    const bool empty = m_visibleApps.empty();
    m_emptyState->setScanning(m_scanning && empty);
    m_emptyState->setVisible(empty);
    m_listView->setVisible(!empty);

    m_listView->setRowCount(m_visibleApps.size());
    m_listView->reload();

    updateSelectionAndSummary();
    updateMasterCheckBox();
    updateBulkDeleteButton();
}

void MainWindow::updateSelectionAndSummary()
{
    uint64_t totalBytes = 0;
    for (const auto& a : m_visibleApps)
        totalBytes += a.sizeBytes;

    m_footerCountLabel->setText(
        trn("{n} application shown", "{n} applications shown", m_visibleApps.size()));
    m_footerSizeLabel->setText(format(tr("Space used: {size}"), {{"size", formatSize(totalBytes)}}));

    if (m_visibleApps.empty() && m_checkedIds.empty()) {
        m_selectedAppId.clear();
        m_detailPanel->setApp(std::nullopt);
        return;
    }

    if (m_checkedIds.size() >= 2) {
        std::vector<InstalledApp> checkedApps;
        std::unordered_set<std::string> added;
        for (const auto& a : m_visibleApps) {
            if (m_checkedIds.contains(a.id) && added.insert(a.id).second)
                checkedApps.push_back(a);
        }
        for (const auto& a : m_allApps) {
            if (m_checkedIds.contains(a.id) && added.insert(a.id).second)
                checkedApps.push_back(a);
        }
        if (checkedApps.size() >= 2) {
            m_detailPanel->setApps(std::move(checkedApps));
            return;
        }
    }

    if (m_visibleApps.empty()) {
        m_selectedAppId.clear();
        m_detailPanel->setApp(std::nullopt);
        return;
    }

    auto it = std::find_if(m_visibleApps.begin(), m_visibleApps.end(),
                           [this](const InstalledApp& a) { return a.id == m_selectedAppId; });
    if (it == m_visibleApps.end()) {
        m_selectedAppId = m_visibleApps.front().id;
        m_detailPanel->setApp(m_visibleApps.front());
        m_listView->reload();
    } else {
        m_detailPanel->setApp(*it);
    }
}

void MainWindow::updateBulkDeleteButton()
{
    const size_t count = m_checkedIds.size();
    if (count > 0 && !m_uninstalling) {
        m_bulkDeleteBtn->setEnabled(true);
        m_bulkDeleteBtn->setText(format(tr("Uninstall ({count})"), {{"count", std::to_string(count)}}));
    } else {
        m_bulkDeleteBtn->setEnabled(false);
        m_bulkDeleteBtn->setText(count > 0 ? tr("Uninstalling...") : tr("Uninstall"));
    }
    m_header->requestLayout();
}

void MainWindow::updateMasterCheckBox()
{
    if (m_visibleApps.empty()) {
        m_masterCheck->setState(MasterCheckState::Unchecked);
        return;
    }

    size_t checkedVisible = 0;
    for (const auto& app : m_visibleApps) {
        if (m_checkedIds.contains(app.id))
            checkedVisible++;
    }

    if (checkedVisible == 0)
        m_masterCheck->setState(MasterCheckState::Unchecked);
    else if (checkedVisible == m_visibleApps.size())
        m_masterCheck->setState(MasterCheckState::Checked);
    else
        m_masterCheck->setState(MasterCheckState::Mixed);
}

void MainWindow::scrollListTo(double y)
{
    m_listView->setScrollPosition({0, y});
}

void MainWindow::checkFirstAppsForTest(size_t count)
{
    m_checkedIds.clear();
    const size_t limit = std::min(count, m_visibleApps.size());
    for (size_t i = 0; i < limit; ++i)
        m_checkedIds.insert(m_visibleApps[i].id);
    if (limit > 0)
        m_selectedAppId = m_visibleApps[0].id;
    m_listView->reload();
    updateSelectionAndSummary();
    updateMasterCheckBox();
    updateBulkDeleteButton();
}

void MainWindow::toggleSort(SortField field)
{
    if (m_sortField == field) {
        toggleSortDirection();
        return;
    }
    m_sortField = field;
    if (field == SortField::Name || field == SortField::Manager)
        m_sortAscending = true;
    else
        m_sortAscending = false;

    m_sortCombo->setCurrentIndex(int(field));
    applyFilterAndSort();
}

void MainWindow::toggleSortDirection()
{
    m_sortAscending = !m_sortAscending;
    applyFilterAndSort();
}

void MainWindow::selectAllVisible()
{
    for (const auto& app : m_visibleApps)
        m_checkedIds.insert(app.id);
    m_listView->reload();
    updateSelectionAndSummary();
    updateMasterCheckBox();
    updateBulkDeleteButton();
}

void MainWindow::deselectAll()
{
    for (const auto& app : m_visibleApps)
        m_checkedIds.erase(app.id);
    m_listView->reload();
    updateSelectionAndSummary();
    updateMasterCheckBox();
    updateBulkDeleteButton();
}

void MainWindow::resetFilters()
{
    m_filterManager = PackageManager::All;
    m_managerCombo->setCurrentIndex(0);
    m_searchField->clear();
    m_searchQuery.clear();
    applyFilterAndSort();
}

void MainWindow::confirmUninstallApps(std::vector<InstalledApp> targets)
{
    if (targets.empty() || m_uninstalling)
        return;

    uint64_t totalBytes = 0;
    for (const auto& app : targets)
        totalBytes += app.sizeBytes;

    std::string title;
    std::string body;

    if (targets.size() == 1) {
        const auto& app = targets.front();
        title = format(tr("Uninstall \"{name}\"?"), {{"name", app.name}});
        if (totalBytes > 0) {
            body = format(tr("Package {package} ({manager}) will be removed, freeing {size}. The list will reload automatically when finished."),
                          {{"package", app.packageName},
                           {"manager", packageManagerName(app.manager)},
                           {"size", formatSize(totalBytes)}});
        } else {
            body = format(tr("Package {package} ({manager}) will be removed. The list will reload automatically when finished."),
                          {{"package", app.packageName}, {"manager", packageManagerName(app.manager)}});
        }
    } else {
        title = trn("Uninstall {n} application?", "Uninstall {n} applications?", targets.size());
        if (totalBytes > 0) {
            body = format(tr("All selected packages will be removed regardless of package manager ({size} estimated). The list will reload automatically when finished."),
                          {{"size", formatSize(totalBytes)}});
        } else {
            body = tr("All selected packages will be removed regardless of package manager. The list will reload automatically when finished.");
        }
    }

    m_confirmDialog = std::make_unique<ConfirmDialog>(&m_window, std::move(title), std::move(body));
    m_confirmDialog->setConfirmText(tr("Uninstall"));
    m_confirmDialog->setCancelText(tr("Cancel"));
    m_confirmDialog->setDestructive(true);
    m_confirmDialog->onAccepted = [this, targets = std::move(targets)]() mutable {
        executeUninstall(std::move(targets));
    };
    m_confirmDialog->show();
}

void MainWindow::executeUninstall(std::vector<InstalledApp> targets)
{
    if (targets.empty() || m_uninstalling)
        return;

    m_uninstalling = true;
    m_detailPanel->setBusy(true);
    m_refreshBtn->setEnabled(false);
    updateBulkDeleteButton();

    m_uninstaller.uninstall(std::move(targets));
}

} // namespace cutefish_apps
