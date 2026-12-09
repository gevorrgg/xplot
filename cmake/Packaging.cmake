# Install rules and installers (CPack) for the desktop application.
#
#   cmake --build build --target package      (or packaging/package.sh, package.bat)
#
# produces, in build/packages/:
#   macOS    XPlot-<version>-macOS.dmg     drag-to-Applications disk image
#   Windows  XPlot-<version>-Windows.exe   installer (NSIS): Program Files,
#                                                        Start menu, desktop shortcut,
#                                                        uninstaller in "Apps & features"
#            XPlot-<version>-Windows.zip   portable version
#   Linux    xplot-<version>-linux-<arch>.run   universal installer
#            xplot_<version>_<arch>.deb         Debian, Ubuntu, Mint…
#            xplot-<version>-1.<arch>.rpm       Fedora, openSUSE… (needs rpmbuild)
#
# Third-party libraries are linked statically (FetchContent builds them as
# static libraries and EXCLUDE_FROM_ALL keeps their own install rules out), so
# a package only contains the executable, its assets and desktop integration.

set(GC_PACKAGING_DIR ${PROJECT_SOURCE_DIR}/packaging)

# ---------------------------------------------------------------------------
# Install layout
# ---------------------------------------------------------------------------
if(APPLE)
    # The bundle is self-contained: assets, icon and licenses are already inside it.
    install(TARGETS xplot BUNDLE DESTINATION .)

elseif(WIN32)
    # Portable layout: XPlot.exe with assets/ next to it.
    install(TARGETS xplot RUNTIME DESTINATION .)
    install(DIRECTORY ${PROJECT_SOURCE_DIR}/assets/ DESTINATION assets)
    install(FILES ${PROJECT_SOURCE_DIR}/LICENSE DESTINATION . RENAME LICENSE.txt)
    install(FILES ${PROJECT_SOURCE_DIR}/THIRD-PARTY-LICENSES.txt DESTINATION .)

    # Ship the Visual C++ runtime DLLs next to the executable ("app-local"
    # deployment), so the app runs on machines without the VC++ redistributable.
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION .)
    include(InstallRequiredSystemLibraries)

else()
    # Freedesktop layout (/usr or /usr/local).
    include(GNUInstallDirs)
    install(TARGETS xplot RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    install(DIRECTORY ${PROJECT_SOURCE_DIR}/assets/
            DESTINATION ${CMAKE_INSTALL_DATADIR}/xplot/assets)
    install(FILES ${PROJECT_SOURCE_DIR}/LICENSE ${PROJECT_SOURCE_DIR}/THIRD-PARTY-LICENSES.txt
            DESTINATION ${CMAKE_INSTALL_DATADIR}/xplot)
    install(FILES ${GC_PACKAGING_DIR}/linux/xplot.desktop
            DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    foreach(size 16 32 48 64 128 256 512)
        install(FILES ${GC_PACKAGING_DIR}/icons/icon-${size}.png
                DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/${size}x${size}/apps
                RENAME xplot.png)
    endforeach()
endif()

# ---------------------------------------------------------------------------
# CPack
# ---------------------------------------------------------------------------
set(CPACK_PACKAGE_NAME "${GC_APP_NAME}")
set(CPACK_PACKAGE_VENDOR "XPlot contributors")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "${PROJECT_DESCRIPTION}")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_RESOURCE_FILE_LICENSE ${PROJECT_SOURCE_DIR}/LICENSE)  # the Windows installer shows it
set(CPACK_PACKAGE_INSTALL_DIRECTORY "${GC_APP_NAME}")
set(CPACK_PACKAGE_EXECUTABLES "${GC_APP_EXECUTABLE};${GC_APP_NAME}")  # Start-menu entry
set(CPACK_PACKAGE_DIRECTORY ${PROJECT_BINARY_DIR}/packages)
set(CPACK_STRIP_FILES ON)
set(CPACK_VERBATIM_VARIABLES ON)

if(APPLE)
    set(CPACK_SYSTEM_NAME macOS)
    set(CPACK_GENERATOR DragNDrop)
    set(CPACK_DMG_VOLUME_NAME "${GC_APP_NAME}")
    set(CPACK_DMG_FORMAT UDZO)
    # DragNDrop adds the "Applications" shortcut to the image by itself.

