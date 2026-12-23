#!/bin/sh
# Installs the official 7-Zip (static program, works in every image) while the build images are
# prepared. The distributions' own packages are old, and CentOS 7 has none for 32 bits.
set -eu
version=26.06
if [ "$(getconf LONG_BIT)" = 32 ]; then
  arch=x86; hash=53b527b3e5e1e7107abdbfce78bf16ca325b42e78e0b94c17dea1880cbef2e74
else
  arch=x64; hash=2b539cf067b2ad48e1baa5093dbaa8818b73542d1222a0ffde9dc5f2922ea62e
fi
file=/tmp/7z.tar.xz
curl -fsSL --retry 3 -o "$file" \
  "https://github.com/ip7z/7zip/releases/download/$version/7z$(echo "$version" | tr -d .)-linux-$arch.tar.xz"
echo "$hash  $file" | sha256sum -c -
tar -xJf "$file" -C /tmp 7zzs
install -m 755 /tmp/7zzs /usr/local/bin/7zz
rm -f "$file" /tmp/7zzs
