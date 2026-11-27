// SPDX-License-Identifier: BSD-3-Clause

#include "detail_panel.h"

#include <algorithm>
#include <array>
#include <map>

#include "base/i18n.h"
#include "pill_button.h"
#include "ui/color_id.h"
#include "ui/color_provider.h"
#include "ui/icon.h"
#include "ui/icon_image.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "ui/scroll_view.h"
#include "ui/theme.h"
#include "ui_theme_colors.h"

namespace cutefish_apps {

using namespace cutefish::ui;
using cutefish::i18n::format;
using cutefish::i18n::tr;
using cutefish::i18n::trn;

class DetailPanel::ContentView : public View
{
public:
    static constexpr size_t kMaxStackIcons = 5;
    static constexpr double kIconSize = 128.0;
    static constexpr double kIconStepX = 25.0;

    ContentView()
    {
        for (size_t i = 0; i < kMaxStackIcons; ++i) {
            m_stackIcons[i] = addChild<IconImage>("", static_cast<int>(kIconSize));
            m_stackIcons[i]->setFallbackName("application-x-executable");
            m_stackIcons[i]->setVisible(false);
        }

        m_title = addChild<Label>();
        m_title->setFontSize(16.0);
        m_title->setWeight(700);
        m_title->setWrap(true);
        m_title->setMaximumLineCount(2);
        m_title->setTextAlignment(Label::TextAlignment::Center);

        m_versionLabel = addChild<Label>();
        m_versionLabel->setFontSize(12.0);
        m_versionLabel->setWeight(400);
        m_versionLabel->setColor(ColorId::DisabledText);
        m_versionLabel->setElide(Label::Elide::Right);

        m_badgeLabel = addChild<Label>();
        m_badgeLabel->setFontSize(11.0);
        m_badgeLabel->setWeight(600);
        m_badgeLabel->setVerticallyCentered(true);

        m_description = addChild<Label>();
        m_description->setFontSize(12.0);
        m_description->setWrap(true);
        m_description->setColor(ColorId::Text);

        m_infoHeader = addChild<Label>(tr("Information"));
        m_infoHeader->setFontSize(12.0);
        m_infoHeader->setWeight(600);
        m_infoHeader->setColor(ColorId::DisabledText);

        const std::string monoFont =
            Theme::current().fixedFontFamily.empty() ? "monospace" : Theme::current().fixedFontFamily;

        for (size_t i = 0; i < kRowCount; ++i) {
            m_keys[i] = addChild<Label>();
            m_keys[i]->setFontSize(12.0);
            m_keys[i]->setColor(AppColorId::SecondaryText);
            m_keys[i]->setVerticallyCentered(true);

            m_values[i] = addChild<Label>();
            m_values[i]->setFontSize(12.0);
            m_values[i]->setWeight(i == 1 ? 600 : 500);
            m_values[i]->setTextAlignment(Label::TextAlignment::Right);
            m_values[i]->setElide(Label::Elide::Right);
            m_values[i]->setVerticallyCentered(true);
            if (i == 1)
                m_values[i]->setFontFeatures({{"tnum", 1}});
            if (i == 3 || i == 4) {
                m_values[i]->setFontSize(11.5);
                m_values[i]->setFontFamily(monoFont);
            }
        }
    }

