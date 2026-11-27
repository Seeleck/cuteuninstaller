// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstdint>
#include <string>

namespace cutefish_apps {

enum class PackageManager {
    All = 0,
    Apt,
    Flatpak,
    Snap,
    AppImage,
    Cargo,
    Local,
};

enum class SortField {
    Size = 0,
    Name,
    InstallDate,
    Manager,
};

struct InstalledApp
{
    std::string id;
    std::string name;
    std::string packageName;
    std::string version;
    uint64_t sizeBytes = 0;
    int64_t installTimestamp = 0;
    PackageManager manager = PackageManager::Apt;
    std::string executablePath;
    std::string desktopFilePath;
    std::string iconName;
    std::string architecture;
    std::string section;
    std::string description;
    std::string homepage;
    bool flatpakUserScope = false;
};

std::string packageManagerName(PackageManager manager);
std::string formatSize(uint64_t bytes);
std::string formatDate(int64_t timestamp);

} // namespace cutefish_apps
