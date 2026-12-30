# Shared by the per-system scripts and by test.sh; not meant to be run directly.
# Compatible with bash 3.2 (the version shipped with macOS).

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
CONFIG=Release
RUN_TESTS=1
BUILD_ONLY=0
INSTALL=0
INSTALL_SYSTEM=0    # --system: install for all users instead of the current one
CLEAN=0
JOBS=""
ONLY=""
TEST_KINDS=all      # unit | vst3 | lv2 | all
FORMATS="VST3 LV2"  # plugin formats to build (--format vst3|lv2 keeps only one)
NO_EDITOR=0
OFX_MODE=${OFX_MODE:-build}   # test.sh sets "test": the build-only options are then rejected

ofx_die() { echo "error: $*" >&2; exit 1; }
ofx_info() { echo "==> $*"; }

ofx_options_help() {
  if [ "$OFX_MODE" = test ]; then
    cat <<'HELP'
Options:
  --only "A;B"    test only these plugins (folder names in plugins/, whole names)
  --unit          run only the unit tests
  --vst3          run only the VST3 checks
  --lv2           run only the LV2 checks (default: every kind)
  --debug         use the Debug build instead of Release
  --no-editor     the VST3 and LV2 checks do not open the plugin editor
  --jobs N        number of tests run in parallel (default: all cores, at most 8)
  -h, --help      show this help
HELP
  else
    cat <<'HELP'
Options:
  --only "A;B"    build only these plugins (folder names in plugins/)
  --format F      build, test, compress and install only one format: vst3 or lv2 (default: both)
  --debug         Debug build instead of Release
  --no-tests      do not build or run the tests
  --build-only    build the plugins and the tests but do not run them (see scripts/test.sh)
  --unit          run only the unit tests
  --vst3          run only the VST3 checks
  --lv2           run only the LV2 checks (default: every kind)
  --no-editor     the VST3 and LV2 checks do not open the plugin editor
  --install       also copy the plugins to "OfficinaFX" in your VST3 folder and to your LV2 folder
  --system        like --install, but for all users (system folders; needs administrator rights)
  --clean         delete this system's build folder first
  --jobs N        number of parallel compile jobs (default: all cores)
  -h, --help      show this help
HELP
  fi
}

ofx_build_only_option() { [ "$OFX_MODE" != test ] || ofx_die "unknown option: $1 (see --help)"; }

ofx_parse_options() {
  local format
  while [ $# -gt 0 ]; do
    case "$1" in
      --only)       [ $# -ge 2 ] || ofx_die "--only needs a value"; ONLY="$2"; shift ;;
      --jobs)       [ $# -ge 2 ] || ofx_die "--jobs needs a value"; JOBS="$2"; shift ;;
      --format)     ofx_build_only_option "$1"; [ $# -ge 2 ] || ofx_die "--format needs a value: vst3 or lv2"
                    case "$2" in
                      vst3|VST3) format=VST3 ;;
                      lv2|LV2)   format=LV2 ;;
                      *)         ofx_die "--format: unknown format '$2' (use vst3 or lv2)" ;;
                    esac
                    # The scripts that build one format pass it themselves: a different one is a mistake.
                    [ "$FORMATS" = "VST3 LV2" ] || [ "$FORMATS" = "$format" ] ||
                      ofx_die "--format given twice with different formats"
                    FORMATS="$format"; shift ;;
      --debug)      CONFIG=Debug ;;
      --unit)       TEST_KINDS=unit ;;
      --vst3)       TEST_KINDS=vst3 ;;
      --lv2)        TEST_KINDS=lv2 ;;
      --no-editor)  NO_EDITOR=1 ;;
      --no-tests)   ofx_build_only_option "$1"; RUN_TESTS=0 ;;
      --build-only) ofx_build_only_option "$1"; BUILD_ONLY=1 ;;
      --install)    ofx_build_only_option "$1"; INSTALL=1 ;;
      --system)     ofx_build_only_option "$1"; INSTALL=1; INSTALL_SYSTEM=1 ;;
      --clean)      ofx_build_only_option "$1"; CLEAN=1 ;;
      -h|--help)    echo "Usage: $(basename "$(dirname "$0")")/$(basename "$0") [options]"; ofx_options_help; exit 0 ;;
      *)            ofx_die "unknown option: $1 (see --help)" ;;
    esac
    shift
  done
  case "$FORMATS $TEST_KINDS" in
    "VST3 lv2") ofx_die "--lv2 runs the LV2 checks, but --format vst3 builds no LV2 plugin" ;;
    "LV2 vst3") ofx_die "--vst3 runs the VST3 checks, but --format lv2 builds no VST3 plugin" ;;
  esac
  [ "$INSTALL_SYSTEM" -eq 0 ] || ofx_check_system_install
  case "$JOBS" in ""|*[!0-9]*) [ -z "$JOBS" ] || ofx_die "--jobs needs a number" ;; esac
  if [ -z "$JOBS" ]; then
    JOBS="$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)"
  fi
}