    void bind(const std::vector<InstalledApp>& apps)
    {
        if (apps.empty())
            return;

        m_isMulti = apps.size() > 1;
        m_visibleIconCount = std::min(apps.size(), kMaxStackIcons);

        // Assign icons so the top-most icon in Z-order (index m_visibleIconCount - 1, rightmost)
        // represents apps[0], and icons beneath it step leftwards by 25px each.
        for (size_t i = 0; i < kMaxStackIcons; ++i) {
            if (i < m_visibleIconCount) {
                const size_t appIdx = m_visibleIconCount - 1 - i;
                const std::string& iconName = apps[appIdx].iconName;
                m_stackIcons[i]->setName(iconName.empty() ? "application-x-executable" : iconName);
                m_stackIcons[i]->setVisible(true);
            } else {
                m_stackIcons[i]->setVisible(false);
            }
        }

        const std::string monoFont =
            Theme::current().fixedFontFamily.empty() ? "monospace" : Theme::current().fixedFontFamily;
        const std::string uiFont = Theme::current().fontFamily;

        if (!m_isMulti) {
            const InstalledApp& app = apps.front();
            m_manager = app.manager;
            m_showBadge = true;
            m_badgeLabel->setVisible(true);

            m_title->setText(app.name);

            m_versionLabel->setText(format(tr("Version {version}"),
                                           {{"version", app.version.empty() ? "—" : app.version}}));
            m_versionLabel->setTextAlignment(Label::TextAlignment::Left);

            m_badgeLabel->setText(packageManagerName(app.manager));
            const BadgeColors badge = badgeColorsFor(app.manager, false);
            m_badgeLabel->setColor(badge.text);

            m_description->setText(app.description.empty() ? tr("No description available.") : app.description);
            m_infoHeader->setText(tr("Information"));

            m_keys[0]->setText(tr("Manager"));
            m_keys[1]->setText(tr("Size"));
            m_keys[2]->setText(tr("Installed"));
            m_keys[3]->setText(tr("Package"));
            m_keys[4]->setText(tr("Path"));
            m_keys[5]->setText(tr("Architecture"));

            m_values[3]->setFontFamily(monoFont);
            m_values[3]->setFontSize(11.5);
            m_values[4]->setFontFamily(monoFont);
            m_values[4]->setFontSize(11.5);
            m_values[4]->setElide(Label::Elide::Middle);

            m_values[0]->setText(packageManagerName(app.manager));
            m_values[1]->setText(formatSize(app.sizeBytes));
            m_values[2]->setText(formatDate(app.installTimestamp));
            m_values[3]->setText(app.packageName.empty() ? "—" : app.packageName);
            m_values[4]->setText(app.executablePath.empty() ? app.desktopFilePath : app.executablePath);
            m_values[5]->setText(app.architecture.empty() ? "—" : app.architecture);
        } else {
            m_showBadge = false;
            m_badgeLabel->setVisible(false);

            uint64_t totalBytes = 0;
            int64_t newestTs = 0;
            const InstalledApp* heaviest = &apps.front();
            std::map<PackageManager, size_t> managerCounts;

            for (const auto& a : apps) {
                totalBytes += a.sizeBytes;
                newestTs = std::max(newestTs, a.installTimestamp);
                if (a.sizeBytes > heaviest->sizeBytes)
                    heaviest = &a;
                managerCounts[a.manager]++;
            }

            m_title->setText(trn("{n} application selected", "{n} applications selected", apps.size()));

            std::string mgrSummary = managerCounts.size() == 1
                                         ? packageManagerName(managerCounts.begin()->first)
                                         : trn("{n} manager", "{n} managers", managerCounts.size());
            m_versionLabel->setText(format(tr("{size} total · {managers}"),
                                           {{"size", formatSize(totalBytes)}, {"managers", mgrSummary}}));
            m_versionLabel->setTextAlignment(Label::TextAlignment::Center);

            // Summary list of included apps
            std::string namesSummary;
            const size_t listed = std::min<size_t>(apps.size(), 6);
            for (size_t i = 0; i < listed; ++i) {
                if (i > 0)
                    namesSummary += ", ";
                namesSummary += apps[i].name;
            }
            if (apps.size() > listed) {
                namesSummary += " " + format(tr("and {n} more"),
                                             {{"n", std::to_string(apps.size() - listed)}});
            }
            namesSummary += ".";
            m_description->setText(std::move(namesSummary));

            m_infoHeader->setText(tr("Selection summary"));

            m_keys[0]->setText(tr("Selection"));
            m_keys[1]->setText(tr("Total size"));
            m_keys[2]->setText(tr("Most recent"));
            m_keys[3]->setText(tr("Managers"));
            m_keys[4]->setText(tr("Largest"));
            m_keys[5]->setText(tr("Packages"));

            std::string managersStr;
            for (const auto& [mgr, cnt] : managerCounts) {
                if (!managersStr.empty())
                    managersStr += ", ";
                managersStr += packageManagerName(mgr) + " (" + std::to_string(cnt) + ")";
            }

            std::string packagesStr;
            for (size_t i = 0; i < apps.size(); ++i) {
                if (i > 0)
                    packagesStr += ", ";
                packagesStr += apps[i].packageName;
            }

            m_values[3]->setFontFamily(uiFont);
            m_values[3]->setFontSize(12.0);
            m_values[4]->setFontFamily(uiFont);
            m_values[4]->setFontSize(12.0);
            m_values[4]->setElide(Label::Elide::Right);
            m_values[5]->setFontFamily(monoFont);
            m_values[5]->setFontSize(11.5);

            m_values[0]->setText(trn("{n} application", "{n} applications", apps.size()));
            m_values[1]->setText(formatSize(totalBytes));
            m_values[2]->setText(formatDate(newestTs));
            m_values[3]->setText(std::move(managersStr));
            m_values[4]->setText(heaviest->name + " (" + formatSize(heaviest->sizeBytes) + ")");
            m_values[5]->setText(std::move(packagesStr));
        }

        requestLayout();
        requestPaint();
    }

