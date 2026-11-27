// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <vector>

#include "app_entry.h"

namespace cutefish_apps {

class PackageScanner
{
public:
    static std::vector<InstalledApp> scanAll();
};

} // namespace cutefish_apps
