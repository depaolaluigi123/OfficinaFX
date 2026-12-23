# Shared by the per-system scripts and by test.sh; not meant to be run directly.
# Compatible with bash 3.2 (the version shipped with macOS).

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
CONFIG=Release
RUN_TESTS=1
BUILD_ONLY=0
INSTALL=0
CLEAN=0
JOBS=""
ONLY=""
TEST_KINDS=both     # unit | vst3 | both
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
  --vst3          run only the VST3 checks (default: both kinds)
  --debug         use the Debug build instead of Release
  --no-editor     the VST3 checks do not open the plugin editor
  --jobs N        number of tests run in parallel (default: all cores, at most 8)
  -h, --help      show this help
HELP
  else
    cat <<'HELP'
Options:
  --only "A;B"    build only these plugins (folder names in plugins/)
  --debug         Debug build instead of Release
  --no-tests      do not build or run the tests
  --build-only    build the plugins and the tests but do not run them (see scripts/test.sh)
  --unit          run only the unit tests
  --vst3          run only the VST3 checks (default: both kinds)
  --no-editor     the VST3 checks do not open the plugin editor
  --install       also copy the plugins to "OfficinaFX" in your VST3 folder
  --clean         delete this system's build folder first
  --jobs N        number of parallel compile jobs (default: all cores)
  -h, --help      show this help
HELP
  fi
}

ofx_build_only_option() { [ "$OFX_MODE" != test ] || ofx_die "unknown option: $1 (see --help)"; }

ofx_parse_options() {
  while [ $# -gt 0 ]; do
    case "$1" in
      --only)       [ $# -ge 2 ] || ofx_die "--only needs a value"; ONLY="$2"; shift ;;
      --jobs)       [ $# -ge 2 ] || ofx_die "--jobs needs a value"; JOBS="$2"; shift ;;
      --debug)      CONFIG=Debug ;;
      --unit)       TEST_KINDS=unit ;;
      --vst3)       TEST_KINDS=vst3 ;;
      --no-editor)  NO_EDITOR=1 ;;
      --no-tests)   ofx_build_only_option "$1"; RUN_TESTS=0 ;;
      --build-only) ofx_build_only_option "$1"; BUILD_ONLY=1 ;;
      --install)    ofx_build_only_option "$1"; INSTALL=1 ;;
      --clean)      ofx_build_only_option "$1"; CLEAN=1 ;;
      -h|--help)    echo "Usage: $(basename "$(dirname "$0")")/$(basename "$0") [options]"; ofx_options_help; exit 0 ;;
      *)            ofx_die "unknown option: $1 (see --help)" ;;
    esac
    shift
  done
  case "$JOBS" in ""|*[!0-9]*) [ -z "$JOBS" ] || ofx_die "--jobs needs a number" ;; esac
  if [ -z "$JOBS" ]; then
    JOBS="$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)"
  fi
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
    # Whole names only: <Name>_<sample rate> or <Name>_vst3 ("EQ" must not select "EQ_Pro").
    args+=(-R "^($names)_([0-9]+|vst3)\$")
  fi
  case "$TEST_KINDS" in unit) args+=(-L unit) ;; vst3) args+=(-L vst3) ;; esac
  # The tests measure audio, not speed, but a few use background threads: do not use every core.
  args+=(-j "$(( JOBS > 8 ? 8 : JOBS ))")
  [ "$NO_EDITOR" -eq 0 ] || export OFX_VST3_NO_EDITOR=1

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

