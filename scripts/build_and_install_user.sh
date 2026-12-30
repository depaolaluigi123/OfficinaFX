#!/usr/bin/env bash
# Builds ONLY the version for this computer and installs the VST3 plugins in the "OfficinaFX"
# folder inside the VST3 folder of the current user, and the LV2 plugins directly in the LV2 folder
# of the current user, where the DAWs look for them. Linux: the first
# variant that this system supports (standard, then old_distros, then manylinux2014).
# build_and_install_user_vst3.sh and build_and_install_user_lv2.sh do the same for one format only (--format).
set -euo pipefail
SCRIPTS_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
. "$SCRIPTS_DIR/common.sh"

case "${1:-}" in
  -h|--help)
    echo "Usage: build_and_install_user.sh [options]"
    echo
    echo "Builds only the version for this computer, then installs the plugins for the current user in:"
    echo "  Linux    ~/.vst3/OfficinaFX (VST3) and ~/.lv2 (LV2)"
    echo "  Windows  %LOCALAPPDATA%\\Programs\\Common\\VST3\\OfficinaFX (VST3) and %APPDATA%\\LV2 (LV2)"
    echo "  macOS    ~/Library/Audio/Plug-Ins/VST3/OfficinaFX (VST3) and ~/Library/Audio/Plug-Ins/LV2 (LV2)"
    echo "The OfficinaFX folder is emptied and the 'Officina *.lv2' plugins are removed before the copy; with --only"
    echo "only the chosen plugins are replaced. If a test fails, nothing is removed or installed."
    echo "Only one format: build_and_install_user_vst3.sh or build_and_install_user_lv2.sh (or --format vst3|lv2)."
    echo "For all the users of this computer: build_and_install_system.sh."
    echo
    ofx_options_help
    exit 0 ;;
esac

# ofx_host_variant: the Linux variant for this computer.
ofx_host_variant() {
  local glibc v
  [ "$(uname -m)" = x86_64 ] || { echo native; return; }
  glibc="$(getconf GNU_LIBC_VERSION 2>/dev/null | awk '{ print $2 }')" || true
  [ -n "$glibc" ] || ofx_die "this system does not use glibc: the Linux plugins cannot run on it"
  for v in $OFX_LINUX_VARIANTS; do
    ofx_linux_variant "$v"
    if [ "$(printf '%s\n%s\n' "$MAX_GLIBC" "$glibc" | sort -V | head -n 1)" = "$MAX_GLIBC" ]; then
      echo "$v"
      return
    fi
  done
  ofx_die "glibc $glibc is too old: at least 2.17 is needed"
}

ofx_system_info
args=()
if [ "$SYSTEM" = linux ]; then
  . "$SCRIPTS_DIR/linux/variants.sh"
  variant="$(ofx_host_variant)"
  ofx_info "Linux variant for this computer: $variant"
  args+=("$variant")
fi
exec bash "$SCRIPTS_DIR/$SYSTEM/build.sh" ${args[@]+"${args[@]}"} "$@" --install
