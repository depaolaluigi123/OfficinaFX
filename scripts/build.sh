#!/usr/bin/env bash
# Builds the suite by calling the script of each operating system: scripts/<system>/build.sh
set -euo pipefail
SCRIPTS_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
. "$SCRIPTS_DIR/common.sh"

usage() {
  cat <<'HELP'
Usage: scripts/build.sh [all|windows|linux|macos] [options]

Without a system name (or with "all") it builds for every system this computer can build for:
  on Windows   windows, plus linux when WSL has a Linux distribution
  on Linux     linux (three variants, in Docker containers)
  on macOS     macos
For Linux you can also name one variant: linux [standard|old_distros|manylinux2014|native]
(native = without Docker) or a 32-bit one: linux [all-32bit|standard-32bit|old_distros-32bit|
manylinux2014-32bit]. 32-bit Windows plugins: windows 32bit. The result is one compressed file per system or variant in dist/.
The others are listed as skipped: each system's plugins need that system's compiler and SDK.

HELP
  ofx_options_help
}

case "$(uname -s)" in
  MINGW*|MSYS*|CYGWIN*) host=windows ;;
  Linux)                host=linux ;;
  Darwin)               host=macos ;;
  *)                    ofx_die "unsupported system: $(uname -s)" ;;
esac

targets="windows linux macos"
explicit=0
case "${1:-}" in
  all) shift ;;
  windows|linux|macos) targets="$1"; explicit=1; shift ;;
  -h|--help) usage; exit 0 ;;
esac

has_wsl() { [ "$host" = windows ] && command -v wsl.exe >/dev/null 2>&1 && wsl.exe -e true >/dev/null 2>&1; }

built="" skipped="" failed=""
for target in $targets; do
  if [ "$target" = "$host" ]; then
    run=(bash "$SCRIPTS_DIR/$target/build.sh")
  elif [ "$target" = linux ] && has_wsl; then
    wsl_dir="$(MSYS_NO_PATHCONV=1 wsl.exe -e wslpath -a "$(cygpath -m "$SCRIPTS_DIR")" | tr -d '\r')"
    run=(env MSYS_NO_PATHCONV=1 wsl.exe -e bash "$wsl_dir/linux/build.sh")
    # Without Docker in WSL, build with the compiler and the libraries of that distribution.
    if [ "$explicit" -eq 0 ] && ! wsl.exe -e docker info >/dev/null 2>&1; then run+=(native); fi
  else
    skipped="$skipped $target"
    continue
  fi
  echo
  ofx_info "===== $target ====="
  if "${run[@]}" "$@"; then built="$built $target"; else failed="$failed $target"; fi
done

echo
[ -z "$built" ]   || ofx_info "Built:$built"
[ -z "$skipped" ] || ofx_info "Skipped (not possible on this computer):$skipped"
[ -z "$failed" ]  || ofx_die "failed:$failed"
[ "$explicit" -eq 0 ] || [ -n "$built" ] || exit 1