# ofx_builds_format <VST3|LV2>: true when this build makes that format.
ofx_builds_format() { case " $FORMATS " in *" $1 "*) return 0 ;; *) return 1 ;; esac; }

# ofx_check_system_install: fails before the build when the system folders could not be written.
ofx_check_system_install() {
  case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
      # fltmc needs elevation and, unlike "net session", no Windows service.
      fltmc >/dev/null 2>&1 ||
        ofx_die "--system needs administrator rights: start Git Bash with 'Run as administrator'" ;;
    *)
      [ -z "${SUDO_USER:-}" ] ||
        ofx_die "do not use sudo to start the script (the build would run as root): it asks for the password when needed"
      [ "$(id -u)" -eq 0 ] || command -v sudo >/dev/null 2>&1 || ofx_die "--system needs sudo (or run as root)" ;;
  esac
}

ofx_require() { command -v "$1" >/dev/null 2>&1 || ofx_die "'$1' was not found. $2"; }

# The editor tests open windows: on Linux without a display they need a virtual one.
# Call it with the arguments of the script ("$@"); it restarts the script under xvfb-run if needed.
ofx_need_display() {
  [ "$(uname -s)" = Linux ] && [ -z "${DISPLAY:-}" ] || return 0
  if command -v xvfb-run >/dev/null 2>&1; then
    ofx_info "No display: restarting under xvfb-run"
    exec xvfb-run -a -s "-screen 0 1920x1080x24" bash "$0" "$@"
  fi
  ofx_info "Warning: no display and no xvfb-run, the editor tests may fail (package: xvfb)"
}

# ofx_system_info: sets SYSTEM (windows|linux|macos) and SYSTEM_BUILD_DIR for this computer.
ofx_system_info() {
  case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*) SYSTEM=windows; SYSTEM_BUILD_DIR="$ROOT_DIR/build" ;;
    Linux)                SYSTEM=linux;   SYSTEM_BUILD_DIR="$ROOT_DIR/build-linux" ;;
    Darwin)               SYSTEM=macos;   SYSTEM_BUILD_DIR="$ROOT_DIR/build-macos" ;;
    *)                    ofx_die "unsupported system: $(uname -s)" ;;
  esac
}

