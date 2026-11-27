# CuteUninstaller

Native Wayland/Skia application uninstaller for **Cutefish OS**, built in C++20 on top of `CutefishToolkit` and `CutefishToolkitBase`.

<p align="center">
  <img src="docs/screenshots/light.png" alt="CuteUninstaller Light Mode" width="49%" />
  <img src="docs/screenshots/dark.png" alt="CuteUninstaller Dark Mode (Multi-selection)" width="49%" />
</p>

## Features

- **Unified Package Discovery:** Automatically scans installed software from **APT (`dpkg`)**, **Flatpak** (user & system), **Snap**, **AppImage**, **Cargo**, and standalone **Local** `.desktop` launchers.
- **Single & Batch Uninstallation:** Check multiple applications across different package managers and remove them in one pass via native PolicyKit (`pkexec`) authentication, automatically reloading the entire catalog once finished.
- **Native Cutefish UI:** Matches Cutefish Files conventions with borderless frosted `HeaderBackdrop` top/bottom overlays, zebra-striped rows, glass buttons and dropdowns (including tinted glass destructive buttons), `128×128` detail icon, stacked multi-selection icon summary, global menu bar, right-click context menu, resizable inspector split, and native `AboutDialog`.
- **Full Localization (`gettext`):** Uses `cutefish::i18n` with included translations for English, Spanish (`es`), French (`fr`), German (`de`), and Brazilian Portuguese (`pt_BR`), adapting dynamically when the session language changes.

## Screenshots

| Light Mode | Dark Mode (Multi-Selection) |
| --- | --- |
| ![Light Mode](docs/screenshots/light.png) | ![Dark Mode](docs/screenshots/dark.png) |

## Dependencies

On Cutefish OS (Debian Trixie):
- `cmake` (>= 3.20)
- `g++` (C++20)
- `gettext`
- `cutefish-toolkit`
- `libicu-dev`

## Build & Install

```bash
cmake -S . -B build -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build -j"$(nproc)"
sudo cmake --install build
```

To run directly from the build tree without installing:

```bash
./build/cuteuninstaller
```

## Translations

```bash
cmake --build build --target update-translations
cmake --build build --target check-translations
```

## Author & License

- **Author:** Joseba Gómez ([https://www.josebagomez.com](https://www.josebagomez.com))
- **License:** [BSD-3-Clause](LICENSE)
