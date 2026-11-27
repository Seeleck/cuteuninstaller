// SPDX-License-Identifier: BSD-3-Clause

#include "package_uninstaller.h"

#include <filesystem>
#include <set>
#include <unistd.h>
#include <unordered_set>

#include "base/i18n.h"
#include "base/paths.h"
#include "base/process.h"
#include "base/strings.h"

namespace fs = std::filesystem;

namespace cutefish_apps {

PackageUninstaller::PackageUninstaller() = default;
PackageUninstaller::~PackageUninstaller() = default;

void PackageUninstaller::uninstall(std::vector<InstalledApp> apps)
{
    if (m_busy || apps.empty())
        return;

    m_busy = true;
    m_steps.clear();
    m_currentIndex = 0;
    m_result = UninstallResult{};

    std::vector<std::string> aptPackages;
    std::unordered_set<std::string> seenApt;
    uint64_t aptBytes = 0;
    int aptCount = 0;

    std::vector<std::string> flatpakUser;
    uint64_t flatpakUserBytes = 0;
    int flatpakUserCount = 0;

    std::vector<std::string> flatpakSystem;
    uint64_t flatpakSystemBytes = 0;
    int flatpakSystemCount = 0;

    std::vector<std::string> snapPackages;
    uint64_t snapBytes = 0;
    int snapCount = 0;

    std::vector<std::string> cargoCrates;
    std::vector<std::string> cargoFallbackBins;
    uint64_t cargoBytes = 0;
    int cargoCount = 0;

    std::vector<InstalledApp> fileRemovals;

    for (const auto& app : apps) {
        switch (app.manager) {
        case PackageManager::Apt:
            if (seenApt.insert(app.packageName).second) {
                aptPackages.push_back(app.packageName);
                aptBytes += app.sizeBytes;
                aptCount++;
            }
            break;
        case PackageManager::Flatpak:
            if (app.flatpakUserScope) {
                flatpakUser.push_back(app.packageName);
                flatpakUserBytes += app.sizeBytes;
                flatpakUserCount++;
            } else {
                flatpakSystem.push_back(app.packageName);
                flatpakSystemBytes += app.sizeBytes;
                flatpakSystemCount++;
            }
            break;
        case PackageManager::Snap:
            snapPackages.push_back(app.packageName);
            snapBytes += app.sizeBytes;
            snapCount++;
            break;
        case PackageManager::Cargo:
            if (app.version == "local") {
                cargoFallbackBins.push_back(app.executablePath);
            } else {
                cargoCrates.push_back(app.packageName);
            }
            cargoBytes += app.sizeBytes;
            cargoCount++;
            break;
        case PackageManager::AppImage:
        case PackageManager::Local:
            fileRemovals.push_back(app);
            break;
        case PackageManager::All:
            break;
        }
    }

    if (!aptPackages.empty()) {
        Step step;
        step.label = cutefish::i18n::tr("Uninstalling APT packages...");
        step.program = "pkexec";
        step.arguments = {"env", "DEBIAN_FRONTEND=noninteractive", "apt-get", "remove", "-y"};
        step.arguments.insert(step.arguments.end(), aptPackages.begin(), aptPackages.end());
        step.appCount = aptCount;
        step.bytes = aptBytes;
        m_steps.push_back(std::move(step));
    }

    if (!flatpakUser.empty()) {
        Step step;
        step.label = cutefish::i18n::tr("Uninstalling Flatpak applications (user)...");
        step.program = "flatpak";
        step.arguments = {"uninstall", "-y", "--noninteractive", "--user"};
        step.arguments.insert(step.arguments.end(), flatpakUser.begin(), flatpakUser.end());
        step.appCount = flatpakUserCount;
        step.bytes = flatpakUserBytes;
        m_steps.push_back(std::move(step));
    }

    if (!flatpakSystem.empty()) {
        Step step;
        step.label = cutefish::i18n::tr("Uninstalling Flatpak applications (system)...");
        step.program = "flatpak";
        step.arguments = {"uninstall", "-y", "--noninteractive", "--system"};
        step.arguments.insert(step.arguments.end(), flatpakSystem.begin(), flatpakSystem.end());
        step.appCount = flatpakSystemCount;
        step.bytes = flatpakSystemBytes;
        m_steps.push_back(std::move(step));
    }

    if (!snapPackages.empty()) {
        Step step;
        step.label = cutefish::i18n::tr("Uninstalling Snap packages...");
        step.program = "pkexec";
        step.arguments = {"snap", "remove"};
        step.arguments.insert(step.arguments.end(), snapPackages.begin(), snapPackages.end());
        step.appCount = snapCount;
        step.bytes = snapBytes;
        m_steps.push_back(std::move(step));
    }

    if (!cargoCrates.empty()) {
        std::string cargoExe = cutefish::base::paths::findExecutable("cargo");
        if (cargoExe.empty()) {
            const std::string homeCargo = cutefish::base::paths::home() + "/.cargo/bin/cargo";
            if (::access(homeCargo.c_str(), X_OK) == 0)
                cargoExe = homeCargo;
        }
        Step step;
        step.label = cutefish::i18n::tr("Uninstalling Cargo packages...");
        step.program = cargoExe.empty() ? "cargo" : cargoExe;
        step.arguments = {"uninstall"};
        step.arguments.insert(step.arguments.end(), cargoCrates.begin(), cargoCrates.end());
        step.appCount = static_cast<int>(cargoCrates.size());
        step.bytes = cargoBytes;
        m_steps.push_back(std::move(step));
    }

    if (!cargoFallbackBins.empty()) {
        Step step;
        step.label = cutefish::i18n::tr("Removing Cargo binaries...");
        step.inProcessFileRemoval = true;
        step.extraFilesToRemove = std::move(cargoFallbackBins);
        step.appCount = static_cast<int>(step.extraFilesToRemove.size());
        step.bytes = cargoCrates.empty() ? cargoBytes : 0;
        m_steps.push_back(std::move(step));
    }

    std::vector<std::string> userFiles;
    std::vector<std::string> rootFiles;
    uint64_t userBytes = 0;
    uint64_t rootBytes = 0;
    int userFileApps = 0;
    int rootFileApps = 0;

    const std::string userAppsDir = cutefish::base::paths::dataHome() + "/applications";
    for (const auto& app : fileRemovals) {
        std::string mainTarget = (app.manager == PackageManager::AppImage) ? app.executablePath : app.desktopFilePath;
        bool needsRoot = false;
        if (!mainTarget.empty()) {
            const fs::path parent = fs::path(mainTarget).parent_path();
            if (::access(parent.c_str(), W_OK) != 0)
                needsRoot = true;
        }

        if (needsRoot) {
            if (!mainTarget.empty())
                rootFiles.push_back(mainTarget);
            if (!app.desktopFilePath.empty() && app.desktopFilePath != mainTarget &&
                cutefish::base::strings::startsWith(app.desktopFilePath, userAppsDir)) {
                userFiles.push_back(app.desktopFilePath);
            }
            rootBytes += app.sizeBytes;
            rootFileApps++;
        } else {
            if (!mainTarget.empty())
                userFiles.push_back(mainTarget);
            if (!app.desktopFilePath.empty() && app.desktopFilePath != mainTarget &&
                cutefish::base::strings::startsWith(app.desktopFilePath, userAppsDir)) {
                userFiles.push_back(app.desktopFilePath);
            }
            userBytes += app.sizeBytes;
            userFileApps++;
        }
    }

    if (!userFiles.empty()) {
        Step step;
        step.label = cutefish::i18n::tr("Removing application files...");
        step.inProcessFileRemoval = true;
        step.extraFilesToRemove = std::move(userFiles);
        step.appCount = userFileApps;
        step.bytes = userBytes;
        m_steps.push_back(std::move(step));
    }

    if (!rootFiles.empty()) {
        Step step;
        step.label = cutefish::i18n::tr("Removing system files...");
        step.program = "pkexec";
        step.arguments = {"rm", "-f"};
        step.arguments.insert(step.arguments.end(), rootFiles.begin(), rootFiles.end());
        step.appCount = rootFileApps;
        step.bytes = rootBytes;
        m_steps.push_back(std::move(step));
    }

    m_result.success = true;
    runNextStep();
}

void PackageUninstaller::runNextStep()
{
    if (m_currentIndex >= m_steps.size()) {
        finishAll();
        return;
    }

    const Step& step = m_steps[m_currentIndex];
    if (onProgress)
        onProgress(step.label);

    if (step.inProcessFileRemoval) {
        std::error_code ec;
        bool ok = true;
        for (const std::string& p : step.extraFilesToRemove) {
            fs::remove(fs::path(p), ec);
            if (ec) {
                ok = false;
                if (!m_result.errorDetails.empty())
                    m_result.errorDetails += "\n";
                m_result.errorDetails += p + ": " + ec.message();
            }
        }
        if (ok) {
            m_result.removedCount += step.appCount;
            m_result.freedBytes += step.bytes;
        } else {
            m_result.success = false;
        }
        m_currentIndex++;
        runNextStep();
        return;
    }

    m_process = std::make_unique<cutefish::base::Process>();
    m_process->onFinished = [this](int exitCode, bool crashed) {
        const Step& finishedStep = m_steps[m_currentIndex];
        if (!crashed && exitCode == 0) {
            m_result.removedCount += finishedStep.appCount;
            m_result.freedBytes += finishedStep.bytes;
        } else {
            m_result.success = false;
            std::string err = m_process ? std::string(cutefish::base::strings::trimmed(m_process->standardError())) : "";
            if (err.empty() && m_process)
                err = std::string(cutefish::base::strings::trimmed(m_process->standardOutput()));
            if (exitCode == 126 || exitCode == 127)
                err = cutefish::i18n::tr("Authorization canceled or tool unavailable.");
            if (err.empty())
                err = cutefish::i18n::format(cutefish::i18n::tr("Exit code {code}"),
                                             {{"code", std::to_string(exitCode)}});
            if (!m_result.errorDetails.empty())
                m_result.errorDetails += "\n";
            m_result.errorDetails += err;
        }

        m_process.reset();
        m_currentIndex++;
        runNextStep();
    };

    if (!m_process->start(step.program, step.arguments)) {
        m_result.success = false;
        if (!m_result.errorDetails.empty())
            m_result.errorDetails += "\n";
        m_result.errorDetails += cutefish::i18n::format(cutefish::i18n::tr("Could not start: {program}"),
                                                       {{"program", step.program}});
        m_process.reset();
        m_currentIndex++;
        runNextStep();
    }
}

void PackageUninstaller::finishAll()
{
    m_busy = false;
    if (m_result.removedCount > 0) {
        m_result.summary = cutefish::i18n::trn("{n} application uninstalled", "{n} applications uninstalled",
                                               static_cast<uint64_t>(m_result.removedCount));
        if (m_result.freedBytes > 0) {
            m_result.summary += " (" +
                                cutefish::i18n::format(cutefish::i18n::tr("{size} freed"),
                                                       {{"size", formatSize(m_result.freedBytes)}}) +
                                ")";
        }
    } else if (!m_result.success) {
        m_result.summary = cutefish::i18n::tr("Could not complete uninstallation");
    }

    auto cb = std::move(onFinished);
    UninstallResult res = std::move(m_result);
    if (cb)
        cb(res);
}

} // namespace cutefish_apps
