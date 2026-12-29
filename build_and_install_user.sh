#!/usr/bin/env bash
# Shortcut for scripts/build_and_install_user.sh (same arguments; see --help).
exec bash "$(dirname "${BASH_SOURCE[0]}")/scripts/build_and_install_user.sh" "$@"
