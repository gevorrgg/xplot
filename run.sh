#!/usr/bin/env bash
# Installs every dependency, builds XPlot and starts it.
#
# Usage: ./run.sh
#
# Works on a clean macOS or Linux machine; see scripts/common.sh for what gets
# installed. Later runs only rebuild what changed and start the app.

source "$(dirname "${BASH_SOURCE[0]}")/scripts/common.sh"

bootstrap
build_target xplot

if [ "$(uname -s)" = "Linux" ] && [ -z "${DISPLAY:-}" ] && [ -z "${WAYLAND_DISPLAY:-}" ]; then
    warn "No graphical display detected (DISPLAY/WAYLAND_DISPLAY are unset); the window may fail to open."
fi

log "Starting XPlot"
# The build writes the executable's path (inside the .app bundle on macOS).
app="$(cat "$BUILD_DIR/app-path.txt")"
exec "$app"
