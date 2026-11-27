// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "app_entry.h"

namespace cutefish::base {
class Process;
}

namespace cutefish_apps {

struct UninstallResult
{
    bool success = false;
    int removedCount = 0;
    uint64_t freedBytes = 0;
    std::string summary;
    std::string errorDetails;
};

class PackageUninstaller
{
public:
    PackageUninstaller();
    ~PackageUninstaller();

    bool isBusy() const { return m_busy; }

    void uninstall(std::vector<InstalledApp> apps);

    std::function<void(const std::string& statusText)> onProgress;
    std::function<void(const UninstallResult& result)> onFinished;

private:
    struct Step
    {
        std::string label;
        std::string program;
        std::vector<std::string> arguments;
        std::vector<std::string> extraFilesToRemove;
        int appCount = 0;
        uint64_t bytes = 0;
        bool inProcessFileRemoval = false;
    };

    void runNextStep();
    void finishAll();

    bool m_busy = false;
    std::vector<Step> m_steps;
    size_t m_currentIndex = 0;
    std::unique_ptr<cutefish::base::Process> m_process;
    UninstallResult m_result;
};

} // namespace cutefish_apps
