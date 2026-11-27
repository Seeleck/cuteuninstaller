// SPDX-License-Identifier: BSD-3-Clause

#include "app_entry.h"

#include <algorithm>

#include "base/i18n.h"
#include "base/locale.h"

namespace cutefish_apps {

std::string packageManagerName(PackageManager manager)
{
    switch (manager) {
    case PackageManager::All:
        return cutefish::i18n::tr("All");
    case PackageManager::Apt:
        return "APT";
    case PackageManager::Flatpak:
        return "Flatpak";
    case PackageManager::Snap:
        return "Snap";
    case PackageManager::AppImage:
        return "AppImage";
    case PackageManager::Cargo:
        return "Cargo";
    case PackageManager::Local:
        return cutefish::i18n::tr("Local");
    }
    return cutefish::i18n::tr("Unknown");
}

std::string formatSize(uint64_t bytes)
{
    if (bytes == 0)
        return "—";

    const auto& loc = cutefish::base::Locale::system();
    const int precision = (bytes >= 1000ULL * 1024ULL * 1024ULL) ? 2 : 0;
    return loc.formattedDataSize(static_cast<int64_t>(bytes), precision,
                                 cutefish::base::Locale::DataSizeFormat::Traditional);
}

std::string formatDate(int64_t timestamp)
{
    if (timestamp <= 0)
        return "—";

    const auto dt = cutefish::base::DateTime::fromSecondsSinceEpoch(timestamp);
    return cutefish::base::Locale::system().toString(dt.date, "d MMM yyyy");
}

} // namespace cutefish_apps
