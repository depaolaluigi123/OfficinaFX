#!/usr/bin/env bash
# Regenerates resources/icon/ (officinafx.png/.ico/.icns) from docs/images/officinafx-icon.svg.
# Needs ImageMagick ("convert") and python3. The generated files are committed: run this only
# when the logo changes. GPLv3.
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
svg="$root/docs/images/officinafx-icon.svg"
out="$root/resources/icon"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
mkdir -p "$out"

render() { convert -background none -density 384 "$svg" -resize "${1}x${1}" -depth 8 "$2"; }

cp "$root/docs/images/officinafx-icon-256.png" "$out/officinafx.png"

sizes=(16 24 32 48 64 128 256)
for s in "${sizes[@]}"; do render "$s" "$tmp/$s.png"; done
convert "$tmp/16.png" "$tmp/24.png" "$tmp/32.png" "$tmp/48.png" "$tmp/64.png" "$tmp/128.png" "$tmp/256.png" \
  -depth 8 "$out/officinafx.ico"

for s in 128 256 512 1024; do render "$s" "$tmp/i$s.png"; done
python3 -I - "$tmp" "$out/officinafx.icns" <<'PY'
import struct, sys
tmp, dest = sys.argv[1], sys.argv[2]
entries = b""
for kind, size in (("ic07", 128), ("ic08", 256), ("ic09", 512), ("ic10", 1024)):
    png = open(f"{tmp}/i{size}.png", "rb").read()
    entries += kind.encode() + struct.pack(">I", len(png) + 8) + png
open(dest, "wb").write(b"icns" + struct.pack(">I", len(entries) + 8) + entries)
PY
echo "Icons written to $out"
