#!/usr/bin/env bash
# Installs every dependency, builds the app in Release mode and creates the
# platform's installers in build/packages/:
#
#   macOS    Graphing Calculator-<version>-macOS.dmg
#   Linux    graphing-calculator-<version>-linux-<arch>.run   (universal installer)
#            .deb, and .rpm on Fedora/openSUSE
#
# On Windows use package.bat (or package.ps1) instead.
#
# Usage: ./package.sh

source "$(dirname "${BASH_SOURCE[0]}")/scripts/common.sh"

bootstrap

# Tools the Linux package formats need: dpkg-shlibdeps computes the .deb's
# library dependencies, rpmbuild creates the .rpm. The static libstdc++ lets
# the app run on distributions with an older C++ runtime (Debian/Ubuntu and
# Arch ship it with the compiler).
case "$PLATFORM" in
    apt)    install_packages dpkg-dev file ;;
    dnf)    install_packages rpm-build libstdc++-static ;;
    zypper) install_packages rpm-build ;;
esac

build_target graphing_calculator

log "Creating installers"
(cd "$BUILD_DIR" && "$CPACK" -C "$BUILD_TYPE")
rm -f "$BUILD_DIR"/packages/*.json   # metadata from CPack's External generator (.run)

log "Done. Packages:"
ls -1 "$BUILD_DIR/packages" | grep -v '^_CPack_Packages$' | sed 's/^/    /'
