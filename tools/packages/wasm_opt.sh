#!/usr/bin/env bash
# tools/packages/wasm_opt.sh OUT: puts wasm-opt of binaryen (Apache License 2.0), pinned below, at OUT, for the second pass over the linked wasm
# modules (link.sh). It is taken from the release archive on GitHub, checked against its SHA-256. A box without a network brings the program along:
# KEPT, beside the restored toolchains of the gate, read when it is there and held to the program's own SHA-256. Nothing else of the machine is looked at.
# Runs as an action of the build (package.bzl), from the root of the checkout. WASM_OPT_URL, WASM_OPT_KEPT and WASM_OPT_RETRIES are for the
# test: what they name must have the same sums. Linux x86-64; the program is linked statically. To raise the version: the three pins, and both sums are of the
# files as downloaded and unpacked. Exit 1, without OUT: a sum does not match, or the download failed.
set -euo pipefail
version="version_134.a"
archive_sha256="1d36402f83ccef82f7d53ed5cc4a1f55b73b4e9e141e469397cdcdc33d46f6dd"
program_sha256="125b4f8d52b69b4192275dd06aaac77f3dafe6503916af25994ba50fc3537ffa"
url="${WASM_OPT_URL:-https://github.com/WebAssembly/binaryen/releases/download/$version/binaryen-$version-x86_64-linux.tar.gz}"
kept="${WASM_OPT_KEPT:-gate/toolchains/prefetched/jui-tools/binaryen-$version/bin/wasm-opt}"
out="$1"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
holds() { # holds FILE SHA256 NAME
  [ "$(sha256sum < "$1" | cut -d ' ' -f 1)" = "$2" ] || { echo "wasm_opt: $3 does not match the pinned SHA-256" >&2; exit 1; }
}
if [ -f "$kept" ]; then
  cp "$kept" "$work/wasm-opt"
  holds "$work/wasm-opt" "$program_sha256" "$kept"
else
  curl -fsSL --retry "${WASM_OPT_RETRIES:-5}" --retry-all-errors --connect-timeout 20 -o "$work/archive.tar.gz" "$url" || { echo "wasm_opt: $url does not come, and there is no $kept" >&2; exit 1; }
  holds "$work/archive.tar.gz" "$archive_sha256" "$url"
  tar -xzf "$work/archive.tar.gz" -C "$work" --no-same-owner --strip-components=2 "binaryen-$version/bin/wasm-opt"
  holds "$work/wasm-opt" "$program_sha256" "wasm-opt of $url"
fi
chmod 755 "$work/wasm-opt"
mv "$work/wasm-opt" "$out"
