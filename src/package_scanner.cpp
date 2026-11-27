// SPDX-License-Identifier: BSD-3-Clause

#include "package_scanner.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <unordered_map>
#include <unordered_set>

#include "base/desktop_entry.h"
#include "base/file.h"
#include "base/i18n.h"
#include "base/json.h"
#include "base/paths.h"
#include "base/strings.h"

namespace fs = std::filesystem;

namespace cutefish_apps {

namespace {

struct DpkgMeta
{
    std::string package;
    std::string version;
    std::string architecture;
    std::string section;
    std::string description;
    std::string homepage;
    uint64_t installedSizeBytes = 0;
    int64_t installTimestamp = 0;
};

int64_t fileMtime(const std::string& path)
{
    struct stat st{};
    if (::stat(path.c_str(), &st) == 0)
        return static_cast<int64_t>(st.st_mtime);
    return 0;
}

uint64_t fileSizeSafe(const fs::path& p)
{
    std::error_code ec;
    auto sz = fs::file_size(p, ec);
    return ec ? 0ULL : static_cast<uint64_t>(sz);
}

std::string realPathSafe(const std::string& path)
{
    if (path.empty())
        return {};
    std::error_code ec;
    fs::path canonical = fs::weakly_canonical(fs::path(path), ec);
    if (!ec)
        return canonical.string();
    return path;
}

std::string runCommandCapture(const std::string& program, const std::vector<std::string>& args)
{
    const std::string exe = cutefish::base::paths::findExecutable(program);
    if (exe.empty())
        return {};

    int pipefd[2];
    if (::pipe(pipefd) != 0)
        return {};

    pid_t pid = ::fork();
    if (pid < 0) {
        ::close(pipefd[0]);
        ::close(pipefd[1]);
        return {};
    }

    if (pid == 0) {
        ::close(pipefd[0]);
        ::dup2(pipefd[1], STDOUT_FILENO);
        ::close(pipefd[1]);
        ::setenv("LC_ALL", "C", 1);

        std::vector<char*> argv;
        argv.reserve(args.size() + 2);
        argv.push_back(const_cast<char*>(exe.c_str()));
        for (const auto& a : args)
            argv.push_back(const_cast<char*>(a.c_str()));
        argv.push_back(nullptr);

        ::execv(exe.c_str(), argv.data());
        ::_exit(127);
    }

    ::close(pipefd[1]);
    std::string output;
    char buf[4096];
    ssize_t n = 0;
    while ((n = ::read(pipefd[0], buf, sizeof(buf))) > 0)
        output.append(buf, static_cast<size_t>(n));
    ::close(pipefd[0]);

    int status = 0;
    ::waitpid(pid, &status, 0);
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0)
        return {};
    return output;
}

uint64_t parseHumanSizeToBytes(std::string_view text)
{
    std::string cleaned;
    cleaned.reserve(text.size());
    for (char c : text) {
        if (c == ',')
            cleaned.push_back('.');
        else if (static_cast<unsigned char>(c) == 0xC2 || static_cast<unsigned char>(c) == 0xA0)
            cleaned.push_back(' ');
        else
            cleaned.push_back(c);
    }

    std::istringstream iss(cleaned);
    double value = 0.0;
    std::string unit;
    if (!(iss >> value))
        return 0;
    iss >> unit;

    std::string lowerUnit = cutefish::base::strings::toAsciiLower(unit);
    if (lowerUnit == "b" || lowerUnit.empty())
        return static_cast<uint64_t>(value);
    if (lowerUnit == "kb" || lowerUnit == "kib" || lowerUnit == "k")
        return static_cast<uint64_t>(value * 1024.0);
    if (lowerUnit == "mb" || lowerUnit == "mib" || lowerUnit == "m")
        return static_cast<uint64_t>(value * 1024.0 * 1024.0);
    if (lowerUnit == "gb" || lowerUnit == "gib" || lowerUnit == "g")
        return static_cast<uint64_t>(value * 1024.0 * 1024.0 * 1024.0);
    return static_cast<uint64_t>(value);
}

std::unordered_map<std::string, DpkgMeta> parseDpkgStatus()
{
    std::unordered_map<std::string, DpkgMeta> result;
    std::ifstream file("/var/lib/dpkg/status");
    if (!file.is_open())
        return result;

    DpkgMeta current;
    bool installed = false;
    bool inDescription = false;
    std::string descExtra;

    auto flush = [&]() {
        if (!current.package.empty() && installed) {
            if (!descExtra.empty()) {
                if (!current.description.empty())
                    current.description += " — ";
                current.description += descExtra;
            }
            std::string listPath = "/var/lib/dpkg/info/" + current.package + ".list";
            int64_t mtime = fileMtime(listPath);
            if (mtime == 0 && !current.architecture.empty()) {
                listPath = "/var/lib/dpkg/info/" + current.package + ":" + current.architecture + ".list";
                mtime = fileMtime(listPath);
            }
            current.installTimestamp = mtime;
            result[current.package] = std::move(current);
        }
        current = DpkgMeta{};
        installed = false;
        inDescription = false;
        descExtra.clear();
    };

    std::string line;
    while (std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();

        if (line.empty()) {
            flush();
            continue;
        }

        if (inDescription && (line[0] == ' ' || line[0] == '\t')) {
            auto trimmed = cutefish::base::strings::trimmed(line);
            if (trimmed != "." && descExtra.empty())
                descExtra = std::string(trimmed);
            continue;
        }
        inDescription = false;

        auto colon = line.find(':');
        if (colon == std::string::npos)
            continue;

        std::string_view key(line.data(), colon);
        std::string_view val = cutefish::base::strings::trimmed(std::string_view(line).substr(colon + 1));

        if (key == "Package") {
            current.package = std::string(val);
        } else if (key == "Status") {
            installed = (val.find("installed") != std::string_view::npos);
        } else if (key == "Version") {
            current.version = std::string(val);
        } else if (key == "Architecture") {
            current.architecture = std::string(val);
        } else if (key == "Section") {
            current.section = std::string(val);
        } else if (key == "Homepage") {
            current.homepage = std::string(val);
        } else if (key == "Installed-Size") {
            if (auto kb = cutefish::base::strings::toNumber<uint64_t>(val))
                current.installedSizeBytes = (*kb) * 1024ULL;
        } else if (key == "Description") {
            current.description = std::string(val);
            inDescription = true;
        }
    }
    flush();
    return result;
}

struct DpkgOwnerIndex
{
    std::unordered_map<std::string, std::string> desktopToPackage;
    std::unordered_map<std::string, std::string> binaryToPackage;
};

DpkgOwnerIndex buildDpkgOwnerIndex(const std::unordered_set<std::string>& wantedDesktops,
                                   const std::unordered_set<std::string>& wantedBinaries)
{
    DpkgOwnerIndex index;
    const fs::path infoDir("/var/lib/dpkg/info");
    std::error_code ec;
    if (!fs::exists(infoDir, ec))
        return index;

    std::string line;
    line.reserve(256);

    for (const auto& entry : fs::directory_iterator(infoDir, ec)) {
        if (!entry.is_regular_file(ec))
            continue;
        const std::string filename = entry.path().filename().string();
        if (!cutefish::base::strings::endsWith(filename, ".list"))
            continue;

        std::string pkgName = filename.substr(0, filename.size() - 5);
        auto archColon = pkgName.find(':');
        if (archColon != std::string::npos)
            pkgName = pkgName.substr(0, archColon);

        std::ifstream listFile(entry.path());
        if (!listFile.is_open())
            continue;

        while (std::getline(listFile, line)) {
            if (line.empty())
                continue;
            if (line.back() == '\r')
                line.pop_back();

            if (cutefish::base::strings::endsWith(line, ".desktop")) {
                if (wantedDesktops.contains(line))
                    index.desktopToPackage[line] = pkgName;
            } else if (wantedBinaries.contains(line)) {
                index.binaryToPackage.try_emplace(line, pkgName);
            }
        }
    }

    return index;
}

std::optional<cutefish::base::DesktopEntry> readDesktopFile(const std::string& id, const std::string& path)
{
    auto contents = cutefish::base::file::read(path);
    if (!contents)
        return std::nullopt;
    return cutefish::base::DesktopEntry::parse(id, path, *contents);
}

std::string stripAppImageSuffix(std::string filename)
{
    std::string lower = cutefish::base::strings::toAsciiLower(filename);
    if (cutefish::base::strings::endsWith(lower, ".appimage"))
        filename.resize(filename.size() - 9);
    // Trim version/arch suffixes like "-1.0.0-x86_64" nicely if desired, or keep readable
    std::replace(filename.begin(), filename.end(), '_', ' ');
    return filename;
}

void scanFlatpakApps(std::vector<InstalledApp>& out,
                     const std::unordered_map<std::string, cutefish::base::DesktopEntry>& desktopById)
{
    std::string raw = runCommandCapture(
        "flatpak", {"list", "--app", "--columns=application,name,version,size,installation"});
    if (raw.empty())
        return;

    std::istringstream iss(raw);
    std::string line;
    while (std::getline(iss, line)) {
        if (line.empty())
            continue;
        auto cols = cutefish::base::strings::split(line, '\t', cutefish::base::strings::SplitBehavior::KeepEmptyParts);
        if (cols.empty())
            continue;

        const std::string appId = std::string(cutefish::base::strings::trimmed(cols[0]));
        if (appId.empty())
            continue;

        InstalledApp app;
        app.id = "flatpak:" + appId;
        app.packageName = appId;
        app.name = (cols.size() > 1 && !cols[1].empty()) ? std::string(cutefish::base::strings::trimmed(cols[1])) : appId;
        app.version = (cols.size() > 2 && !cols[2].empty()) ? std::string(cutefish::base::strings::trimmed(cols[2])) : "latest";
        app.sizeBytes = (cols.size() > 3) ? parseHumanSizeToBytes(cols[3]) : 0;
        const std::string installScope = (cols.size() > 4) ? cutefish::base::strings::toAsciiLower(cols[4]) : "system";
        app.flatpakUserScope = (installScope.find("user") != std::string::npos);
        app.manager = PackageManager::Flatpak;
        app.architecture = "x86_64";
        app.section = app.flatpakUserScope
                          ? cutefish::i18n::tr("Flatpak (User)")
                          : cutefish::i18n::tr("Flatpak (System)");

        const std::string baseDir = app.flatpakUserScope
                                        ? (cutefish::base::paths::dataHome() + "/flatpak")
                                        : "/var/lib/flatpak";
        app.executablePath = baseDir + "/app/" + appId;
        app.installTimestamp = fileMtime(app.executablePath + "/current/active");
        if (app.installTimestamp == 0)
            app.installTimestamp = fileMtime(app.executablePath);

        if (auto it = desktopById.find(appId + ".desktop"); it != desktopById.end()) {
            const auto& de = it->second;
            if (!de.name.empty())
                app.name = de.name;
            app.iconName = de.icon;
            app.desktopFilePath = de.path;
            app.description = !de.comment.empty() ? de.comment : de.genericName;
        }
        if (app.iconName.empty())
            app.iconName = appId;
        if (app.description.empty())
            app.description = cutefish::i18n::format(
                cutefish::i18n::tr("Application packaged with Flatpak ({id})."), {{"id", appId}});

        out.push_back(std::move(app));
    }
}

void scanSnapApps(std::vector<InstalledApp>& out,
                  const std::unordered_map<std::string, cutefish::base::DesktopEntry>& snapDesktopsByPrefix)
{
    std::string raw = runCommandCapture("snap", {"list"});
    if (raw.empty())
        return;

    static const std::unordered_set<std::string> kBaseSnaps = {
        "bare", "core", "core18", "core20", "core22", "core24", "snapd",
        "gtk-common-themes", "snapd-desktop-integration"
    };

    std::istringstream iss(raw);
    std::string line;
    bool first = true;
    while (std::getline(iss, line)) {
        if (first) {
            first = false;
            continue;
        }
        auto cols = cutefish::base::strings::splitWhitespace(line);
        if (cols.size() < 3)
            continue;

        const std::string snapName = cols[0];
        const std::string version = cols[1];
        const std::string rev = cols[2];

        auto desktopIt = snapDesktopsByPrefix.find(snapName);
        if (kBaseSnaps.contains(snapName) && desktopIt == snapDesktopsByPrefix.end())
            continue;

        InstalledApp app;
        app.id = "snap:" + snapName;
        app.packageName = snapName;
        app.name = snapName;
        app.version = version;
        app.manager = PackageManager::Snap;
        app.executablePath = "/snap/" + snapName + "/current";
        app.architecture = "amd64";
        app.section = "Snap (Rev " + rev + ")";

        const std::string snapBlob = "/var/lib/snapd/snaps/" + snapName + "_" + rev + ".snap";
        app.sizeBytes = fileSizeSafe(snapBlob);
        app.installTimestamp = fileMtime(snapBlob);
        if (app.installTimestamp == 0)
            app.installTimestamp = fileMtime(app.executablePath);

        if (desktopIt != snapDesktopsByPrefix.end()) {
            const auto& de = desktopIt->second;
            if (!de.name.empty())
                app.name = de.name;
            app.iconName = de.icon;
            app.desktopFilePath = de.path;
            app.description = !de.comment.empty() ? de.comment : de.genericName;
        }
        if (app.iconName.empty())
            app.iconName = snapName;
        if (app.description.empty())
            app.description = cutefish::i18n::format(
                cutefish::i18n::tr("Sandboxed Snap package at /snap/{name}."), {{"name", snapName}});

        out.push_back(std::move(app));
    }
}

void scanCargoApps(std::vector<InstalledApp>& out)
{
    const std::string home = cutefish::base::paths::home();
    if (home.empty())
        return;

    const fs::path cargoBinDir = fs::path(home) / ".cargo" / "bin";
    std::error_code ec;
    if (!fs::exists(cargoBinDir, ec))
        return;

    std::unordered_set<std::string> trackedBins;
    const std::string cratesJsonPath = (fs::path(home) / ".cargo" / ".crates2.json").string();
    if (auto jsonText = cutefish::base::file::read(cratesJsonPath)) {
        if (auto root = cutefish::base::json::Value::parse(*jsonText); root && root->isObject()) {
            const auto& installs = (*root)["installs"];
            if (installs.isObject()) {
                for (const auto& [crateKey, meta] : installs.toObject()) {
                    // Key format: "crate-name 1.2.3 (source)"
                    auto parts = cutefish::base::strings::splitWhitespace(crateKey);
                    if (parts.empty())
                        continue;
                    const std::string crateName = parts[0];
                    const std::string crateVersion = parts.size() > 1 ? parts[1] : "0.0.0";

                    uint64_t totalBytes = 0;
                    int64_t newestMtime = 0;
                    std::string firstExe;
                    if (meta.isObject() && meta["bins"].isArray()) {
                        for (const auto& binVal : meta["bins"].toArray()) {
                            const std::string binName = binVal.toString();
                            if (binName.empty())
                                continue;
                            trackedBins.insert(binName);
                            const fs::path binPath = cargoBinDir / binName;
                            if (fs::exists(binPath, ec)) {
                                if (firstExe.empty())
                                    firstExe = binPath.string();
                                totalBytes += fileSizeSafe(binPath);
                                newestMtime = std::max(newestMtime, fileMtime(binPath.string()));
                            }
                        }
                    }

                    if (firstExe.empty())
                        continue;

                    InstalledApp app;
                    app.id = "cargo:" + crateName;
                    app.name = crateName;
                    app.packageName = crateName;
                    app.version = crateVersion;
                    app.sizeBytes = totalBytes;
                    app.installTimestamp = newestMtime;
                    app.manager = PackageManager::Cargo;
                    app.executablePath = firstExe;
                    app.iconName = "utilities-terminal";
                    app.architecture = "Rust / Cargo";
                    app.section = "crates.io";
                    app.description = cutefish::i18n::format(
                        cutefish::i18n::tr("Tool or application built and installed with Cargo ({name})."),
                        {{"name", crateName}});
                    out.push_back(std::move(app));
                }
            }
        }
    }

    // Fallback: any standalone non-rustup binaries in ~/.cargo/bin
    static const std::unordered_set<std::string> kToolchainBins = {
        "cargo", "cargo-clippy", "cargo-fmt", "cargo-miri", "clippy-driver",
        "rls", "rust-analyzer", "rust-gdb", "rust-gdbgui", "rust-lldb",
        "rustc", "rustdoc", "rustfmt", "rustup"
    };

    for (const auto& entry : fs::directory_iterator(cargoBinDir, ec)) {
        if (!entry.is_regular_file(ec))
            continue;
        const std::string binName = entry.path().filename().string();
        if (trackedBins.contains(binName) || kToolchainBins.contains(binName))
            continue;
        if (::access(entry.path().c_str(), X_OK) != 0)
            continue;

        InstalledApp app;
        app.id = "cargo:" + binName;
        app.name = binName;
        app.packageName = binName;
        app.version = "local";
        app.sizeBytes = fileSizeSafe(entry.path());
        app.installTimestamp = fileMtime(entry.path().string());
        app.manager = PackageManager::Cargo;
        app.executablePath = entry.path().string();
        app.iconName = "utilities-terminal";
        app.architecture = "Rust / Cargo";
        app.section = "Cargo binary";
        app.description = cutefish::i18n::format(
            cutefish::i18n::tr("Binary installed in ~/.cargo/bin/{name}."), {{"name", binName}});
        out.push_back(std::move(app));
    }
}

void scanAppImageFiles(std::vector<InstalledApp>& out,
                       const std::unordered_map<std::string, cutefish::base::DesktopEntry>& appImageDesktops)
{
    const std::string home = cutefish::base::paths::home();
    std::vector<fs::path> searchDirs = {
        fs::path("/Applications"),
        fs::path("/opt"),
    };
    if (!home.empty()) {
        searchDirs.push_back(fs::path(home) / "Applications");
        searchDirs.push_back(fs::path(home) / ".local" / "bin");
    }

    std::unordered_set<std::string> seenCanonical;
    std::error_code ec;

    auto addAppImage = [&](const fs::path& filePath, const cutefish::base::DesktopEntry* linkedDesktop) {
        const std::string canonical = realPathSafe(filePath.string());
        if (!seenCanonical.insert(canonical).second)
            return;

        InstalledApp app;
        app.id = "appimage:" + canonical;
        app.packageName = filePath.filename().string();
        app.name = stripAppImageSuffix(app.packageName);
        app.version = "AppImage";
        app.sizeBytes = fileSizeSafe(filePath);
        app.installTimestamp = fileMtime(filePath.string());
        app.manager = PackageManager::AppImage;
        app.executablePath = filePath.string();
        app.architecture = "x86_64";
        app.section = "Portable AppImage";
        app.iconName = "application-x-executable";

        if (linkedDesktop) {
            if (!linkedDesktop->name.empty())
                app.name = linkedDesktop->name;
            if (!linkedDesktop->icon.empty())
                app.iconName = linkedDesktop->icon;
            app.desktopFilePath = linkedDesktop->path;
            app.description = !linkedDesktop->comment.empty() ? linkedDesktop->comment : linkedDesktop->genericName;
        }
        if (app.description.empty())
            app.description = cutefish::i18n::format(
                cutefish::i18n::tr("Portable AppImage application located in {dir}."),
                {{"dir", filePath.parent_path().string()}});

        out.push_back(std::move(app));
    };

    for (const auto& dir : searchDirs) {
        if (!fs::exists(dir, ec))
            continue;
        for (const auto& entry : fs::recursive_directory_iterator(
                 dir, fs::directory_options::skip_permission_denied, ec)) {
            if (ec)
                break;
            if (!entry.is_regular_file(ec))
                continue;
            const std::string lower = cutefish::base::strings::toAsciiLower(entry.path().filename().string());
            if (!cutefish::base::strings::endsWith(lower, ".appimage"))
                continue;

            const std::string canonical = realPathSafe(entry.path().string());
            auto deIt = appImageDesktops.find(canonical);
            addAppImage(entry.path(), deIt != appImageDesktops.end() ? &deIt->second : nullptr);
        }
    }

    for (const auto& [canonicalPath, de] : appImageDesktops) {
        if (seenCanonical.contains(canonicalPath))
            continue;
        if (fs::exists(canonicalPath, ec))
            addAppImage(fs::path(canonicalPath), &de);
    }
}

} // namespace

