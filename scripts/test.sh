#!/usr/bin/env bash
# Installs every dependency, builds the GoogleTest unit tests and runs them.
#
# Usage: ./scripts/test.sh [ctest arguments...]
#   ./scripts/test.sh                 run all tests
#   ./scripts/test.sh -R Formatter    run only tests whose name matches "Formatter"
#
# Works on a clean macOS or Linux machine; see scripts/common.sh for what gets
# installed. No graphical display is needed.

source "$(dirname "${BASH_SOURCE[0]}")/common.sh"

bootstrap
build_target gc_tests

log "Running the unit tests"
"$CTEST" --test-dir "$BUILD_DIR" --output-on-failure --parallel "$(cpu_count)" "$@"
