#!/usr/bin/env bash
# Builds the VST3 and LV2 plugins for Windows, 64-bit (x64, default) or, with the first argument "32bit",
# 32-bit (Win32). Run it in Git Bash. Usage: windows/build.sh [32bit] [options]
# Needs Visual Studio 2022 or its Build Tools ("Desktop development with C++"), CMake and Git (Git Bash has tar and xz).
set -euo pipefail
. "$(dirname "${BASH_SOURCE[0]}")/../common.sh"
bits=64bit
if [ "${1:-}" = 32bit ]; then bits=32bit; shift; fi
ofx_parse_options "$@"
if [ "$bits" = 32bit ] && [ "$INSTALL" -eq 1 ]; then
  ofx_die "--install and --system are not available for 32bit: the plugins would replace the 64-bit ones. Copy them by hand to C:\\Program Files (x86)\\Common Files\\VST3 and LV2"
fi

case "$(uname -s)" in
  MINGW*|MSYS*|CYGWIN*) ;;
  *) ofx_die "the Windows plugins can only be built on Windows" ;;
esac

vswhere="/c/Program Files (x86)/Microsoft Visual Studio/Installer/vswhere.exe"
vs_path=""
if [ -x "$vswhere" ]; then
  vs_path="$("$vswhere" -products '*' -version '[17.0,18.0)' -latest -property installationPath \
    -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 | tr -d '\r')"
fi
[ -n "$vs_path" ] || ofx_die "Visual Studio 2022 with the C++ tools was not found"

# Fall back to the CMake bundled with Visual Studio.
if ! command -v cmake >/dev/null 2>&1; then
  PATH="$PATH:$(cygpath -u "$vs_path")/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin"
fi
ofx_require cmake "Install it from https://cmake.org"
ofx_require git "Install it from https://git-scm.com"
ofx_require_archivers

install_dir="$(cygpath -u "${LOCALAPPDATA:?}")/Programs/Common/VST3"
if [ "$bits" = 32bit ]; then
  ofx_build "$ROOT_DIR/build-windows-32bit" windows-32bit "$install_dir" OfficinaFX-windows-32bit \
    -G "Visual Studio 17 2022" -A Win32
else
  ofx_build "$ROOT_DIR/build" windows "$install_dir" OfficinaFX-windows-64bit \
    -G "Visual Studio 17 2022" -A x64
fi
