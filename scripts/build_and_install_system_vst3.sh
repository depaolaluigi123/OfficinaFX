#!/usr/bin/env bash
# Like build_and_install_system.sh, but builds, tests and installs only the VST3 plugins (same options; see --help).
exec bash "$(dirname "${BASH_SOURCE[0]}")/build_and_install_system.sh" "$@" --format vst3
