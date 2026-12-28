#!/usr/bin/env bash
# Builds a signed APT repository and a signed DNF/zypper repository from the packages made by
# scripts/linux/packages.sh, as a static website (GitHub Pages serves it; see build.yml).
# Usage: scripts/linux/package_repos.sh <packages folder> <output folder> <base URL of the site>
# The output folder gets:
#   officinafx.asc / officinafx.gpg  the public key (ASCII-armored / binary, for /etc/apt/keyrings)
#   apt/                             "deb [signed-by=...] <base URL>/apt stable main"
#   rpm/                             the DNF repository, with rpm/officinafx.repo to download
#   index.html                       the installation instructions
# Environment variables:
#   OFX_REPO_SIGNING_KEY         ASCII-armored private OpenPGP key (the same one that signs the RPMs)
#   OFX_REPO_SIGNING_PASSPHRASE  its passphrase, if it has one
# Needs gpg, apt-ftparchive (Debian/Ubuntu: apt-utils) and createrepo_c.
set -euo pipefail
. "$(dirname "${BASH_SOURCE[0]}")/../common.sh"

[ $# -eq 3 ] || ofx_die "usage: scripts/linux/package_repos.sh <packages folder> <output folder> <base URL>"
packages="$1" site="$2" base_url="${3%/}"
[ -n "${OFX_REPO_SIGNING_KEY:-}" ] || ofx_die "OFX_REPO_SIGNING_KEY is not set: the repositories must be signed"
ofx_require gpg "Install gnupg"
ofx_require apt-ftparchive "Install apt-utils"
ofx_require createrepo_c "Install createrepo-c"
ls "$packages"/*.deb >/dev/null 2>&1 || ofx_die "no .deb packages in $packages"
ls "$packages"/*.rpm >/dev/null 2>&1 || ofx_die "no .rpm packages in $packages"

GNUPGHOME="$(mktemp -d)"
export GNUPGHOME
trap 'gpgconf --kill all >/dev/null 2>&1 || true; rm -rf "$GNUPGHOME"' EXIT
printf '%s\n' "$OFX_REPO_SIGNING_KEY" | gpg --batch --quiet --import
key="$(gpg --batch --with-colons --list-secret-keys | awk -F: '$1 == "fpr" { print $10; exit }')"
[ -n "$key" ] || ofx_die "OFX_REPO_SIGNING_KEY does not contain a private key"
gpg_sign() {
  gpg --batch --yes --pinentry-mode loopback --passphrase "${OFX_REPO_SIGNING_PASSPHRASE:-}" \
    --local-user "$key" --digest-algo SHA512 "$@"
}

rm -rf "$site"
mkdir -p "$site"
gpg --batch --armor --export "$key" > "$site/officinafx.asc"
gpg --batch --export "$key" > "$site/officinafx.gpg"

# ---- APT: one "stable" suite with the "main" component, a pool shared by the architectures.
ofx_info "APT repository"
apt="$site/apt"
mkdir -p "$apt/pool/main"
cp "$packages"/*.deb "$apt/pool/main/"
archs="$(for deb in "$apt"/pool/main/*.deb; do dpkg-deb -f "$deb" Architecture; done | sort -u | tr '\n' ' ')"
archs="${archs% }"
for arch in $archs; do
  dir="$apt/dists/stable/main/binary-$arch"
  mkdir -p "$dir"
  (cd "$apt" && apt-ftparchive --arch "$arch" packages pool) > "$dir/Packages"
  gzip -9nk "$dir/Packages"
  xz -9k "$dir/Packages"
done
apt-ftparchive \
  -o APT::FTPArchive::Release::Origin=OfficinaFX \
  -o APT::FTPArchive::Release::Label=OfficinaFX \
  -o APT::FTPArchive::Release::Suite=stable \
  -o APT::FTPArchive::Release::Codename=stable \
  -o APT::FTPArchive::Release::Components=main \
  -o "APT::FTPArchive::Release::Architectures=$archs" \
  -o APT::FTPArchive::Release::Description="OfficinaFX audio plugins" \
  release "$apt/dists/stable" > "$apt/Release.tmp"
mv "$apt/Release.tmp" "$apt/dists/stable/Release"
gpg_sign --clearsign -o "$apt/dists/stable/InRelease" "$apt/dists/stable/Release"
gpg_sign --armor --detach-sign -o "$apt/dists/stable/Release.gpg" "$apt/dists/stable/Release"

# ---- DNF / zypper: the RPMs are signed by packages.sh, the metadata here (repo_gpgcheck).
ofx_info "DNF repository"
rpm="$site/rpm"
mkdir -p "$rpm/packages"
cp "$packages"/*.rpm "$rpm/packages/"
createrepo_c --quiet --general-compress-type=xz "$rpm"
gpg_sign --armor --detach-sign -o "$rpm/repodata/repomd.xml.asc" "$rpm/repodata/repomd.xml"
cat > "$rpm/officinafx.repo" <<REPO
[officinafx]
name=OfficinaFX
baseurl=$base_url/rpm
enabled=1
gpgcheck=1
repo_gpgcheck=1
gpgkey=$base_url/officinafx.asc
REPO

# ---- The instructions, at the root of the site.
cat > "$site/index.html" <<HTML
<!DOCTYPE html>
<html lang="en">
<head><meta charset="utf-8"><title>OfficinaFX package repositories</title>
<meta name="viewport" content="width=device-width, initial-scale=1">
<style>body{font-family:system-ui,sans-serif;max-width:52rem;margin:2rem auto;padding:0 1rem;line-height:1.5}
pre{background:#f4f4f4;padding:.8rem;overflow-x:auto}</style></head>
<body>
<h1>OfficinaFX package repositories</h1>
<p>Packages: <code>officinafx-vst3</code> (VST3 plugins in <code>/usr/lib/vst3/OfficinaFX</code>) and
<code>officinafx-lv2</code> (LV2 plugins in <code>/usr/lib/lv2</code>, <code>/usr/lib64/lv2</code> on RPM distributions).
Signing key fingerprint: <code>$key</code>.</p>
<h2>Debian, Ubuntu (APT)</h2>
<pre>sudo install -d -m 0755 /etc/apt/keyrings
curl -fsSL $base_url/officinafx.gpg | sudo tee /etc/apt/keyrings/officinafx.gpg &gt;/dev/null
echo "deb [signed-by=/etc/apt/keyrings/officinafx.gpg] $base_url/apt stable main" | sudo tee /etc/apt/sources.list.d/officinafx.list
sudo apt update
sudo apt install officinafx-vst3 officinafx-lv2</pre>
<h2>Fedora, RHEL, Rocky, Alma (DNF)</h2>
<pre>sudo curl -fsSL -o /etc/yum.repos.d/officinafx.repo $base_url/rpm/officinafx.repo
sudo dnf install officinafx-vst3 officinafx-lv2</pre>
<h2>openSUSE (zypper)</h2>
<pre>sudo zypper addrepo $base_url/rpm/officinafx.repo
sudo zypper install officinafx-vst3 officinafx-lv2</pre>
<h2>Arch Linux (AUR)</h2>
<p>Prebuilt (package base <code>officinafx-bin</code>):</p>
<pre>yay -S officinafx-vst3-bin officinafx-lv2-bin</pre>
<p>Built from source (package base <code>officinafx</code>):</p>
<pre>yay -S officinafx-vst3 officinafx-lv2</pre>
</body>
</html>
HTML
ofx_info "Repositories written to $site"
