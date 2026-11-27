// SPDX-License-Identifier: BSD-3-Clause

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <libintl.h>
#include <string>

#include "base/i18n.h"
#include "base/timer.h"
#include "main_window.h"
#include "ui/application.h"
#include "ui/image.h"
#include "ui/theme.h"
#include "ui_theme_colors.h"

namespace fs = std::filesystem;

namespace {

void setupTranslations()
{
    cutefish::i18n::setDomain("cutefish-apps");

#ifdef CUTEFISH_APPS_LOCAL_LOCALE_DIR
    std::error_code ec;
    if (!fs::exists("/usr/share/locale/es/LC_MESSAGES/cutefish-apps.mo", ec) &&
        fs::exists(CUTEFISH_APPS_LOCAL_LOCALE_DIR, ec)) {
        bindtextdomain("cutefish-apps", CUTEFISH_APPS_LOCAL_LOCALE_DIR);
        bind_textdomain_codeset("cutefish-apps", "UTF-8");
    }
#endif
}

} // namespace

int main(int argc, char** argv)
{
    bool headlessTest = false;
    bool darkModeTest = false;
    bool aboutTest = false;
    double testScrollY = 0.0;
    size_t testCheckCount = 0;
    std::string screenshotPath;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--headless-check" && i + 1 < argc) {
            headlessTest = true;
            screenshotPath = argv[++i];
        } else if (arg == "--dark") {
            darkModeTest = true;
        } else if (arg == "--about") {
            aboutTest = true;
        } else if (arg == "--scroll" && i + 1 < argc) {
            testScrollY = std::stod(argv[++i]);
        } else if (arg == "--check-rows" && i + 1 < argc) {
            testCheckCount = static_cast<size_t>(std::stoul(argv[++i]));
        }
    }

    auto platform = headlessTest ? cutefish::ui::Application::Platform::Headless
                                 : cutefish::ui::Application::Platform::Wayland;

    cutefish::ui::Application app(argc, argv, platform);
    app.setApplicationId("CuteUninstaller");
    setupTranslations();

    cutefish_apps::registerAppColorsAndGlyphs();

    if (headlessTest && darkModeTest)
        cutefish::ui::Theme::setCurrent(cutefish::ui::Theme::dark());

    cutefish_apps::MainWindow mainWindow;
    mainWindow.show();

    cutefish::base::Timer poll(&app.loop());
    if (headlessTest) {
        poll.setInterval(std::chrono::milliseconds(100));
        poll.onTimeout = [&, ticks = 0]() mutable {
            ticks++;
            if (!mainWindow.isScanning() || ticks > 100) {
                poll.stop();
                app.loop().startTimer(std::chrono::milliseconds(60), false, [&]() {
                    if (testCheckCount > 0)
                        mainWindow.checkFirstAppsForTest(testCheckCount);
                    if (testScrollY > 0.0) {
                        (void)mainWindow.window().grab();
                        mainWindow.scrollListTo(testScrollY);
                    }
                    cutefish::ui::Image img;
                    if (aboutTest) {
                        mainWindow.showAboutDialog();
                        if (cutefish::ui::Window* aboutWin = mainWindow.aboutWindowForTest())
                            img = aboutWin->grab();
                    } else {
                        img = mainWindow.window().grab();
                    }
                    if (!img.isNull() && !screenshotPath.empty()) {
                        img.savePng(screenshotPath);
                        std::cout << "Saved headless render: " << screenshotPath << " (" << img.width() << "x"
                                  << img.height() << ", apps=" << mainWindow.visibleCount() << ")\n";
                    }
                    app.quit(0);
                });
            }
        };
        poll.start();
    }

    return app.run();
}