# ofx_run_tests <build folder> <system name>
# Runs CTest on an existing build (uses ONLY, TEST_KINDS, CONFIG, JOBS, NO_EDITOR), writes
# test-results/<system>/junit.xml, prints a short summary, and returns non-zero when a test fails
# or when no test ran. Under GITHUB_ACTIONS=true it also writes annotations and a step summary.
ofx_run_tests() {
  local build_dir="$1" system="$2" results="$ROOT_DIR/test-results/$2" name rc start end
  local junit="$results/junit.xml" log="$results/ctest.log"
  [ -f "$build_dir/CTestTestfile.cmake" ] || ofx_die "no build found in $build_dir: build first (scripts/build.sh --build-only)"
  mkdir -p "$results"
  rm -f "$junit" "$log"

  # An absolute --output-junit path: a relative one would be resolved against the build folder.
  local args=(--test-dir "$build_dir" -C "$CONFIG" --output-on-failure --no-tests=error --output-junit "$junit")
  if [ -n "$ONLY" ]; then
    local old_ifs="$IFS" names=""
    IFS=';'
    for name in $ONLY; do
      [ -n "$name" ] || continue
      case "$name" in *[!A-Za-z0-9_]*) IFS="$old_ifs"; ofx_die "--only: invalid plugin name '$name'" ;; esac
      names="${names:+$names|}$name"
    done
    IFS="$old_ifs"
    [ -n "$names" ] || ofx_die "--only: no plugin name given"
    # Whole names only: <Name>_<sample rate>, <Name>_vst3 or <Name>_lv2 ("EQ" must not select "EQ_Pro").
    args+=(-R "^($names)_([0-9]+|vst3|lv2)\$")
  fi
  case "$TEST_KINDS" in unit) args+=(-L unit) ;; vst3) args+=(-L vst3) ;; lv2) args+=(-L lv2) ;; esac
  # The tests measure audio, not speed, but a few use background threads: do not use every core.
  args+=(-j "$(( JOBS > 8 ? 8 : JOBS ))")
  [ "$NO_EDITOR" -eq 0 ] || export OFX_CHECK_NO_EDITOR=1

  ofx_info "Running the tests (${TEST_KINDS}${ONLY:+, only: $ONLY}) in $build_dir"
  start=$(date +%s)
  set +e
  ctest "${args[@]}" 2>&1 | tee "$log"
  rc=${PIPESTATUS[0]}
  set -e
  end=$(date +%s)

  ofx_test_summary "$junit" "$system" "$rc" "$((end - start))"
}

# ofx_test_summary <junit file> <system> <ctest exit status> <seconds>
ofx_test_summary() {
  local junit="$1" system="$2" rc="$3" secs="$4" total failed failed_list name table
  if [ ! -f "$junit" ]; then
    ofx_info "Tests ($system): no result file was written (ctest status $rc)"
    return 1
  fi
  # One line per test case: "<name> <ok|fail> <seconds>"
  table="$(awk '
    /<testcase / {
      cur = $0; sub(/.*<testcase name="/, "", cur); sub(/".*/, "", cur)
      t = $0; sub(/.* time="/, "", t); sub(/".*/, "", t)
      bad = ($0 ~ /status="run"/) ? 0 : 1
      if ($0 ~ /\/>[ \t\r]*$/) { print cur, (bad ? "fail" : "ok"), t; cur = "" }
      next
    }
    /<failure|<skipped/ { bad = 1 }
    /<\/testcase>/ { if (cur != "") print cur, (bad ? "fail" : "ok"), t; cur = "" }
  ' "$junit")"
  total="$(printf '%s\n' "$table" | awk 'NF { n++ } END { print n + 0 }')"
  failed="$(printf '%s\n' "$table" | awk 'NF && $2 != "ok" { n++ } END { print n + 0 }')"
  failed_list="$(printf '%s\n' "$table" | awk 'NF && $2 != "ok" { printf " %s", $1 }')"

  echo
  if [ "$total" -eq 0 ]; then
    ofx_info "Tests ($system): no test ran"
    return 1
  fi
  ofx_info "Tests ($system): $((total - failed)) passed, $failed failed, $total in total, ${secs}s"
  if [ "$failed" -gt 0 ]; then
    echo "Failed tests:"
    for name in $failed_list; do echo "  $name"; done
  fi
  echo "Results: $junit"

  if [ "${GITHUB_ACTIONS:-}" = true ]; then
    for name in $failed_list; do
      echo "::error title=Test failed ($system)::$name failed (log of this step; JUnit file: test-results/$system/junit.xml)"
    done
    if [ -n "${GITHUB_STEP_SUMMARY:-}" ]; then
      {
        echo "### Tests ($system): $((total - failed)) passed, $failed failed"
        echo
        echo "| Test | Result | Seconds |"
        echo "|---|---|---|"
        # Failed tests first, then the others.
        printf '%s\n' "$table" | awk 'NF && $2 != "ok" { printf "| %s | FAILED | %s |\n", $1, $3 }'
        printf '%s\n' "$table" | awk 'NF && $2 == "ok" { printf "| %s | passed | %s |\n", $1, $3 }'
        echo
      } >> "$GITHUB_STEP_SUMMARY"
    fi
  fi
  [ "$failed" -eq 0 ] && [ "$rc" -eq 0 ]
}

