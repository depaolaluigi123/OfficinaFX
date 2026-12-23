#!/usr/bin/env bash
# Shortcut for scripts/build.sh (same arguments; see --help).
exec bash "$(dirname "${BASH_SOURCE[0]}")/scripts/build.sh" "$@"
