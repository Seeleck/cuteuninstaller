cmake_minimum_required(VERSION 3.20)
project(cutefish-apps VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(GNUInstallDirs)
find_package(CutefishToolkit REQUIRED)

add_executable(cuteuninstaller
    src/main.cpp
    src/app_entry.cpp
    src/package_scanner.cpp
    src/package_uninstaller.cpp
    src/ui_theme_colors.cpp
    src/pill_button.cpp
    src/app_list_row.cpp
    src/detail_panel.cpp
    src/main_window.cpp
)

target_include_directories(cuteuninstaller PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_definitions(cuteuninstaller PRIVATE
    CUTEFISH_APPS_VERSION="${PROJECT_VERSION}"
    CUTEFISH_APPS_LOCAL_LOCALE_DIR="${CMAKE_CURRENT_BINARY_DIR}/locale"
    CUTEFISH_APPS_ICON_PATH="${CMAKE_CURRENT_SOURCE_DIR}/data/cuteuninstaller.svg"
    CUTEFISH_APPS_INSTALLED_ICON_PATH="${CMAKE_INSTALL_FULL_DATADIR}/icons/hicolor/scalable/apps/cuteuninstaller.svg"
)
target_link_libraries(cuteuninstaller PRIVATE
    Cutefish::Toolkit
    Cutefish::ToolkitBase
)

target_compile_options(cuteuninstaller PRIVATE -Wall -Wextra)

cutefish_add_translations(cutefish-apps
    SOURCES src
    DESKTOP_FILES data/CuteUninstaller.desktop
)

# Allow running directly from the build directory with full gettext translations
file(GLOB _po_files CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/po/*.po)
foreach(_po_file ${_po_files})
    get_filename_component(_lang ${_po_file} NAME_WE)
    add_custom_command(TARGET cuteuninstaller POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_CURRENT_BINARY_DIR}/locale/${_lang}/LC_MESSAGES
        COMMAND ${CMAKE_COMMAND} -E create_symlink
                ../cutefish-apps.mo
                ${CMAKE_CURRENT_BINARY_DIR}/locale/${_lang}/LC_MESSAGES/cutefish-apps.mo
    )
endforeach()

install(TARGETS cuteuninstaller RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/CuteUninstaller.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES data/cuteuninstaller.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
