#!/usr/bin/env bash
# Like build_and_install_user.sh, but installs the plugins for ALL the users of this computer (--system).
# Run it as your normal user: only the final copy uses sudo (Windows: run Git Bash as administrator).
# build_and_install_system_vst3.sh and build_and_install_system_lv2.sh do the same for one format only.
set -euo pipefail
SCRIPTS_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
. "$SCRIPTS_DIR/common.sh"

case "${1:-}" in
  -h|--help)
    echo "Usage: build_and_install_system.sh [options]"
    echo
    echo "Builds only the version for this computer, then installs the plugins for all users in:"
    echo "  Linux    /usr/local/lib/vst3/OfficinaFX (VST3) and /usr/local/lib/lv2 (LV2)"
    echo "  Windows  C:\\Program Files\\Common Files\\VST3\\OfficinaFX (VST3) and C:\\Program Files\\Common Files\\LV2 (LV2)"
    echo "  macOS    /Library/Audio/Plug-Ins/VST3/OfficinaFX (VST3) and /Library/Audio/Plug-Ins/LV2 (LV2)"
    echo "Do not start it with sudo: it asks for the password when it copies the plugins."
    echo "On Windows start Git Bash with 'Run as administrator'."
    echo "The OfficinaFX folder is emptied and the 'Officina *.lv2' plugins are removed before the copy; with --only"
    echo "only the chosen plugins are replaced. If a test fails, nothing is removed or installed."
    echo "Only one format: build_and_install_system_vst3.sh or build_and_install_system_lv2.sh."
    echo
    ofx_options_help
    exit 0 ;;
esac

exec bash "$SCRIPTS_DIR/build_and_install_user.sh" "$@" --system
