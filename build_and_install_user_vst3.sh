#!/usr/bin/env bash
# Shortcut for scripts/build_and_install_user_vst3.sh (same arguments; see --help).
exec bash "$(dirname "${BASH_SOURCE[0]}")/scripts/build_and_install_user_vst3.sh" "$@"
