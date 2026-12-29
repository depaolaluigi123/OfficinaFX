#!/usr/bin/env bash
# Turns the Linux archives made by scripts/linux/build.sh (OfficinaFX-linux-*-VST3.tar.xz and -LV2.tar.xz)
# into system packages, one per format: officinafx-vst3 and officinafx-lv2.
# Usage: scripts/linux/packages.sh <deb|rpm> <amd64|i386> <folder with the two archives> <output folder>
#   deb  VST3 in /usr/lib/vst3/OfficinaFX, LV2 in /usr/lib/lv2 (Debian, Ubuntu and derivatives)
#   rpm  VST3 in /usr/lib/vst3/OfficinaFX, LV2 in /usr/lib64/lv2 (Fedora, RHEL, openSUSE: LV2 hosts
#        there look in the lib64 folder; VST3 hosts look in /usr/lib/vst3 on every distribution)
# The glibc the packages require is read from the plugins, so the archives of any variant work.
#
# Compression: xz with a 64 MiB dictionary (level 9), on one thread. Every plugin contains the same
# JUCE code, and only a dictionary that large finds it again in the next plugins: the packages are
# about 45 MB instead of about 240 MB with the 8 MiB dictionary of nfpm, which has no xz level.
# So the .deb is made by nfpm without compression and its data.tar is then compressed with
# "xz -9e", and the .rpm is made by rpmbuild (payload "w9.xzdio") and signed by rpmsign.
# Both decompress with 65 MiB of memory, like any package compressed with xz -9.
#
# Needs tar, xz, objdump and, for deb, nfpm (https://nfpm.goreleaser.com) and ar (binutils);
# for rpm, rpmbuild (Debian/Ubuntu: the rpm package) and, to sign, rpmsign and gpg.
# Environment variables:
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
ofx_require objdump "Install binutils"
ofx_require_archivers
if [ "$kind" = deb ]; then
  ofx_require nfpm "Install it from https://nfpm.goreleaser.com/install/"
  ofx_require ar "Install binutils"
else
  ofx_require rpmbuild "Install rpm (Debian/Ubuntu: sudo apt install rpm)"
  if [ -n "${OFX_RPM_SIGNING_KEY:-}" ]; then
    ofx_require rpmsign "Install rpm (Debian/Ubuntu: sudo apt install rpm)"
    ofx_require gpg "Install gnupg"
  fi
fi

repository="${GITHUB_REPOSITORY:-depaolaluigi123/OfficinaFX}"
maintainer="${OFX_PACKAGE_MAINTAINER:-OfficinaFX <${repository%%/*}@users.noreply.github.com>}"
homepage="${OFX_PACKAGE_HOMEPAGE:-https://github.com/$repository}"

work="$(mktemp -d)"
trap '[ -z "${GNUPGHOME:-}" ] || gpgconf --kill all >/dev/null 2>&1 || true; rm -rf "$work"' EXIT
mkdir -p "$out"
out="$(cd "$out" && pwd)"

# The signing key, for rpmsign, in a keyring of its own.
signing_key=""
if [ "$kind" = rpm ] && [ -n "${OFX_RPM_SIGNING_KEY:-}" ]; then
  GNUPGHOME="$work/gnupg"
  export GNUPGHOME
  mkdir -m 700 "$GNUPGHOME"
  printf '%s\n' "$OFX_RPM_SIGNING_KEY" | gpg --batch --quiet --import
  signing_key="$(gpg --batch --with-colons --list-secret-keys | awk -F: '$1 == "fpr" { print $10; exit }')"
  [ -n "$signing_key" ] || ofx_die "OFX_RPM_SIGNING_KEY does not contain a private key"
  printf '%s' "${OFX_RPM_SIGNING_PASSPHRASE:-}" > "$work/passphrase"
fi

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

# ofx_needed_libs <folder>: the shared libraries (sonames) that the plugins in the folder are linked
# with. They differ between the variants: the old_distros build also links libasound and librt.
ofx_needed_libs() {
  find "$1" -name '*.so' -exec objdump -p {} + | awk '$1 == "NEEDED" { print $2 }' | sort -u
}

# ofx_deb_package <soname>: the Debian package of a library the plugins are linked with ("" for the
# ones of libc6). A new library must be added here: the package would not depend on it otherwise.
ofx_deb_package() {
  case "$1" in
    libc.so.6|libm.so.6|libdl.so.2|libpthread.so.0|librt.so.1|ld-linux*.so.*) echo "" ;;
    libfreetype.so.6) echo libfreetype6 ;;
    libasound.so.2)   echo libasound2 ;;
    libz.so.1)        echo zlib1g ;;
    *) ofx_die "the plugins need $1: add its Debian package to ofx_deb_package in packages.sh" ;;
  esac
}

# ofx_yaml_list <item>...: the items as a YAML flow list of quoted strings.
ofx_yaml_list() {
  local item sep="" list="["
  for item in "$@"; do list="$list$sep\"$item\""; sep=", "; done
  echo "$list]"
}

