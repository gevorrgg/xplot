#!/usr/bin/env bash
# Shared logic for the scripts in scripts/ and packaging/: installs every dependency the project
# needs, starting from a machine with nothing installed, then configures and
# builds the project.
#
# This file is meant to be sourced, not executed.
#
# What gets installed:
#   * a C++23 compiler (+ make)       — Xcode Command Line Tools / system packages
#   * windowing/OpenGL dev headers    — Linux only, needed by SFML
#   * CMake >= 3.28                   — downloaded into .tools/ if missing or too old
#   * SFML, ImGui, ImGui-SFML, muparser, GoogleTest
#                                     — downloaded by CMake itself (FetchContent)
#
# Environment overrides:
#   BUILD_DIR   build directory          (default: <project>/build)
#   BUILD_TYPE  CMake build type         (default: Release)
#   CXX, CC     compilers to use         (default: auto-detected)
#   GC_SANITIZE sanitizers to build with (default: none), e.g. thread

set -euo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TOOLS_DIR="$PROJECT_ROOT/.tools"
BUILD_DIR="${BUILD_DIR:-$PROJECT_ROOT/build}"
BUILD_TYPE="${BUILD_TYPE:-Release}"

readonly CMAKE_MIN_VERSION="3.28.0"
readonly CMAKE_DOWNLOAD_VERSION="3.31.6"

# Set by the functions below.
CMAKE=""
CTEST=""
CPACK=""

# --- Output ------------------------------------------------------------------

log()  { printf '\033[1;34m==>\033[0m %s\n' "$*"; }
warn() { printf '\033[1;33mwarning:\033[0m %s\n' "$*" >&2; }
die()  { printf '\033[1;31merror:\033[0m %s\n' "$*" >&2; exit 1; }

# --- Helpers -----------------------------------------------------------------

has() { command -v "$1" >/dev/null 2>&1; }

# Runs a command as root, through sudo if needed.
as_root() {
    if [ "$(id -u)" -eq 0 ]; then
        "$@"
    elif has sudo; then
        sudo "$@"
    else
        die "Root privileges are required to run: $*  (install sudo or run as root)"
    fi
}

# version_ge A B — true if version A >= version B (compares major.minor.patch).
version_ge() {
    awk -v a="$1" -v b="$2" 'BEGIN {
        split(a, x, "."); split(b, y, ".");
        for (i = 1; i <= 3; i++) {
            if (x[i] + 0 > y[i] + 0) exit 0;
            if (x[i] + 0 < y[i] + 0) exit 1;
        }
        exit 0
    }'
}

cpu_count() {
    if has nproc; then nproc
    elif has sysctl; then sysctl -n hw.ncpu
    else echo 4
    fi
}

# --- Operating system --------------------------------------------------------

detect_platform() {
    case "$(uname -s)" in
        Darwin) PLATFORM="macos" ;;
        Linux)
            if   has apt-get; then PLATFORM="apt"
            elif has dnf;     then PLATFORM="dnf"
            elif has pacman;  then PLATFORM="pacman"
            elif has zypper;  then PLATFORM="zypper"
            else die "Unsupported Linux distribution: no apt-get, dnf, pacman or zypper found."
            fi ;;
        *) die "Unsupported operating system: $(uname -s). Use macOS or Linux (on Windows: WSL)." ;;
    esac
}

# Installs only the packages from the list that are not installed yet, so
# repeated runs do not ask for a password.
install_packages() {
    local missing=()
    local pkg
    for pkg in "$@"; do
        case "$PLATFORM" in
            apt)    dpkg -s "$pkg" >/dev/null 2>&1 || missing+=("$pkg") ;;
            dnf|zypper) rpm -q "$pkg" >/dev/null 2>&1 || missing+=("$pkg") ;;
            pacman) pacman -Q "$pkg" >/dev/null 2>&1 || missing+=("$pkg") ;;
        esac
    done
    [ "${#missing[@]}" -eq 0 ] && return 0

    log "Installing system packages: ${missing[*]}"
    case "$PLATFORM" in
        apt)
            as_root apt-get update
            as_root env DEBIAN_FRONTEND=noninteractive \
                apt-get install -y --no-install-recommends "${missing[@]}" ;;
        dnf)    as_root dnf install -y "${missing[@]}" ;;
        pacman) as_root pacman -Sy --needed --noconfirm "${missing[@]}" ;;
        zypper) as_root zypper --non-interactive install "${missing[@]}" ;;
    esac
}

