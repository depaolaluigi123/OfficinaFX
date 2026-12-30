#!/usr/bin/env bash
# Builds the VST3 and LV2 plugins for Linux (x86, 64-bit and 32-bit) in Docker containers, one per variant:
#   standard       Debian 11, for current distributions
#   old_distros    Debian 10, for older distributions
#   manylinux2014  CentOS 7, maximum compatibility
# Each one also exists as <variant>-32bit (i686, for 32-bit hosts). Without a variant name it
# builds the three 64-bit ones; "all-32bit" builds the three 32-bit ones. "native" builds on this system without Docker,
# with the libraries installed here: the result is meant for this computer.
set -euo pipefail
. "$(dirname "${BASH_SOURCE[0]}")/../common.sh"
. "$(dirname "${BASH_SOURCE[0]}")/variants.sh"

variant=all
case "${1:-}" in
  all|all-32bit|native|standard|old_distros|manylinux2014|standard-32bit|old_distros-32bit|manylinux2014-32bit)
    variant="$1"; shift ;;
  -h|--help) echo "Usage: linux/build.sh [all|all-32bit|standard|old_distros|manylinux2014|native] [options]"
             echo "       linux/build.sh [standard-32bit|old_distros-32bit|manylinux2014-32bit] [options]"
             echo "The 32-bit variants cannot be used with --install or --system (they would replace the 64-bit plugins)."
             ofx_options_help; exit 0 ;;
esac
ofx_parse_options "$@"
[ "$(uname -s)" = Linux ] || ofx_die "the Linux plugins can only be built on Linux (or in WSL)"
install_dir="$HOME/.vst3"

if [ "$variant" = native ]; then
  missing=""
  for tool in cmake git pkg-config c++; do
    command -v "$tool" >/dev/null 2>&1 || missing="$missing $tool"
  done
  command -v xz >/dev/null 2>&1 || missing="$missing xz"
  if command -v pkg-config >/dev/null 2>&1; then
    for lib in alsa freetype2 fontconfig x11 xext xinerama xrandr xcursor xcomposite xrender gl; do
      pkg-config --exists "$lib" || missing="$missing $lib"
    done
  fi
  if [ -n "$missing" ]; then
    echo "Missing:$missing" >&2
    echo "On Debian/Ubuntu install everything with:" >&2
    echo "  sudo apt install build-essential cmake git pkg-config libasound2-dev libfreetype6-dev \\" >&2
    echo "    libfontconfig1-dev libx11-dev libxext-dev libxinerama-dev libxrandr-dev libxcursor-dev \\" >&2
    echo "    libxcomposite-dev libxrender-dev libgl1-mesa-dev xz-utils" >&2
    exit 1
  fi
  # The editor tests open windows: without a display they need a virtual one (xvfb).
  if [ "$RUN_TESTS" -eq 1 ] && [ "$BUILD_ONLY" -eq 0 ]; then ofx_need_display native "$@"; fi
  ofx_build "$ROOT_DIR/build-linux" linux-native "$install_dir" "OfficinaFX-linux-$(uname -m)-native"
  exit 0
fi

[ "$(uname -m)" = x86_64 ] || ofx_die "the containers are x86_64 only: use 'scripts/linux/build.sh native'"
ofx_require docker "Install Docker, or use 'scripts/linux/build.sh native' to build without it"

case "$variant" in
  *-32bit) [ "$INSTALL" -eq 0 ] ||
    ofx_die "--install and --system are not available for the 32-bit variants: they would replace the 64-bit plugins" ;;
esac

# The plugins are installed by this script, not in the container (which has another home folder).
options=()
for option in "$@"; do
  case "$option" in --install|--system) ;; *) options+=("$option") ;; esac
done

variants="$variant"
[ "$variant" != all ] || variants="$OFX_LINUX_VARIANTS"
[ "$variant" != all-32bit ] || variants="$OFX_LINUX_VARIANTS_32BIT"
failed=""
for v in $variants; do
  echo
  ofx_info "----- Linux: $v -----"
  ofx_docker_run "$v" build ${options[@]+"${options[@]}"} || failed="$failed $v"
done
[ -z "$failed" ] || ofx_die "failed Linux variants:$failed"

if [ "$INSTALL" -eq 1 ]; then
  [ "$variant" != all ] || variant=standard
  ofx_install "$ROOT_DIR/build-linux-$variant/package/OfficinaFX" "$install_dir"
fi
