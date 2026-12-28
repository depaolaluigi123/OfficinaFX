#!/usr/bin/env bash
# Turns the Linux archives made by scripts/linux/build.sh (OfficinaFX-linux-*-VST3.7z and -LV2.7z)
# into system packages, one per format: officinafx-vst3 and officinafx-lv2.
# Usage: scripts/linux/packages.sh <deb|rpm> <amd64|i386> <folder with the two archives> <output folder>
#   deb  VST3 in /usr/lib/vst3/OfficinaFX, LV2 in /usr/lib/lv2 (Debian, Ubuntu and derivatives)
#   rpm  VST3 in /usr/lib/vst3/OfficinaFX, LV2 in /usr/lib64/lv2 (Fedora, RHEL, openSUSE: LV2 hosts
#        there look in the lib64 folder; VST3 hosts look in /usr/lib/vst3 on every distribution)
# The glibc the packages require is read from the plugins, so the archives of any variant work.
# Needs nfpm (https://nfpm.goreleaser.com), 7-Zip and objdump. Environment variables:
#   OFX_RPM_SIGNING_KEY         ASCII-armored private OpenPGP key: the RPM packages are signed with it.
#                               Use an RSA key: older rpm versions (RHEL 8) cannot check EdDSA signatures.
#   OFX_RPM_SIGNING_PASSPHRASE  its passphrase, if it has one
#   OFX_PACKAGE_MAINTAINER      the Maintainer field, "Name <email>"
#   OFX_PACKAGE_HOMEPAGE        the Homepage field (default: the GitHub repository)
set -euo pipefail
. "$(dirname "${BASH_SOURCE[0]}")/../common.sh"

[ $# -eq 4 ] || ofx_die "usage: scripts/linux/packages.sh <deb|rpm> <amd64|i386> <archives folder> <output folder>"
kind="$1" arch="$2" archives="$3" out="$4"
case "$kind" in deb|rpm) ;; *) ofx_die "unknown package type: $kind (deb or rpm)" ;; esac
case "$arch" in amd64|i386) ;; *) ofx_die "unknown architecture: $arch (amd64 or i386)" ;; esac
ofx_require nfpm "Install it from https://nfpm.goreleaser.com/install/"
ofx_require objdump "Install binutils"
ofx_require_7z

repository="${GITHUB_REPOSITORY:-depaolaluigi123/OfficinaFX}"
maintainer="${OFX_PACKAGE_MAINTAINER:-OfficinaFX <${repository%%/*}@users.noreply.github.com>}"
homepage="${OFX_PACKAGE_HOMEPAGE:-https://github.com/$repository}"

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
mkdir -p "$out"
out="$(cd "$out" && pwd)"

# ofx_package_version <version>: the version in a form dpkg and rpm accept and order correctly. A
# tag gives "1.2"; "git describe" after a tag gives "1.2-3-gabc1234", which becomes "1.2.r3.gabc1234"
# (newer than 1.2 and older than the next tag). The other hyphens, those of a pre-release tag such
# as v1.3-beta, become "~": for dpkg and rpm 1.3~beta is older than 1.3, so the final version
# updates it. "_" is not valid in a Debian version, and 1.3beta would be newer than 1.3.
ofx_package_version() {
  sed -e 's/-\([0-9][0-9]*\)-g\([0-9a-f][0-9a-f]*\)$/.r\1.g\2/' -e 's/-/~/g' <<< "$1"
}

# ofx_min_glibc <folder>: the newest glibc symbol version the plugins in the folder use.
ofx_min_glibc() {
  find "$1" -name '*.so' -exec objdump -T {} + | grep -o 'GLIBC_[0-9][0-9.]*' | sed 's/GLIBC_//' |
    sort -Vu | tail -n 1
}

# ofx_yaml_list <item>...: the items as a YAML flow list of quoted strings.
ofx_yaml_list() {
  local item sep="" list="["
  for item in "$@"; do list="$list$sep\"$item\""; sep=", "; done
  echo "$list]"
}

