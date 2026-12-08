#!/usr/bin/env bash
# Installs every dependency and generates the documentation: one HTML site
# with the README, the architecture notes and the API reference built from the
# Doxygen comments in src/.
#
# Usage: ./scripts/docs.sh [--open]
#   ./scripts/docs.sh           generate into build/docs/html
#   ./scripts/docs.sh --open    generate, then open it in the browser
#
# Works on a clean macOS or Linux machine; see scripts/common.sh for what gets
# installed. Doxygen is installed too (on macOS through Homebrew); Graphviz is
# used for class and include diagrams when it is present.

source "$(dirname "${BASH_SOURCE[0]}")/common.sh"

open_after=false
for argument in "$@"; do
    case "$argument" in
        --open) open_after=true ;;
        -h|--help) sed -n '2,12p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
        *) die "Unknown argument: $argument (see ./scripts/docs.sh --help)" ;;
    esac
done

ensure_doxygen() {
    if has doxygen; then
        log "Doxygen: $(doxygen --version)"
        return
    fi
    case "$PLATFORM" in
        macos)
            has brew || die "Doxygen is not installed. Install Homebrew (https://brew.sh) and run this script again, or install Doxygen from https://www.doxygen.nl."
            log "Installing Doxygen"
            brew install doxygen ;;
        *)
            install_packages doxygen graphviz ;;
    esac
    has doxygen || die "Doxygen could not be installed."
    log "Doxygen: $(doxygen --version)"
}

bootstrap
ensure_doxygen
has dot || warn "Graphviz is not installed: the documentation will have no diagrams."

build_target docs

index="$BUILD_DIR/docs/html/index.html"
[ -f "$index" ] || die "Doxygen finished, but $index was not created."
log "Documentation: $index"

if "$open_after"; then
    case "$(uname -s)" in
        Darwin) open "$index" ;;
        *) has xdg-open && xdg-open "$index" >/dev/null 2>&1 || warn "Open $index in a browser." ;;
    esac
fi
