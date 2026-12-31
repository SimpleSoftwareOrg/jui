#!/usr/bin/env bash
# platform/linux/wayland/tools/tests/opcodes_test.sh: platform/linux/wayland/tools/opcodes.sh writes wayland/src/opcodes.h from
# the protocol XML and, with --check, is green while it matches and red on a difference or on a form it cannot read.
set -euo pipefail
export LC_ALL=C
here="$(cd "$(dirname "$0")" && pwd)"
program="$here/../opcodes.sh"
root="$(cd "$here/../../../../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
failures=0
fault() { echo "opcodes_test: $1" >&2; failures=$((failures + 1)); }

xml="$work/xml"
mkdir -p "$xml"
cp "$root/platform/linux/wayland/xml/"*.xml "$xml/"

"$program" "$xml" "$work/opcodes.h" || fault "the protocol XML does not generate opcodes.h"
cmp -s "$work/opcodes.h" "$root/platform/linux/wayland/src/opcodes.h" || fault "opcodes.h is stale: run platform/linux/wayland/tools/opcodes.sh"

"$program" "$xml" "$root/platform/linux/wayland/src/opcodes.h" --check || fault "--check on the committed header is red"
"$program" "$xml" "$work/opcodes.h" --check > "$work/out" || fault "the freshly written header does not check"
grep -q "^opcodes: up to date$" "$work/out" || fault "the check does not say up to date"

printf 'x\n' >> "$work/opcodes.h"
if "$program" "$xml" "$work/opcodes.h" --check > "$work/out" 2>&1; then
  fault "--check missed a difference"
elif ! grep -q "differs from the protocol XML" "$work/out"; then
  fault "--check on a difference does not say it differs"
fi

mkdir -p "$work/span"
cp "$xml/"*.xml "$work/span/"
perl -0pi -e 's/    <request name="sync">/    <request\n    name="sync">/' "$work/span/wayland.xml"
if "$program" "$work/span" "$work/span.h" > "$work/out" 2>&1; then
  fault "an element over two lines wrote a header"
elif ! grep -q "over two lines" "$work/out"; then
  fault "an element over two lines has no clear word"
fi

mkdir -p "$work/unknown"
cp "$xml/"*.xml "$work/unknown/"
perl -0pi -e 's/<interface name="wl_display" version="1">/<interface name="wl_display_renamed" version="1">/' "$work/unknown/wayland.xml"
if "$program" "$work/unknown" "$work/unknown.h" > "$work/out" 2>&1; then
  fault "an unknown interface wrote a header"
elif ! grep -q "unknown interface wl_display" "$work/out"; then
  fault "an unknown interface has no clear word"
fi

mkdir -p "$work/nameless"
cp "$xml/"*.xml "$work/nameless/"
perl -0pi -e 's/    <request name="sync">/    <request type="x">/' "$work/nameless/wayland.xml"
if "$program" "$work/nameless" "$work/nameless.h" > "$work/out" 2>&1; then
  fault "a request without a name wrote a header"
elif ! grep -q "without a name" "$work/out"; then
  fault "a request without a name has no clear word"
fi

if "$program" > /dev/null 2>&1; then
  fault "no argument did not fail"
fi

[ "$failures" = 0 ] && echo "opcodes_test: all hold"
exit "$failures"