install_system_dependencies() {
    case "$PLATFORM" in
        macos)
            # Provides clang, make, git and the macOS SDK. curl and tar are built in.
            if ! xcode-select -p >/dev/null 2>&1; then
                log "Installing the Xcode Command Line Tools"
                xcode-select --install >/dev/null 2>&1 || true
                die "Finish the installation in the dialog that just opened, then run this script again."
            fi ;;
        apt)
            install_packages build-essential curl ca-certificates tar gzip git \
                libx11-dev libxrandr-dev libxcursor-dev libxi-dev libudev-dev libgl1-mesa-dev ;;
        dnf)
            install_packages gcc gcc-c++ make curl tar gzip git \
                libX11-devel libXrandr-devel libXcursor-devel libXi-devel systemd-devel mesa-libGL-devel ;;
        pacman)
            install_packages base-devel curl tar gzip git \
                libx11 libxrandr libxcursor libxi systemd-libs mesa ;;
        zypper)
            install_packages gcc gcc-c++ make curl tar gzip git \
                libX11-devel libXrandr-devel libXcursor-devel libXi-devel systemd-devel Mesa-libGL-devel ;;
    esac
}

# --- C++23 compiler ----------------------------------------------------------

# True if $1 compiles a program using C++23 library features the project needs.
supports_cxx23() {
    local compiler="$1"
    has "$compiler" || return 1
    local dir
    dir="$(mktemp -d)"
    cat > "$dir/probe.cpp" <<'EOF'
#include <expected>
#include <format>
#include <numbers>
int main() {
    std::expected<double, int> value = std::numbers::pi;
    return std::format("{:.2f}", *value) == "3.14" ? 0 : 1;
}
EOF
    local result=1
    if "$compiler" -std=c++23 "$dir/probe.cpp" -o "$dir/probe" >/dev/null 2>&1 && "$dir/probe"; then
        result=0
    fi
    rm -rf "$dir"
    return "$result"
}

# The C compiler that belongs to a C++ compiler: g++-13 → gcc-13, clang++ → clang.
c_compiler_for() {
    case "$1" in
        *clang++*) echo "${1/clang++/clang}" ;;
        *g++*)     echo "${1/g++/gcc}" ;;
        *c++)      echo "${1%c++}cc" ;;
        *)         echo "cc" ;;
    esac
}

find_cxx23_compiler() {
    local candidate
    for candidate in ${CXX:-} c++ g++-15 g++-14 g++-13 clang++-20 clang++-19 clang++-18 clang++-17 g++ clang++; do
        if supports_cxx23 "$candidate"; then
            export CXX="$candidate"
            export CC="${CC:-$(c_compiler_for "$candidate")}"
            return 0
        fi
    done
    return 1
}

# True if the apt repositories offer a package with exactly this name. (apt
# treats an unknown name containing '+' as a regular expression and would
# install unrelated packages that match it.)
apt_package_exists() {
    apt-cache show "$1" 2>/dev/null | grep -qx "Package: $1"
}

# Prints the newest g++ with C++23 support that apt can install, if any.
newest_apt_gxx() {
    local candidate
    for candidate in g++-15 g++-14 g++-13; do
        if apt_package_exists "$candidate"; then
            echo "$candidate"
            return
        fi
    done
}