# ofx_package <vst3|lv2> <folder from the archive> <folder name inside the archive>
ofx_package() {
  local format="$1" archive="$2" folder="$3" name="officinafx-$1" src="$work/$1" dest version glibc
  local label summary docs="/usr/share/doc/officinafx-$1" config="$work/$1.yaml"
  rm -rf "$src"
  mkdir -p "$src"
  ofx_info "Unpacking $(basename "$archive")"
  "$SEVENZIP" x -y -bd -o"$src" "$archive" >/dev/null
  [ -d "$src/$folder" ] || ofx_die "$(basename "$archive") does not contain the $folder folder"
  src="$src/$folder"

  version="$(tr -d '[:space:]' < "$src/VERSION")"
  [ -n "$version" ] && [ "$version" != unknown ] || ofx_die "no version in $(basename "$archive")"
  version="$(ofx_package_version "$version")"
  glibc="$(ofx_min_glibc "$src")"
  [ -n "$glibc" ] || ofx_die "could not read the glibc version needed by the plugins"

  # The documents go to the documentation folder; the README (how to copy the plugins by hand)
  # and the folder icon of the file managers are only for the archives.
  mkdir -p "$work/docs-$format"
  mv "$src/LICENSE.txt" "$src/THIRD_PARTY_NOTICES.txt" "$work/docs-$format/"
  rm -f "$src/README.txt" "$src/VERSION" "$src/.directory" "$src/.officinafx.png"

  if [ "$format" = vst3 ]; then
    label=VST3 dest=/usr/lib/vst3/OfficinaFX
  else
    label=LV2 dest=/usr/lib/lv2
    [ "$kind" != rpm ] || [ "$arch" != amd64 ] || dest=/usr/lib64/lv2
  fi
  summary="OfficinaFX audio effect plugins ($label)"

  local depends recommends bits=""
  if [ "$kind" = deb ]; then
    depends=("libc6 (>= $glibc)" libfreetype6 libx11-6 libxext6)
    recommends=(libxcursor1 libxinerama1 libxrandr2 libxrender1)
  else
    # Library names instead of package names: they are the same on Fedora, RHEL and openSUSE.
    [ "$arch" != amd64 ] || bits="(64bit)"
    depends=("libc.so.6(GLIBC_$glibc)$bits" "libfreetype.so.6()$bits" "libX11.so.6()$bits" "libXext.so.6()$bits")
    recommends=("libXcursor.so.1()$bits" "libXinerama.so.1()$bits" "libXrandr.so.2()$bits" "libXrender.so.1()$bits")
  fi

  # Debian keeps the license in the copyright file, the RPM distributions in /usr/share/licenses.
  # The doc and license types mark the files for rpm only: nfpm leaves such files out of a .deb.
  local license_dst="$docs/copyright" doc_type="" license_type=""
  if [ "$kind" = rpm ]; then
    license_dst="/usr/share/licenses/$name/LICENSE.txt" doc_type=doc license_type=license
  fi

  # Every value is quoted for YAML: the descriptions and the paths are written by this script.
  cat > "$config" <<YAML
name: "$name"
arch: "$arch"
platform: linux
version: "$version"
version_schema: none
release: "1"
section: sound
priority: optional
maintainer: "$maintainer"
vendor: OfficinaFX
homepage: "$homepage"
license: GPL-3.0-or-later
description: |-
  $summary
  OfficinaFX is a free and open-source suite of 70 audio effect plugins:
  dynamics, EQ, modulation, reverb, saturation, stereo and metering tools,
  and audio restoration. This package contains the $label plugins.
depends: $(ofx_yaml_list "${depends[@]}")
recommends: $(ofx_yaml_list "${recommends[@]}")
contents:
  - src: "$src"
    dst: "$dest"
    type: tree
  - src: "$work/docs-$format/THIRD_PARTY_NOTICES.txt"
    dst: "$docs/THIRD_PARTY_NOTICES.txt"
    type: "$doc_type"
    file_info:
      mode: 0644
  - src: "$work/docs-$format/LICENSE.txt"
    dst: "$license_dst"
    type: "$license_type"
    file_info:
      mode: 0644
deb:
  compression: xz
rpm:
  summary: "$summary"
  group: Applications/Multimedia
  compression: xz
YAML
  # "rpm:" is the last section of the file: the signature goes inside it.
  if [ "$kind" = rpm ] && [ -n "${OFX_RPM_SIGNING_KEY:-}" ]; then
    printf '%s\n' "$OFX_RPM_SIGNING_KEY" > "$work/signing-key.asc"
    printf '  signature:\n    key_file: "%s"\n' "$work/signing-key.asc" >> "$config"
    export NFPM_RPM_PASSPHRASE="${OFX_RPM_SIGNING_PASSPHRASE:-}"
  fi

  ofx_info "Packaging $name $version ($kind, $arch, glibc $glibc or newer)"
  nfpm package --config "$config" --packager "$kind" --target "$out/"
  rm -rf "${work:?}/${format:?}" "$work/signing-key.asc"
}

vst3="$(find "$archives" -maxdepth 1 -name 'OfficinaFX-linux-*-VST3.7z' | head -n 1)"
lv2="$(find "$archives" -maxdepth 1 -name 'OfficinaFX-linux-*-LV2.7z' | head -n 1)"
[ -n "$vst3" ] || ofx_die "no OfficinaFX-linux-*-VST3.7z in $archives"
[ -n "$lv2" ] || ofx_die "no OfficinaFX-linux-*-LV2.7z in $archives"
ofx_package vst3 "$vst3" OfficinaFX
ofx_package lv2 "$lv2" OfficinaFX-LV2
ls -l "$out"
