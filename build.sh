#!/usr/bin/env bash
# build.sh [stock 2.3.5 image] [output file]
# Builds the one release image: 2MB, with the FTP server and the large hard drive fixes.
set -euo pipefail
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
stock=${1:-$here/XeniumOS_2.3.5.bin}
out=${2:-$here/out/XeniumOS_3.0.0.bin}

for tool in python3 gcc ld objcopy nm; do
    command -v "$tool" >/dev/null || { echo "error: $tool not found" >&2; exit 1; }
done
[ -f "$stock" ] || { echo "error: stock image not found: $stock" >&2; exit 1; }

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
if ! FTP=1 LBA=1 python3 "$here/build.py" "$stock" "$tmp" >"$tmp/log" 2>&1; then
    cat "$tmp/log" >&2
    echo "error: build failed, nothing written" >&2
    exit 1
fi
grep -v '^ld: ' "$tmp/log" || true
mkdir -p "$(dirname "$out")"
cp "$tmp/XeniumOS_3.0.0_4MB_FTP_LBA.bin" "$out"
echo "wrote $out"
sha256sum "$out" | cut -d' ' -f1