# ofx_install <folder with the .vst3 bundles> <VST3 folder>
# Installs in the "OfficinaFX" folder inside the VST3 folder (the same folder the release archives
# contain). Copies of the same plugins left directly in the VST3 folder by an older installation are
# removed: the DAW would show those plugins twice.
ofx_install() {
  local bundle name vst3_dir="${2:?}"
  local dest="$vst3_dir/OfficinaFX"
  mkdir -p "$dest"
  for bundle in "$1"/*.vst3; do
    name="$(basename "$bundle")"
    rm -rf "$dest/$name"
    cp -R "$bundle" "$dest/"
    rm -rf "$vst3_dir/$name"
  done
  if [ -f "$1/VERSION" ]; then cp "$1/VERSION" "$dest/"; fi
  ofx_info "Installed in $dest"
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

# ofx_find_7z: sets SEVENZIP to the 7-Zip command of this computer; returns non-zero without one.
ofx_find_7z() {
  # The Windows installer does not add 7-Zip to the PATH.
  for SEVENZIP in 7zz 7z 7za "/c/Program Files/7-Zip/7z.exe" "/c/Program Files (x86)/7-Zip/7z.exe"; do
    if command -v "$SEVENZIP" >/dev/null 2>&1; then return 0; fi
  done
  SEVENZIP=""
  return 1
}

ofx_require_7z() {
  ofx_find_7z || ofx_die "7-Zip was not found. Install it (Windows: https://www.7-zip.org; macOS: brew install sevenzip; Debian/Ubuntu: sudo apt install p7zip-full)"
}

# ofx_archive <parent folder> <folder name> <archive without extension>
# Writes a .7z file with Ultra compression. Sets ARCHIVE.
ofx_archive() {
  local target
  ofx_require_7z
  ARCHIVE="$3.7z"
  target="$ARCHIVE"
  case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*) target="$(cygpath -w "$ARCHIVE")" ;; esac
  rm -f "$ARCHIVE"   # 7-Zip would add the files to an existing archive
  (cd "$1" && "$SEVENZIP" a -t7z -mx=9 -bd "$target" "$2" >/dev/null)
}

# ofx_apply_icons <package folder> <system name>
# Puts the OfficinaFX icon (resources/icon, see scripts/make_icons.sh) in the package folder and in
# every .vst3 bundle, the way each system looks for it. Best effort: the icons are cosmetic.
ofx_apply_icons() {
  local package="$1" kind="${2%%-*}" icons="$ROOT_DIR/resources/icon" folder bundle plist
  [ -d "$icons" ] || { ofx_info "Warning: $icons not found, no icons"; return 0; }
  case "$kind" in
    linux)
      for folder in "$package" "$package"/*.vst3; do
        cp "$icons/officinafx.png" "$folder/.officinafx.png"
        printf '[Desktop Entry]\nIcon=./.officinafx.png\n' > "$folder/.directory"
      done ;;
    windows)
      # Windows shows desktop.ini icons only for folders with the read-only attribute (see README.txt).
      for folder in "$package" "$package"/*.vst3; do
        local ico=PlugIn.ico
        [ "$folder" != "$package" ] || ico=officinafx.ico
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
# The unpacked plugins stay in <build folder>/package/OfficinaFX; dist/<dist name> gets only the archive.
ofx_build() {
  local build_dir="$1" system="$2" install_dir="$3" archive_name="$4" tests=ON bundle count=0
  local dist_dir="$ROOT_DIR/dist/$2" package="$1/package/OfficinaFX"
  shift 4
  [ "$RUN_TESTS" -eq 1 ] || tests=OFF
  [ "$CONFIG" = Release ] || archive_name="$archive_name-debug"
  if [ "$CLEAN" -eq 1 ] && [ -d "$build_dir" ]; then
    ofx_info "Deleting $build_dir"
    rm -rf "$build_dir"
  fi

  ofx_info "Configuring ($CONFIG) in $build_dir"
  cmake -S "$ROOT_DIR" -B "$build_dir" "$@" \
    -DCMAKE_BUILD_TYPE="$CONFIG" -DOFX_BUILD_TESTS="$tests" -DOFX_ONLY="$ONLY"

  ofx_info "Building with $JOBS jobs"
  cmake --build "$build_dir" --config "$CONFIG" --parallel "$JOBS"

  if [ "$RUN_TESTS" -eq 1 ] && [ "$BUILD_ONLY" -eq 0 ]; then
    ofx_run_tests "$build_dir" "$system"
  fi

  ofx_info "Collecting the plugins"
  rm -rf "$package"
  mkdir -p "$package"
  while IFS= read -r bundle; do
    # A build folder can also hold plugins left out by --only: take only the requested ones.
    if [ -n "$ONLY" ]; then
      local folder="${bundle#"$build_dir"/plugins/}"
      folder="${folder%%/*}"
      case ";$ONLY;" in *";$folder;"*) ;; *) continue ;; esac
    fi
    cp -R "$bundle" "$package/"
    count=$((count + 1))
  done < <(find "$build_dir/plugins" -type d -path "*_artefacts/$CONFIG/VST3/*" -name "*.vst3" -prune)
  [ "$count" -gt 0 ] || ofx_die "no plugin was produced"
  [ -z "${OFX_MAX_GLIBC:-}" ] || ofx_check_glibc "$package" "$OFX_MAX_GLIBC"
  cp "$ROOT_DIR/scripts/${system%%-*}/README.txt" "$package/"
  cp "$ROOT_DIR/LICENSE" "$package/LICENSE.txt"
  cp "$ROOT_DIR/THIRD_PARTY_NOTICES.txt" "$package/"
  ofx_version > "$package/VERSION"
  ofx_apply_icons "$package" "$system"

  ofx_info "Compressing $count plugins"
  rm -rf "$dist_dir"
  mkdir -p "$dist_dir"
  ofx_archive "$(dirname "$package")" "$(basename "$package")" "$dist_dir/$archive_name"
  ofx_info "Done: $count plugins in ${ARCHIVE#"$ROOT_DIR"/}"
  [ "$INSTALL" -eq 0 ] || ofx_install "$package" "$install_dir"
}
