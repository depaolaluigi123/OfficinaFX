#!/usr/bin/env bash
# Builds the VST3 and LV2 plugins for macOS as universal binaries (Apple Silicon + Intel, 64-bit only: macOS has no 32-bit support).
# Needs the Xcode command line tools (xcode-select --install), CMake and xz (brew install xz).
set -euo pipefail
. "$(dirname "${BASH_SOURCE[0]}")/../common.sh"
ofx_parse_options "$@"

[ "$(uname -s)" = Darwin ] || ofx_die "the macOS plugins can only be built on a Mac"
xcode-select -p >/dev/null 2>&1 || ofx_die "install the Xcode command line tools: xcode-select --install"
ofx_require cmake "Install it with 'brew install cmake' or from https://cmake.org"
ofx_require git "It comes with the Xcode command line tools"
ofx_require_archivers

# Also read by the nested build of JUCE's own tools, which does not get the -D options.
export MACOSX_DEPLOYMENT_TARGET=10.15
ofx_build "$ROOT_DIR/build-macos" macos "$HOME/Library/Audio/Plug-Ins/VST3" OfficinaFX-macos-64bit-universal \
  "-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=10.15