elseif(WIN32)
    set(CPACK_SYSTEM_NAME Windows)
    set(CPACK_GENERATOR ZIP)

    # NSIS installer. package.ps1 installs NSIS; CPack only needs makensis.
    set(program_files_x86 "ProgramFiles(x86)")
    find_program(GC_MAKENSIS makensis
        PATHS "$ENV{ProgramFiles}/NSIS" "$ENV{${program_files_x86}}/NSIS")
    if(GC_MAKENSIS)
        list(APPEND CPACK_GENERATOR NSIS)
    else()
        message(STATUS "NSIS not found: only the portable .zip will be created")
    endif()

    set(CPACK_NSIS_PACKAGE_NAME "${GC_APP_NAME}")
    set(CPACK_NSIS_DISPLAY_NAME "${GC_APP_NAME}")
    set(CPACK_NSIS_INSTALL_ROOT "$PROGRAMFILES64")
    set(CPACK_NSIS_EXECUTABLES_DIRECTORY ".")           # the exe is in the root
    set(CPACK_NSIS_MUI_ICON   ${GC_PACKAGING_DIR}/windows/app.ico)
    set(CPACK_NSIS_MUI_UNIICON ${GC_PACKAGING_DIR}/windows/app.ico)
    set(CPACK_NSIS_INSTALLED_ICON_NAME "${GC_APP_EXECUTABLE}.exe")  # Apps & features
    set(CPACK_NSIS_MUI_FINISHPAGE_RUN "${GC_APP_EXECUTABLE}.exe")   # "Run now" checkbox
    # One registry key for all versions, so an upgrade finds and replaces the old one.
    set(CPACK_PACKAGE_INSTALL_REGISTRY_KEY "${GC_APP_NAME}")
    set(CPACK_NSIS_ENABLE_UNINSTALL_BEFORE_INSTALL ON)
    set(CPACK_NSIS_MANIFEST_DPI_AWARE ON)               # crisp installer on high-DPI
    set(CPACK_NSIS_BRANDING_TEXT "${GC_APP_NAME} ${PROJECT_VERSION}")
    # Desktop shortcut (the Start-menu one comes from CPACK_PACKAGE_EXECUTABLES).
    set(CPACK_NSIS_CREATE_ICONS_EXTRA
        "CreateShortCut '$DESKTOP\\${GC_APP_NAME}.lnk' '$INSTDIR\\${GC_APP_EXECUTABLE}.exe'")
    set(CPACK_NSIS_DELETE_ICONS_EXTRA
        "Delete '$DESKTOP\\${GC_APP_NAME}.lnk'")

else()
    # File names without spaces, e.g. xplot-2.3.3-linux-x86_64.
    set(CPACK_PACKAGE_FILE_NAME
        "xplot-${PROJECT_VERSION}-linux-${CMAKE_SYSTEM_PROCESSOR}")
    set(CPACK_PACKAGING_INSTALL_PREFIX /usr)
    set(CPACK_PACKAGE_CONTACT "XPlot contributors")
    set(CPACK_PACKAGE_DESCRIPTION
        "Plot several functions of x at once, typed from the keyboard and shown as typeset formulas.")

    # Universal self-extracting installer (.run): any distribution, installs
    # for the current user without root or system-wide with sudo.
    set(CPACK_GENERATOR External DEB)
    set(CPACK_EXTERNAL_ENABLE_STAGING ON)
    set(CPACK_EXTERNAL_PACKAGE_SCRIPT ${GC_PACKAGING_DIR}/linux/MakeRunInstaller.cmake)
    set(CPACK_GC_INSTALLER_TEMPLATE ${GC_PACKAGING_DIR}/linux/installer.sh.in)
    set(CPACK_GC_ARCH ${CMAKE_SYSTEM_PROCESSOR})

    # .deb — CPack writes it itself; dpkg-shlibdeps (from dpkg-dev), when
    # present, derives the exact library dependencies from the binary.
    set(CPACK_DEBIAN_PACKAGE_NAME xplot)
    set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
    set(CPACK_DEBIAN_PACKAGE_SECTION math)
    find_program(GC_DPKG dpkg)
    if(NOT GC_DPKG)
        # CPack asks dpkg for the architecture; name it ourselves elsewhere.
        if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$")
            set(CPACK_DEBIAN_PACKAGE_ARCHITECTURE amd64)
        elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64)$")
            set(CPACK_DEBIAN_PACKAGE_ARCHITECTURE arm64)
        endif()
    endif()
    find_program(GC_DPKG_SHLIBDEPS dpkg-shlibdeps)
    if(GC_DPKG_SHLIBDEPS)
        set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
    else()
        set(CPACK_DEBIAN_PACKAGE_DEPENDS
            "libc6, libgl1, libx11-6, libxcursor1, libxi6, libxrandr2, libudev1")
    endif()

    # .rpm — needs rpmbuild (package rpm-build), installed by packaging/package.sh on
    # Fedora and openSUSE. Library dependencies are detected automatically.
    find_program(GC_RPMBUILD rpmbuild)
    if(GC_RPMBUILD)
        list(APPEND CPACK_GENERATOR RPM)
        set(CPACK_RPM_PACKAGE_NAME xplot)
        set(CPACK_RPM_PACKAGE_LICENSE MIT)
        set(CPACK_RPM_FILE_NAME RPM-DEFAULT)
        set(CPACK_RPM_PACKAGE_GROUP "Applications/Engineering")
        # Directories owned by the system's filesystem package.
        set(CPACK_RPM_EXCLUDE_FROM_AUTO_FILELIST_ADDITION
            /usr/share/applications /usr/share/icons /usr/share/icons/hicolor)
    endif()
endif()

include(CPack)
