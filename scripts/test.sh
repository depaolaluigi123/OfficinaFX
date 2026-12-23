#!/usr/bin/env bash
# Runs the tests on an EXISTING build for the system this script runs on (build it first with
# scripts/build.sh --build-only). Build folders: Windows build, Linux build-linux-<variant>, macOS
# build-macos. On Linux the first argument can name the variant (default: standard), whose tests run
# in its container (also the <variant>-32bit ones); "native" tests the build made without Docker
# (build-linux). On Windows, "32bit" tests the 32-bit build (build-windows-32bit).
# The results are written as JUnit XML in test-results/<system>/junit.xml.
set -euo pipefail
OFX_MODE=test
SCRIPTS_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
. "$SCRIPTS_DIR/common.sh"

variant=""
if [ "$(uname -s)" = Linux ]; then
  variant=standard
  case "${1:-}" in
    standard|old_distros|manylinux2014|standard-32bit|old_distros-32bit|manylinux2014-32bit|native)
      variant="$1"; shift ;;
  esac
fi
bits=""
case "$(uname -s)" in
  MINGW*|MSYS*|CYGWIN*) [ "${1:-}" != 32bit ] || { bits=32bit; shift; } ;;
esac
ofx_parse_options "$@"
if [ -n "$variant" ] && [ "$variant" != native ]; then
  . "$SCRIPTS_DIR/linux/variants.sh"
  ofx_require docker "Install Docker, or test a build made without it: scripts/test.sh native"
  ofx_docker_run "$variant" test "$@"
  exit
fi
ofx_system_info
if [ -n "$bits" ]; then SYSTEM_BUILD_DIR="$ROOT_DIR/build-windows-32bit"; SYSTEM="$SYSTEM-32bit"; fi
ofx_need_display ${variant:+"$variant"} "$@"
ofx_require ctest "It comes with CMake"
ofx_run_tests "$SYSTEM_BUILD_DIR" "$SYSTEM${variant:+-$variant}"