ensure_compiler() {
    if find_cxx23_compiler; then
        log "C++ compiler: $CXX ($("$CXX" --version | head -n 1))"
        return
    fi

    # The default compiler is too old: try a newer one from the package manager.
    case "$PLATFORM" in
        macos)
            die "Your Apple Clang does not support C++23. Update Xcode / the Command Line Tools (Xcode 15+ required)." ;;
        apt)
            log "The default g++ is too old for C++23, installing a newer one"
            as_root apt-get update
            local gxx
            gxx="$(newest_apt_gxx)"
            if [ -z "$gxx" ] && grep -qi ubuntu /etc/os-release; then
                # Older Ubuntu releases: newer GCC comes from the toolchain PPA.
                install_packages software-properties-common gpg-agent
                as_root add-apt-repository -y ppa:ubuntu-toolchain-r/test
                gxx="$(newest_apt_gxx)"
            fi
            [ -n "$gxx" ] && install_packages "$gxx" ;;
        dnf)    install_packages gcc-c++ ;;
        pacman) install_packages gcc ;;
        zypper) install_packages gcc13-c++ ;;
    esac

    find_cxx23_compiler || die "No C++23 compiler found (GCC 13+ or Clang 17+ is required)."
    log "C++ compiler: $CXX ($("$CXX" --version | head -n 1))"
}

# --- CMake -------------------------------------------------------------------

cmake_version_of() { "$1" --version 2>/dev/null | head -n 1 | awk '{print $3}'; }

# Downloads the official CMake binaries into .tools/ — no root needed, and it
# works even where the distribution ships an older CMake (e.g. Ubuntu 22.04).
download_cmake() {
    local version="$CMAKE_DOWNLOAD_VERSION"
    local archive root binary

    case "$(uname -s)-$(uname -m)" in
        Darwin-*)       archive="cmake-$version-macos-universal" ;;
        Linux-x86_64)   archive="cmake-$version-linux-x86_64" ;;
        Linux-aarch64|Linux-arm64) archive="cmake-$version-linux-aarch64" ;;
        *) die "No prebuilt CMake for $(uname -s) $(uname -m); install CMake $CMAKE_MIN_VERSION+ manually." ;;
    esac

    root="$TOOLS_DIR/$archive"
    if [ "$(uname -s)" = "Darwin" ]; then
        binary="$root/CMake.app/Contents/bin/cmake"
    else
        binary="$root/bin/cmake"
    fi

    if [ ! -x "$binary" ]; then
        log "Downloading CMake $version"
        mkdir -p "$TOOLS_DIR"
        curl -fL --progress-bar \
            "https://github.com/Kitware/CMake/releases/download/v$version/$archive.tar.gz" \
            | tar -xz -C "$TOOLS_DIR"
    fi
    CMAKE="$binary"
}

ensure_cmake() {
    local system_cmake version
    system_cmake="$(command -v cmake || true)"
    version="$( [ -n "$system_cmake" ] && cmake_version_of "$system_cmake" || true)"

    if [ -n "$version" ] && version_ge "$version" "$CMAKE_MIN_VERSION" && [ -z "${GC_FORCE_LOCAL_CMAKE:-}" ]; then
        CMAKE="$system_cmake"
    else
        if [ -z "$version" ]; then
            log "CMake is not installed"
        elif ! version_ge "$version" "$CMAKE_MIN_VERSION"; then
            log "System CMake $version is older than $CMAKE_MIN_VERSION"
        fi
        download_cmake
    fi

    CTEST="$(dirname "$CMAKE")/ctest"
    CPACK="$(dirname "$CMAKE")/cpack"
    log "CMake: $CMAKE ($(cmake_version_of "$CMAKE"))"
}

# --- Build -------------------------------------------------------------------

# Prepares the whole toolchain. Safe to run repeatedly: nothing is reinstalled.
bootstrap() {
    detect_platform
    install_system_dependencies
    ensure_compiler
    ensure_cmake
}

# build_target <target> — configures (downloading the C++ libraries on the
# first run) and builds one target.
build_target() {
    local target="$1"

    log "Configuring (the first run downloads SFML, ImGui, muparser and GoogleTest)"
    "$CMAKE" -S "$PROJECT_ROOT" -B "$BUILD_DIR" -DCMAKE_BUILD_TYPE="$BUILD_TYPE" -DGC_BUILD_TESTS=ON \
        -DGC_SANITIZE="${GC_SANITIZE:-}"

    log "Building $target (the first build takes a few minutes)"
    "$CMAKE" --build "$BUILD_DIR" --target "$target" --parallel "$(cpu_count)"
}
