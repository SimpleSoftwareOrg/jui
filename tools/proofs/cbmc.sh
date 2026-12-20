#!/usr/bin/env bash
# tools/proofs/cbmc.sh DIR: CBMC, pinned: the Ubuntu 24.04 package of the upstream release, checked against its sha256 and unpacked
# into DIR without installing it (dpkg-deb -x, no root). Prints the path of the cbmc binary. Exit 0: unpacked and runs.
set -euo pipefail
version=6.11.0
sha256=b3721aa541038384d7801ea3aeabbcddc3e8845ac8f1cbff637cf8dec7481ac8
dir="$1"
deb="$dir/cbmc-$version.deb"
mkdir -p "$dir"
if [ ! -x "$dir/usr/bin/cbmc" ]; then
  curl -fsSL --retry 3 --max-time 300 -o "$deb.part" \
    "https://github.com/diffblue/cbmc/releases/download/cbmc-$version/ubuntu-24.04-cbmc-$version-Linux.deb"
  have="$(sha256sum < "$deb.part" | cut -c1-64)"
  [ "$have" = "$sha256" ] || { echo "cbmc.sh: the package has sha256 $have, not the pin $sha256" >&2; rm -f "$deb.part"; exit 1; }
  dpkg-deb -x "$deb.part" "$dir" && rm -f "$deb.part"
fi
"$dir/usr/bin/cbmc" --version > /dev/null
echo "$dir/usr/bin/cbmc"
