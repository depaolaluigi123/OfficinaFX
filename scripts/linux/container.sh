#!/usr/bin/env bash
# Runs inside the container started by ofx_docker_run (variants.sh); the project is at /src.
# Usage: container.sh <variant> <build|test> [options]
set -euo pipefail
variant="$1"
OFX_MODE="$2"
. "$(dirname "${BASH_SOURCE[0]}")/../common.sh"
ofx_parse_options "${@:3}"
if [ "$OFX_MODE" = test ] || { [ "$RUN_TESTS" -eq 1 ] && [ "$BUILD_ONLY" -eq 0 ]; }; then
  ofx_need_display "$@"
fi

build_dir="$ROOT_DIR/build-linux-$variant"
if [ "$OFX_MODE" = test ]; then
  ofx_run_tests "$build_dir" "linux-$variant"
else
  # Archive name: OfficinaFX-linux-<64bit|32bit>[-<variant>]. The bitness comes from the variant
  # name: in a 32-bit container on a 64-bit kernel `uname -m` still says x86_64.
  . "$(dirname "${BASH_SOURCE[0]}")/variants.sh"
  base="${variant%-32bit}"
  suffix="-$base"
  [ "$base" != standard ] || suffix=""
  ofx_build "$build_dir" "linux-$variant" "" "OfficinaFX-linux-$(ofx_variant_bits "$variant")bit$suffix"
fi