std::vector<InstalledApp> PackageScanner::scanAll()
{
    std::vector<InstalledApp> result;

    const std::string userAppsDir = cutefish::base::paths::dataHome() + "/applications";
    const std::string userFlatpakApps = cutefish::base::paths::dataHome() + "/flatpak/exports/share/applications";
    const std::string sysFlatpakApps = "/var/lib/flatpak/exports/share/applications";
    const std::string snapAppsDir = "/var/lib/snapd/desktop/applications";

    std::vector<std::string> desktopDirs = {
        userAppsDir,
        "/usr/local/share/applications",
        "/usr/share/applications",
        userFlatpakApps,
        sysFlatpakApps,
        snapAppsDir,
    };

    std::unordered_map<std::string, cutefish::base::DesktopEntry> flatpakDesktopById;
    std::unordered_map<std::string, cutefish::base::DesktopEntry> snapDesktopByPrefix;
    std::unordered_map<std::string, cutefish::base::DesktopEntry> appImageDesktops;
    std::vector<cutefish::base::DesktopEntry> remainingDesktops;
    std::unordered_set<std::string> seenDesktopIds;

    std::error_code ec;
    for (const std::string& dir : desktopDirs) {
        if (!fs::exists(dir, ec))
            continue;

        for (const auto& entry : fs::directory_iterator(dir, fs::directory_options::skip_permission_denied, ec)) {
            if (!entry.is_regular_file(ec) && !entry.is_symlink(ec))
                continue;
            const std::string filename = entry.path().filename().string();
            if (!cutefish::base::strings::endsWith(filename, ".desktop"))
                continue;

            const std::string fullPath = entry.path().string();
            auto parsed = readDesktopFile(filename, fullPath);
            if (!parsed)
                continue;

            if (dir == userFlatpakApps || dir == sysFlatpakApps) {
                flatpakDesktopById.try_emplace(filename, *parsed);
                continue;
            }
            if (dir == snapAppsDir) {
                // Snap desktop files are usually <snap>_<app>.desktop
                auto underscore = filename.find('_');
                std::string snapPrefix = (underscore != std::string::npos) ? filename.substr(0, underscore) : filename;
                snapDesktopByPrefix.try_emplace(snapPrefix, *parsed);
                continue;
            }

            if (!seenDesktopIds.insert(filename).second)
                continue;

            if (parsed->hidden || parsed->noDisplay || !parsed->shouldShow())
                continue;

            auto cmd = parsed->command();
            if (!cmd.empty()) {
                std::string lowerCmd = cutefish::base::strings::toAsciiLower(cmd[0]);
                if (cutefish::base::strings::endsWith(lowerCmd, ".appimage")) {
                    appImageDesktops.try_emplace(realPathSafe(cmd[0]), *parsed);
                    continue;
                }
            }

            remainingDesktops.push_back(std::move(*parsed));
        }
    }

    // Collect exact desktop paths & executables to resolve via dpkg in one fast pass
    std::unordered_set<std::string> wantedDesktops;
    std::unordered_set<std::string> wantedBinaries;
    for (const auto& de : remainingDesktops) {
        wantedDesktops.insert(de.path);
        wantedDesktops.insert(realPathSafe(de.path));
        auto cmd = de.command();
        if (!cmd.empty()) {
            const std::string execPath = cutefish::base::paths::findExecutable(cmd[0]);
            if (!execPath.empty()) {
                wantedBinaries.insert(execPath);
                wantedBinaries.insert(realPathSafe(execPath));
            }
        }
    }

    const auto dpkgOwners = buildDpkgOwnerIndex(wantedDesktops, wantedBinaries);
    const auto dpkgStatus = parseDpkgStatus();

    // 1. Scan Flatpak, Snap, Cargo, AppImage
    scanFlatpakApps(result, flatpakDesktopById);
    scanSnapApps(result, snapDesktopByPrefix);
    scanCargoApps(result);
    scanAppImageFiles(result, appImageDesktops);

    // 2. Scan APT & Local desktop applications
    std::unordered_set<std::string> seenAptIds;
    for (const auto& de : remainingDesktops) {
        std::string pkgName;
        if (auto it = dpkgOwners.desktopToPackage.find(de.path); it != dpkgOwners.desktopToPackage.end()) {
            pkgName = it->second;
        } else {
            const std::string realDesktop = realPathSafe(de.path);
            if (auto itReal = dpkgOwners.desktopToPackage.find(realDesktop); itReal != dpkgOwners.desktopToPackage.end())
                pkgName = itReal->second;
        }

        std::string execResolved;
        auto cmd = de.command();
        if (!cmd.empty()) {
            execResolved = cutefish::base::paths::findExecutable(cmd[0]);
            if (pkgName.empty() && !execResolved.empty()) {
                if (auto itBin = dpkgOwners.binaryToPackage.find(execResolved); itBin != dpkgOwners.binaryToPackage.end()) {
                    pkgName = itBin->second;
                } else {
                    const std::string realBin = realPathSafe(execResolved);
                    if (auto itRealBin = dpkgOwners.binaryToPackage.find(realBin); itRealBin != dpkgOwners.binaryToPackage.end())
                        pkgName = itRealBin->second;
                }
            }
        }

        // Skip entries whose TryExec is missing on disk
        if (!de.tryExec.empty() && cutefish::base::paths::findExecutable(de.tryExec).empty())
            continue;

        if (!pkgName.empty()) {
            auto metaIt = dpkgStatus.find(pkgName);
            const std::string uniqueKey = "apt:" + pkgName + ":" + de.id;
            if (!seenAptIds.insert(uniqueKey).second)
                continue;

            InstalledApp app;
            app.id = uniqueKey;
            app.name = !de.name.empty() ? de.name : pkgName;
            app.packageName = pkgName;
            app.manager = PackageManager::Apt;
            app.desktopFilePath = de.path;
            app.executablePath = !execResolved.empty() ? execResolved : (!cmd.empty() ? cmd[0] : de.path);
            app.iconName = de.icon;

            if (metaIt != dpkgStatus.end()) {
                app.version = metaIt->second.version;
                app.sizeBytes = metaIt->second.installedSizeBytes;
                app.installTimestamp = metaIt->second.installTimestamp;
                app.architecture = metaIt->second.architecture;
                app.section = metaIt->second.section;
                app.homepage = metaIt->second.homepage;
                app.description = !de.comment.empty() ? de.comment : metaIt->second.description;
            } else {
                app.version = "—";
                app.installTimestamp = fileMtime(de.path);
                app.description = de.comment;
            }
            if (app.description.empty())
                app.description = !de.genericName.empty()
                                      ? de.genericName
                                      : cutefish::i18n::format(
                                            cutefish::i18n::tr("Application installed via APT ({pkg})."),
                                            {{"pkg", pkgName}});

            result.push_back(std::move(app));
        } else {
            // Standalone / manual local application
            InstalledApp app;
            app.id = "local:" + de.path;
            app.name = de.name;
            app.packageName = de.id;
            app.version = cutefish::i18n::tr("Local");
            app.manager = PackageManager::Local;
            app.desktopFilePath = de.path;
            app.executablePath = !execResolved.empty() ? execResolved : (!cmd.empty() ? cmd[0] : de.path);
            app.iconName = de.icon;
            app.installTimestamp = fileMtime(de.path);
            if (!execResolved.empty())
                app.sizeBytes = fileSizeSafe(execResolved);
            app.architecture = "local";
            app.section = cutefish::i18n::tr("Local entry");
            app.description = !de.comment.empty()
                                  ? de.comment
                                  : (!de.genericName.empty()
                                         ? de.genericName
                                         : cutefish::i18n::format(cutefish::i18n::tr("Launcher at {path}."),
                                                                  {{"path", de.path}}));

            result.push_back(std::move(app));
        }
    }

    return result;
}

} // namespace cutefish_apps