# ofx_version: the Git tag without its "v" (or the "git describe" form after a tag); without
# tags, the version in CMakeLists.txt. OFX_VERSION overrides it.
ofx_version() {
  local version="${OFX_VERSION:-}"
  [ -n "$version" ] || version="$(git -C "$ROOT_DIR" describe --tags 2>/dev/null | sed 's/^v//')" || true
  [ -n "$version" ] || version="$(sed -n 's/^project(OfficinaFX VERSION \([0-9.]*\).*/\1/p' "$ROOT_DIR/CMakeLists.txt")"
  echo "${version:-unknown}"
}

# ofx_lv2_dir: the LV2 folder of the current user on this system.
ofx_lv2_dir() {
  case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*) echo "$(cygpath -u "${APPDATA:?}")/LV2" ;;
    Darwin)               echo "$HOME/Library/Audio/Plug-Ins/LV2" ;;
    *)                    echo "$HOME/.lv2" ;;
  esac
}

# ofx_system_vst3_dir, ofx_system_lv2_dir: the folders for all users on this system.
ofx_system_vst3_dir() {
  case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*) echo "$(cygpath -u "${COMMONPROGRAMFILES:?}")/VST3" ;;
    Darwin)               echo "/Library/Audio/Plug-Ins/VST3" ;;
    *)                    echo "/usr/local/lib/vst3" ;;
  esac
}
ofx_system_lv2_dir() {
  case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*) echo "$(cygpath -u "${COMMONPROGRAMFILES:?}")/LV2" ;;
    Darwin)               echo "/Library/Audio/Plug-Ins/LV2" ;;
    *)                    echo "/usr/local/lib/lv2" ;;
  esac
}