# The description of both formats; $label is VST3 or LV2.
ofx_description() {
  cat <<TEXT
OfficinaFX is a free and open-source suite of 70 audio effect plugins:
dynamics, EQ, modulation, reverb, saturation, stereo and metering tools,
and audio restoration. This package contains the $1 plugins.
TEXT
}

# ofx_package <vst3|lv2> <archive> [folder inside the archive; none: the plugins are at its root]
ofx_package() {
  local format="$1" archive="$2" folder="${3:-}" name="officinafx-$1" src="$work/$1" dest version glibc
  local label summary docs="/usr/share/doc/officinafx-$1"
  rm -rf "$src"
  mkdir -p "$src"
  ofx_info "Unpacking $(basename "$archive")"
  tar -xJf "$archive" -C "$src"
  if [ -n "$folder" ]; then
    [ -d "$src/$folder" ] || ofx_die "$(basename "$archive") does not contain the $folder folder"
    src="$src/$folder"
  fi

  version="$(tr -d '[:space:]' < "$src/VERSION-OfficinaFX")"
  [ -n "$version" ] && [ "$version" != unknown ] || ofx_die "no version in $(basename "$archive")"
  version="$(ofx_package_version "$version")"
  glibc="$(ofx_min_glibc "$src")"
  [ -n "$glibc" ] || ofx_die "could not read the glibc version needed by the plugins"
  # The linked libraries, and the X11 ones that JUCE loads when a plugin window opens.
  local needed
  mapfile -t needed < <(ofx_needed_libs "$src")
  [ ${#needed[@]} -gt 0 ] || ofx_die "could not read the libraries needed by the plugins"

  # The documents go to the documentation folder; the README (how to copy the plugins by hand)
  # and the folder icon of the file managers are only for the archives.
  mkdir -p "$work/docs-$format"
  mv "$src/LICENSE-OfficinaFX.txt" "$work/docs-$format/LICENSE.txt"
  mv "$src/THIRD_PARTY_NOTICES-OfficinaFX.txt" "$work/docs-$format/THIRD_PARTY_NOTICES.txt"
  rm -f "$src/README-OfficinaFX.txt" "$src/VERSION-OfficinaFX" "$src/.directory" "$src/.officinafx.png"

  if [ "$format" = vst3 ]; then
    label=VST3 dest=/usr/lib/vst3/OfficinaFX
  else
    label=LV2 dest=/usr/lib/lv2
    [ "$kind" != rpm ] || [ "$arch" != amd64 ] || dest=/usr/lib64/lv2
  fi
  summary="OfficinaFX audio effect plugins ($label)"

  ofx_info "Packaging $name $version ($kind, $arch, glibc $glibc or newer)"
  if [ "$kind" = deb ]; then
    ofx_deb
  else
    ofx_rpm
  fi
  rm -rf "${work:?}/${format:?}" "$work/docs-$format"
}

# ofx_deb: the .deb of ofx_package (its local variables), with nfpm and then xz -9e.
ofx_deb() {
  local config="$work/$format.yaml" built="$work/nfpm" members="$work/ar" deb control lib pkg
  local depends=("libc6 (>= $glibc)")
  for lib in "${needed[@]}"; do
    pkg="$(ofx_deb_package "$lib")" || exit 1
    [ -z "$pkg" ] || depends+=("$pkg")
  done
  depends+=(libx11-6 libxext6)
  # Debian keeps the license in the copyright file. Every value is quoted for YAML: the
  # descriptions and the paths are written by this script.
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
$(ofx_description "$label" | sed 's/^/  /')
depends: $(ofx_yaml_list "${depends[@]}")
recommends: $(ofx_yaml_list libxcursor1 libxinerama1 libxrandr2 libxrender1)
contents:
  - src: "$src"
    dst: "$dest"
    type: tree
  - src: "$work/docs-$format/THIRD_PARTY_NOTICES.txt"
    dst: "$docs/THIRD_PARTY_NOTICES.txt"
    file_info:
      mode: 0644
  - src: "$work/docs-$format/LICENSE.txt"
    dst: "$docs/copyright"
    file_info:
      mode: 0644
deb:
  compression: none
YAML
  rm -rf "$built" "$members"
  mkdir -p "$built" "$members"
  nfpm package --config "$config" --packager deb --target "$built/"
  deb="$(find "$built" -maxdepth 1 -name '*.deb' | head -n 1)"
  [ -n "$deb" ] || ofx_die "nfpm did not make the .deb of $name"

  # A .deb is an ar archive of debian-binary, control.tar.* and data.tar.*, in this order: only
  # data.tar is compressed again, so everything else stays as nfpm wrote it.
  (cd "$members" && ar x "$deb")
  [ -f "$members/debian-binary" ] && [ -f "$members/data.tar" ] ||
    ofx_die "unexpected members in the .deb made by nfpm: $(ar t "$deb" | tr '\n' ' ')"
  control="$(cd "$members" && ls control.tar*)"
  ofx_info "Compressing the data of $name with xz -9e"
  xz -T1 -9e "$members/data.tar"
  rm -f "$out/$(basename "$deb")"
  (cd "$members" && ar rcD "$out/$(basename "$deb")" debian-binary "$control" data.tar.xz)
  rm -rf "$built" "$members" "$config"
}

# ofx_rpm: the .rpm of ofx_package (its local variables), with rpmbuild, signed by rpmsign.
ofx_rpm() {
  local top="$work/rpmbuild" spec rpm_arch=x86_64 bits="" files="$dest" dep rpm
  [ "$arch" = amd64 ] || rpm_arch=i686
  # Library names instead of package names: they are the same on Fedora, RHEL and openSUSE.
  [ "$arch" != amd64 ] || bits="(64bit)"
  # The LV2 folder is shared with the plugins of other packages: only the bundles belong to this one.
  [ "$format" = vst3 ] || files="$dest/*.lv2"
  rm -rf "$top"
  mkdir -p "$top/SPECS" "$top/BUILD" "$top/RPMS"
  spec="$top/SPECS/$name.spec"
  {
    cat <<SPEC
Name: $name
Version: $version
Release: 1
Summary: $summary
License: GPL-3.0-or-later
URL: $homepage
Vendor: OfficinaFX
Packager: $maintainer
Group: Applications/Multimedia
BuildArch: $rpm_arch
# The dependencies are the ones below: rpm would add those of every plugin file.
AutoReqProv: no
SPEC
    # libc.so.6 with the newest glibc version the plugins use, then every other linked library.
    echo "Requires: libc.so.6(GLIBC_$glibc)$bits"
    for dep in "${needed[@]}"; do
      [ "$dep" = libc.so.6 ] || echo "Requires: $dep()$bits"
    done
    for dep in "libX11.so.6()" "libXext.so.6()"; do
      echo "Requires: $dep$bits"
    done
    for dep in "libXcursor.so.1()" "libXinerama.so.1()" "libXrandr.so.2()" "libXrender.so.1()"; do
      echo "Recommends: $dep$bits"
    done
    cat <<SPEC

%description
$(ofx_description "$label")

%install
mkdir -p "%{buildroot}$dest" "%{buildroot}$docs" "%{buildroot}/usr/share/licenses/$name"
cp -a "$src/." "%{buildroot}$dest/"
install -m 0644 "$work/docs-$format/THIRD_PARTY_NOTICES.txt" "%{buildroot}$docs/"
install -m 0644 "$work/docs-$format/LICENSE.txt" "%{buildroot}/usr/share/licenses/$name/"

%files
%defattr(-,root,root,-)
$files
%dir $docs
%doc $docs/THIRD_PARTY_NOTICES.txt
%dir /usr/share/licenses/$name
%license /usr/share/licenses/$name/LICENSE.txt
SPEC
  } > "$spec"

  # No post-processing (strip, build-id links, debug packages): the plugins are already final.
  rpmbuild -bb --quiet --target "$rpm_arch" \
    --define "_topdir $top" \
    --define "_binary_payload w9.xzdio" \
    --define "_build_id_links none" \
    --define "debug_package %{nil}" \
    --define "__spec_install_post %{nil}" \
    --define "__os_install_post %{nil}" \
    "$spec"
  rpm="$(find "$top/RPMS" -name '*.rpm' | head -n 1)"
  [ -n "$rpm" ] || ofx_die "rpmbuild did not make the .rpm of $name"
  if [ -n "$signing_key" ]; then
    ofx_info "Signing $(basename "$rpm")"
    # __gpg: rpm looks for gpg2 by default, a name that Debian and Ubuntu do not have.
    rpmsign --addsign \
      --define "__gpg $(command -v gpg)" \
      --define "_gpg_name $signing_key" \
      --define "_gpg_path $GNUPGHOME" \
      --define "_gpg_digest_algo sha256" \
      --define "_gpg_sign_cmd_extra_args --batch --pinentry-mode loopback --passphrase-file $work/passphrase" \
      "$rpm" >/dev/null
  fi
  mv -f "$rpm" "$out/"
  rm -rf "$top"
}

vst3="$(find "$archives" -maxdepth 1 -name 'OfficinaFX-linux-*-VST3.tar.xz' | head -n 1)"
lv2="$(find "$archives" -maxdepth 1 -name 'OfficinaFX-linux-*-LV2.tar.xz' | head -n 1)"
[ -n "$vst3" ] || ofx_die "no OfficinaFX-linux-*-VST3.tar.xz in $archives"
[ -n "$lv2" ] || ofx_die "no OfficinaFX-linux-*-LV2.tar.xz in $archives"
ofx_package vst3 "$vst3" OfficinaFX
ofx_package lv2 "$lv2"
ls -l "$out"