    double heightForWidth(double width) const override
    {
        const double pad = 22.0;
        const double innerW = std::max(120.0, width - pad * 2.0);
        double y = 18.0;
        y += kIconSize + 14.0;
        y += m_title->heightForWidth(innerW) + 6.0;
        y += 24.0 + 14.0;
        y += m_description->heightForWidth(innerW - 24.0) + 22.0 + 14.0;
        y += m_infoHeader->sizeHint().height + 8.0;
        y += double(kRowCount) * kInfoRowHeight + 8.0;
        y += 16.0;
        return y;
    }

    SizeF sizeHint() const override { return {320, heightForWidth(320)}; }

protected:
    void layout() override
    {
        const double w = localRect().width;
        const double pad = 22.0;
        const double innerW = std::max(120.0, w - pad * 2.0);
        double y = 18.0;

        // Centered icon or up to 5 stacked icons (topmost at right, others 25px leftwards beneath)
        const size_t count = std::max<size_t>(1, m_visibleIconCount);
        const double groupW = kIconSize + double(count - 1) * kIconStepX;
        const double startX = (w - groupW) * 0.5;
        for (size_t i = 0; i < count; ++i) {
            m_stackIcons[i]->setGeometry({startX + double(i) * kIconStepX, y, kIconSize, kIconSize});
        }
        y += kIconSize + 14.0;

        const double titleH = m_title->heightForWidth(innerW);
        m_title->setGeometry({pad, y, innerW, titleH});
        y += titleH + 6.0;

        if (m_showBadge) {
            const double verW = std::min(m_versionLabel->sizeHint().width, innerW * 0.55);
            const double badgeTextW = m_badgeLabel->sizeHint().width;
            const double pillW = badgeTextW + 26.0;
            const double totalSubW = verW + 10.0 + pillW;
            const double subX = std::max(pad, (w - totalSubW) * 0.5);

            m_versionLabel->setGeometry({subX, y + 3.0, verW, 18.0});
            m_pillRect = {subX + verW + 10.0, y + 1.0, pillW, 22.0};
            m_badgeLabel->setGeometry({m_pillRect.x + 17.0, m_pillRect.y, pillW - 23.0, m_pillRect.height});
        } else {
            m_pillRect = {};
            m_versionLabel->setGeometry({pad, y + 3.0, innerW, 18.0});
        }
        y += 24.0 + 14.0;

        const double descH = m_description->heightForWidth(innerW - 24.0);
        m_descRect = {pad, y, innerW, descH + 22.0};
        m_description->setGeometry({pad + 12.0, y + 11.0, innerW - 24.0, descH});
        y += m_descRect.height + 14.0;

        const double infoHdrH = m_infoHeader->sizeHint().height;
        m_infoHeader->setGeometry({pad + 4.0, y, innerW - 4.0, infoHdrH});
        y += infoHdrH + 8.0;

        m_infoRect = {pad, y, innerW, double(kRowCount) * kInfoRowHeight + 8.0};
        double ry = y + 4.0;
        for (size_t i = 0; i < kRowCount; ++i) {
            const double keyW = std::min(96.0, m_keys[i]->sizeHint().width + 8.0);
            m_keys[i]->setGeometry({pad + 14.0, ry, keyW, kInfoRowHeight});
            const double valX = pad + 14.0 + keyW + 8.0;
            m_values[i]->setGeometry({valX, ry, std::max(20.0, (pad + innerW - 14.0) - valX), kInfoRowHeight});
            ry += kInfoRowHeight;
        }
    }