# ofx_install <folder with the .vst3 bundles> <VST3 folder>
# Installs the VST3 plugins in the "OfficinaFX" folder inside the VST3 folder (the same folder the
# release archives contain). Without --only that folder is emptied first, and the "Officina *.lv2"
# bundles are removed from the LV2 folder, so that only the new plugins stay. Copies of the same plugins left directly in the VST3 folder by an older
# installation are removed: the DAW would show those plugins twice.
# The LV2 bundles, in the sibling folder OfficinaFX-LV2, go directly into the user's LV2 folder
# (ofx_lv2_dir): LV2 hosts do not look into subfolders. Bundles with the same name are replaced.
# Only the formats in FORMATS are installed (--format): the other folder is left as it is.
# With --system both folders are the ones for all users (the <VST3 folder> argument is not used),
# written with sudo where needed and made readable by everybody.
ofx_install() {
  local bundle name vst3_dir="${2:?}" user_vst3_dir="$2" lv2_src lv2_dir
  local as_root="" in_user_folder=0 loose=0
  if [ "$INSTALL_SYSTEM" -eq 1 ]; then
    vst3_dir="$(ofx_system_vst3_dir)"
    case "$(uname -s)" in
      MINGW*|MSYS*|CYGWIN*) ;; # the script already runs as administrator
      *) [ "$(id -u)" -eq 0 ] || as_root=sudo ;;
    esac
  fi
  local dest="$vst3_dir/OfficinaFX"
  if ofx_builds_format VST3; then
    # Not compgen -G: it would read brackets in the path of the folder as a pattern.
    local found=("$1"/*.vst3)
    [ -d "${found[0]}" ] || ofx_die "no VST3 plugins to install in $1"
    $as_root mkdir -p "$dest"
    # All the plugins (no --only): nothing of the previous installation stays.
    [ -n "$ONLY" ] || $as_root find "$dest/" -mindepth 1 -maxdepth 1 -exec rm -rf {} +
    for bundle in "$1"/*.vst3; do
      [ -d "$bundle" ] || continue
      name="$(basename "$bundle")"
      $as_root rm -rf "$dest/$name"
      $as_root cp -R "$bundle" "$dest/"
      $as_root rm -rf "$vst3_dir/$name"
      if [ "$INSTALL_SYSTEM" -eq 1 ]; then
        [ ! -d "$user_vst3_dir/OfficinaFX/$name" ] || in_user_folder=1
        [ ! -d "$user_vst3_dir/$name" ] || loose=1
      fi
      [ "$INSTALL_SYSTEM" -eq 0 ] || $as_root chmod -R a+rX "$dest/$name"
    done
    $as_root rm -f "$dest/VERSION" # the name used by older versions of the scripts
    if [ -f "$1/VERSION-OfficinaFX" ]; then $as_root cp "$1/VERSION-OfficinaFX" "$dest/"; fi
    # Also with a restrictive umask, every user must be able to read the plugins.
    if [ "$INSTALL_SYSTEM" -eq 1 ]; then
      $as_root chmod a+rx "$vst3_dir" "$dest"
      [ ! -f "$dest/VERSION-OfficinaFX" ] || $as_root chmod a+r "$dest/VERSION-OfficinaFX"
      [ "$in_user_folder" -eq 0 ] ||
        ofx_info "Warning: the same plugins are also in $user_vst3_dir/OfficinaFX: your DAW may show the VST3 plugins twice"
      [ "$loose" -eq 0 ] ||
        ofx_info "Warning: the same plugins are also in $user_vst3_dir: your DAW may show the VST3 plugins twice"
    fi
    ofx_info "Installed the VST3 plugins in $dest"
  fi

  ofx_builds_format LV2 || return 0
  lv2_src="$(dirname "$1")/OfficinaFX-LV2"
  local found=("$lv2_src"/*.lv2)
  [ -d "${found[0]}" ] || ofx_die "no LV2 plugins to install in $lv2_src"
  if [ "$INSTALL_SYSTEM" -eq 1 ]; then lv2_dir="$(ofx_system_lv2_dir)"; else lv2_dir="$(ofx_lv2_dir)"; fi
  $as_root mkdir -p "$lv2_dir"
  [ "$INSTALL_SYSTEM" -eq 0 ] || $as_root chmod a+rx "$lv2_dir"
  local duplicates=0
  # As for VST3; there is no OfficinaFX folder here, so only the bundles with our prefix are removed.
  [ -n "$ONLY" ] || $as_root find "$lv2_dir/" -mindepth 1 -maxdepth 1 -name 'Officina *.lv2' -exec rm -rf {} +
  for bundle in "$lv2_src"/*.lv2; do
    [ -d "$bundle" ] || continue
    name="$(basename "$bundle")"
    $as_root rm -rf "$lv2_dir/$name"
    $as_root cp -R "$bundle" "$lv2_dir/"
    [ "$INSTALL_SYSTEM" -eq 0 ] || $as_root chmod -R a+rX "$lv2_dir/$name"
    if [ "$INSTALL_SYSTEM" -eq 1 ] && [ -d "$(ofx_lv2_dir)/$name" ]; then duplicates=1; fi
  done
  ofx_info "Installed the LV2 plugins in $lv2_dir"
  [ "$duplicates" -eq 0 ] ||
    ofx_info "Warning: the same plugins are also in $(ofx_lv2_dir): your DAW may show the LV2 plugins twice"
}

# ofx_check_glibc <folder> <maximum version>: fails if a plugin needs a newer glibc.
ofx_check_glibc() {
  local symbols newest
  symbols="$(find "$1" -name '*.so' -exec objdump -T {} +)"
  newest="$(grep -o 'GLIBC_[0-9][0-9.]*' <<< "$symbols" | sed 's/GLIBC_//' | sort -Vu | tail -n 1)"
  [ -n "$newest" ] || ofx_die "could not read the glibc version needed by the plugins"
  ofx_info "The plugins need glibc $newest or newer"
  [ "$(printf '%s\n%s\n' "$newest" "$2" | sort -V | tail -n 1)" = "$2" ] ||
    ofx_die "this variant must not need a glibc newer than $2"
  if grep -q 'GLIBCXX_' <<< "$symbols"; then ofx_die "the plugins depend on the system's libstdc++"; fi
}

# ofx_require_archivers: tar and xz, which make the .tar.xz archives (ofx_archive).
ofx_require_archivers() {
  ofx_require tar "Install it (it comes with every Linux distribution, macOS and Git Bash)"
  ofx_require xz "Install it (Debian/Ubuntu: sudo apt install xz-utils; Fedora: sudo dnf install xz; macOS: brew install xz; Windows: it comes with Git Bash)"
}

# ofx_archive <parent folder> <archive without extension> <name>...
# Writes a .tar.xz file holding the named files and folders of the parent folder. Sets ARCHIVE.
# xz -9e with a 256 MiB dictionary, on one thread: every plugin contains the same JUCE code, and
# only a dictionary that large finds it again in the next plugins (about 43 MB for the 70 Linux
# VST3 plugins, 54 MB with 7-Zip and its executable filter). Compressing needs about 2.7 GB of
# memory, extracting about 260 MB. A 32-bit xz cannot get that much memory ("Cannot allocate
# memory" in the 32-bit Linux containers): there the dictionary is 128 MiB (about 1.4 GB to
# compress, 130 MB to extract, 1.6 MB more for the VST3 plugins). The files are in name order, owned by 0:0 (they would get the
# builder's user and group when extracted as root) and, on macOS, without the "._" metadata files.
# Symbolic links stay links (the i686-linux one of the 32-bit VST3 bundles).
ofx_archive() {
  local parent="$1" base="$2" list owner dict=256MiB
  ofx_require_archivers
  ARCHIVE="$base.tar.xz"
  shift 2
  if tar --version 2>/dev/null | grep -q 'GNU tar'; then
    owner=(--owner=0 --group=0 --numeric-owner)
  else
    owner=(--uid 0 --gid 0 --numeric-owner --no-mac-metadata) # bsdtar (macOS)
  fi
  [ "$(getconf LONG_BIT 2>/dev/null)" != 32 ] || dict=128MiB
  list="$(mktemp)"
  (cd "$parent" && find "$@" | LC_ALL=C sort) > "$list"
  rm -f "$ARCHIVE" "$base.7z" # also the .7z of the same format that older versions of the scripts made
  (cd "$parent" && COPYFILE_DISABLE=1 tar "${owner[@]}" --no-recursion -cf - -T "$list") |
    xz -T1 -c --lzma2=preset=9e,dict=$dict > "$ARCHIVE"
  rm -f "$list"
}

# ofx_collect <build folder> <format folder: VST3|LV2> <extension> <destination>
# Copies the finished bundles of one format into the destination. Sets COLLECTED to their number.
ofx_collect() {
  local build_dir="$1" bundle folder
  COLLECTED=0
  mkdir -p "$4"
  while IFS= read -r bundle; do
    # A build folder can also hold plugins left out by --only: take only the requested ones.
    if [ -n "$ONLY" ]; then
      folder="${bundle#"$build_dir"/plugins/}"
      folder="${folder%%/*}"
      case ";$ONLY;" in *";$folder;"*) ;; *) continue ;; esac
    fi
    cp -R "$bundle" "$4/"
    COLLECTED=$((COLLECTED + 1))
  done < <(find "$build_dir/plugins" -type d -path "*_artefacts/$CONFIG/$2/*" -name "*.$3" -prune)
}

# ofx_apply_icons <package folder> <system name>
# Puts the OfficinaFX icon (resources/icon, see scripts/make_icons.sh) in the package folder and in
# every .vst3 bundle, the way each system looks for it; on Linux and Windows also in every .lv2
# bundle (in OfficinaFX-LV2, next to the package folder), but not in that folder: its content is the
# root of the LV2 archive, and a folder icon there would replace the one of the user's LV2 folder.
# Best effort: the icons are cosmetic.
ofx_apply_icons() {
  local package="$1" kind="${2%%-*}" icons="$ROOT_DIR/resources/icon" folder bundle plist
  local lv2
  lv2="$(dirname "$1")/OfficinaFX-LV2"
  [ -d "$icons" ] || { ofx_info "Warning: $icons not found, no icons"; return 0; }
  case "$kind" in
    linux)
      for folder in "$package" "$package"/*.vst3 "$lv2"/*.lv2; do
        [ -d "$folder" ] || continue
        cp "$icons/officinafx.png" "$folder/.officinafx.png"
        printf '[Desktop Entry]\nIcon=./.officinafx.png\n' > "$folder/.directory"
      done ;;
    windows)
      # Windows shows desktop.ini icons only for folders with the read-only attribute (see README-OfficinaFX.txt).
      for folder in "$package" "$package"/*.vst3 "$lv2"/*.lv2; do
        [ -d "$folder" ] || continue
        local ico=PlugIn.ico
        if [ "$folder" = "$package" ]; then ico=officinafx.ico; fi
        cp "$icons/officinafx.ico" "$folder/$ico"
        printf '[.ShellClassInfo]\r\nIconResource=%s,0\r\n' "$ico" > "$folder/desktop.ini"
      done ;;
    macos)
      # Only the bundles: a plain folder cannot carry an icon inside a compressed file.
      for bundle in "$package"/*.vst3; do
        plist="$bundle/Contents/Info.plist"
        [ -f "$plist" ] || continue
        mkdir -p "$bundle/Contents/Resources"
        cp "$icons/officinafx.icns" "$bundle/Contents/Resources/"
        if [ -x /usr/libexec/PlistBuddy ]; then
          /usr/libexec/PlistBuddy -c "Delete :CFBundleIconFile" "$plist" >/dev/null 2>&1 || true
          /usr/libexec/PlistBuddy -c "Add :CFBundleIconFile string officinafx" "$plist"
        else
          python3 -I -c 'import plistlib,sys
p=sys.argv[1]
d=plistlib.load(open(p,"rb"))
d["CFBundleIconFile"]="officinafx"
plistlib.dump(d,open(p,"wb"))' "$plist"
        fi
        # The changes above break the ad-hoc signature of the build, and Apple Silicon only loads signed code.
        if command -v codesign >/dev/null; then codesign -f -s - "$bundle"; fi
      done ;;
  esac
}

# ofx_build <build folder> <dist name> <install folder> <archive name> [extra cmake configure arguments...]
# The unpacked plugins stay in <build folder>/package: OfficinaFX (the VST3 plugins) and OfficinaFX-LV2
# (the LV2 plugins), each with the documents. dist/<dist name> gets only one archive per format:
# <archive name>-VST3.tar.xz with the OfficinaFX folder and <archive name>-LV2.tar.xz with the content
# of OfficinaFX-LV2, without the folder itself: LV2 hosts do not look into subfolders, so it can be
# extracted straight into the LV2 folder (a Debug build adds -debug at the end: <archive name>-VST3-debug.tar.xz).
# With --format only that format is built, packaged and compressed; the archive of the other format
# from an earlier build stays in dist/<dist name>.
ofx_build() {
  local build_dir="$1" system="$2" install_dir="$3" archive_name="$4" tests=ON count=0 lv2_count=0 folder
  local dist_dir="$ROOT_DIR/dist/$2" package="$1/package/OfficinaFX" lv2_package="$1/package/OfficinaFX-LV2"
  local debug="" archives="" cmake_formats format_names
  local folders=()
  shift 4
  [ "$RUN_TESTS" -eq 1 ] || tests=OFF
  [ "$CONFIG" = Release ] || debug="-debug"
  if [ "$CLEAN" -eq 1 ] && [ -d "$build_dir" ]; then
    ofx_info "Deleting $build_dir"
    rm -rf "$build_dir"
  fi

  # Always passed, also with both formats: a value from an earlier --format build stays in the CMake cache.
  cmake_formats="$(echo "$FORMATS" | tr ' ' ';')"
  format_names="$(echo "$FORMATS" | sed 's/ / and /')"

  ofx_info "Configuring ($CONFIG, $format_names) in $build_dir"
  cmake -S "$ROOT_DIR" -B "$build_dir" "$@" \
    -DCMAKE_BUILD_TYPE="$CONFIG" -DOFX_BUILD_TESTS="$tests" -DOFX_ONLY="$ONLY" \
    -DOFX_PLUGIN_FORMATS="$cmake_formats"

  ofx_info "Building with $JOBS jobs"
  cmake --build "$build_dir" --config "$CONFIG" --parallel "$JOBS"

  if [ "$RUN_TESTS" -eq 1 ] && [ "$BUILD_ONLY" -eq 0 ]; then
    ofx_run_tests "$build_dir" "$system"
  fi

  ofx_info "Collecting the plugins"
  rm -rf "$package" "$lv2_package"
  if ofx_builds_format VST3; then
    ofx_collect "$build_dir" VST3 vst3 "$package"
    count=$COLLECTED
    [ "$count" -gt 0 ] || ofx_die "no VST3 plugin was produced"
    folders+=("$package")
  fi
  if ofx_builds_format LV2; then
    ofx_collect "$build_dir" LV2 lv2 "$lv2_package"
    lv2_count=$COLLECTED
    [ "$lv2_count" -gt 0 ] || ofx_die "no LV2 plugin was produced"
    folders+=("$lv2_package")
  fi
  if ofx_builds_format VST3 && ofx_builds_format LV2; then
    [ "$lv2_count" -eq "$count" ] || ofx_die "$count VST3 plugins but $lv2_count LV2 plugins were produced"
  fi
  [ "$count" -gt 0 ] || count=$lv2_count
  [ -z "${OFX_MAX_GLIBC:-}" ] || ofx_check_glibc "$(dirname "$package")" "$OFX_MAX_GLIBC"
  # Every archive is complete on its own: the README, the license, the notices and the version.
  # "OfficinaFX" in the names: the LV2 archive is extracted straight into the shared LV2 folder.
  for folder in "${folders[@]}"; do
    cp "$ROOT_DIR/scripts/${system%%-*}/README.txt" "$folder/README-OfficinaFX.txt"
    cp "$ROOT_DIR/LICENSE" "$folder/LICENSE-OfficinaFX.txt"
    cp "$ROOT_DIR/THIRD_PARTY_NOTICES.txt" "$folder/THIRD_PARTY_NOTICES-OfficinaFX.txt"
    ofx_version > "$folder/VERSION-OfficinaFX"
  done
  ofx_apply_icons "$package" "$system"

  ofx_info "Compressing $count plugins (one archive per format: $format_names)"
  # A build of both formats replaces the whole folder; a --format build only its own archive.
  if ofx_builds_format VST3 && ofx_builds_format LV2; then rm -rf "$dist_dir"; fi
  mkdir -p "$dist_dir"
  if ofx_builds_format VST3; then
    ofx_archive "$(dirname "$package")" "$dist_dir/$archive_name-VST3$debug" "$(basename "$package")"
    archives="${ARCHIVE#"$ROOT_DIR"/}"
  fi
  if ofx_builds_format LV2; then
    local lv2_entries=("$lv2_package"/*)
    ofx_archive "$lv2_package" "$dist_dir/$archive_name-LV2$debug" "${lv2_entries[@]##*/}"
    archives="${archives:+$archives and }${ARCHIVE#"$ROOT_DIR"/}"
  fi
  ofx_info "Done: $count plugins in $archives"
  [ "$INSTALL" -eq 0 ] || ofx_install "$package" "$install_dir"
}