    void paint(Painter& painter) override
    {
        const ColorProvider& cp = ColorProvider::current();
        const Color cardFill = cp.get(AppColorId::SurfaceCard);
        const Color cardBorder = cp.get(AppColorId::SurfaceCardBorder);

        // Soft ambient shadow behind each visible icon in the stack
        const Color shadowColor = Color::rgb(0x000000).withAlpha(cp.darkMode() ? 0.36 : 0.11);
        for (size_t i = 0; i < m_visibleIconCount; ++i) {
            const RectF iconRect = m_stackIcons[i]->geometry();
            painter.drawShadow(iconRect, 26.0, 10.0, shadowColor, {-1.0, 3.0});
        }

        // Manager badge pill (single app mode)
        if (m_showBadge && m_pillRect.width > 0) {
            const BadgeColors badge = badgeColorsFor(m_manager, false);
            painter.drawRoundedRect(m_pillRect, {m_pillRect.height * 0.5, 0, Corners::Circular}, badge.bg, 1.0,
                                    badge.border);
            painter.fillEllipse({m_pillRect.x + 8.0, m_pillRect.y + (m_pillRect.height - 6.0) * 0.5, 6.0, 6.0},
                                badge.dot);
        }

        // Description card
        painter.drawRoundedRect(m_descRect, {12.0, 0, Corners::Continuous}, cardFill, 1.0, cardBorder);

        // Info table card + row dividers
        painter.drawRoundedRect(m_infoRect, {12.0, 0, Corners::Continuous}, cardFill, 1.0, cardBorder);
        const Color divider = cp.get(ColorId::Separator).withAlpha(0.5);
        for (size_t i = 1; i < kRowCount; ++i) {
            const double lineY = m_infoRect.y + 4.0 + double(i) * kInfoRowHeight;
            painter.drawHorizontalLine(m_infoRect.x + 14.0, lineY, std::max(0.0, m_infoRect.width - 28.0), divider, 1);
        }
    }

private:
    static constexpr size_t kRowCount = 6;
    static constexpr double kInfoRowHeight = 32.0;

    bool m_isMulti = false;
    bool m_showBadge = true;
    size_t m_visibleIconCount = 0;
    PackageManager m_manager = PackageManager::Apt;
    std::array<IconImage*, kMaxStackIcons> m_stackIcons{};
    Label* m_title;
    Label* m_versionLabel;
    Label* m_badgeLabel;
    Label* m_description;
    Label* m_infoHeader;
    std::array<Label*, kRowCount> m_keys{};
    std::array<Label*, kRowCount> m_values{};
    RectF m_pillRect;
    RectF m_descRect;
    RectF m_infoRect;
};

DetailPanel::DetailPanel()
{
    m_scrollView = addChild<ScrollView>();
    m_scrollView->setScrollDirections(false, true);
    m_content = m_scrollView->setContent<ContentView>();

    m_footerBar = addChild<View>();
    m_deleteBtn = m_footerBar->addChild<PillButton>(tr("Uninstall application"), PillButton::Style::Destructive);
    m_deleteBtn->setGlyph("app-trash", 14);
    m_deleteBtn->onClicked = [this]() {
        if (m_busy || m_apps.empty())
            return;
        if (m_apps.size() == 1 && onUninstallRequested)
            onUninstallRequested(m_apps.front());
        else if (m_apps.size() > 1 && onUninstallMultipleRequested)
            onUninstallMultipleRequested(m_apps);
    };

    m_emptyIcon = addChild<Icon>("app-package", 42);
    m_emptyIcon->setColor(AppColorId::SecondaryText);
    m_emptyLabel = addChild<Label>(tr("Select an application to view its details"));
    m_emptyLabel->setFontSize(13.0);
    m_emptyLabel->setWeight(500);
    m_emptyLabel->setWrap(true);
    m_emptyLabel->setTextAlignment(Label::TextAlignment::Center);
    m_emptyLabel->setColor(AppColorId::SecondaryText);

    setApps({});
}

void DetailPanel::setApp(std::optional<InstalledApp> app)
{
    if (app)
        setApps({*std::move(app)});
    else
        setApps({});
}

void DetailPanel::setApps(std::vector<InstalledApp> apps)
{
    m_apps = std::move(apps);
    const bool hasApps = !m_apps.empty();

    m_scrollView->setVisible(hasApps);
    m_footerBar->setVisible(hasApps);
    m_emptyIcon->setVisible(!hasApps);
    m_emptyLabel->setVisible(!hasApps);

    if (hasApps) {
        m_content->bind(m_apps);
        m_scrollView->setScrollPosition({0, 0});
        m_deleteBtn->setText(m_apps.size() == 1
                                 ? tr("Uninstall application")
                                 : trn("Uninstall {n} application", "Uninstall {n} applications", m_apps.size()));
    }
    m_deleteBtn->setEnabled(!m_busy && hasApps);

    requestLayout();
    requestPaint();
}

void DetailPanel::retranslateUi()
{
    m_emptyLabel->setText(tr("Select an application to view its details"));
    if (!m_apps.empty()) {
        m_content->bind(m_apps);
        m_deleteBtn->setText(m_apps.size() == 1
                                 ? tr("Uninstall application")
                                 : trn("Uninstall {n} application", "Uninstall {n} applications", m_apps.size()));
    }
    requestLayout();
    requestPaint();
}

void DetailPanel::setBusy(bool busy)
{
    m_busy = busy;
    m_deleteBtn->setEnabled(!busy && !m_apps.empty());
    m_deleteBtn->setBusy(busy);
}

void DetailPanel::layout()
{
    const RectF r = localRect();
    const double footerH = 68.0;

    if (!m_apps.empty()) {
        m_scrollView->setGeometry({0, 0, r.width, std::max(0.0, r.height - footerH)});
        m_footerBar->setGeometry({0, std::max(0.0, r.height - footerH), r.width, footerH});
        const double btnW = std::max(120.0, r.width - 44.0);
        m_deleteBtn->setGeometry({22.0, (footerH - 36.0) * 0.5, btnW, 36.0});
    } else {
        const double textW = std::min(220.0, std::max(80.0, r.width - 40.0));
        const double textH = m_emptyLabel->heightForWidth(textW);
        const double totalH = 42.0 + 12.0 + textH;
        const double top = (r.height - totalH) * 0.5;
        m_emptyIcon->setGeometry({(r.width - 42.0) * 0.5, top, 42.0, 42.0});
        m_emptyLabel->setGeometry({(r.width - textW) * 0.5, top + 54.0, textW, textH});
    }
}

void DetailPanel::paint(Painter& painter)
{
    const RectF r = localRect();
    const ColorProvider& cp = ColorProvider::current();

    // Right inspector uses the base window background (#F5F6FA light / #1C1C1D dark)
    // while the main list pane uses bright SecondBackground (#FFFFFF light / #2C2C2D dark)
    painter.fillRect(r, cp.get(ColorId::Background));
    // Left vertical divider
    painter.drawVerticalLine(0, 0, r.height, cp.get(ColorId::Separator), 1);

    if (!m_apps.empty()) {
        const double footerY = std::max(0.0, r.height - 68.0);
        painter.drawHorizontalLine(1.0, footerY, std::max(0.0, r.width - 1.0), cp.get(ColorId::HeaderSeparator), 1);
    }
}

} // namespace cutefish_apps
