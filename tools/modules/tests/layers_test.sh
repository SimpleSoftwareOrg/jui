#!/usr/bin/env bash
# tools/modules/tests/layers_test.sh: what layers.sh allows and refuses, with a made-up answer of Buck2 and a made-up list.
set -euo pipefail
here="$(cd "$(dirname "$0")/.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
fail=0 cases=0
target() { echo "\"jui//$1\": {\"buck.type\": \"$2\", \"srcs\": [\"$3\"], \"deps\": [$4], \"exported_deps\": [$5]}"; } # target NAME KIND SOURCE DEPS EXPORTED
{ echo '{'; target base:base cxx_library src/base.c '' ''; echo ,; target core:core cxx_library src/core.c '"jui//base:base", "toolchains//:cxx"' ''; echo ,
  target core:kit cxx_library tests/kit.c '"jui//platform/web:host"' ''; echo ,; target core/part:part_test cxx_test src/part.c '"jui//tools/big/a:a"' ''; echo ,
  target platform/web:host cxx_library host.c '"jui//core:core"' '"jui//base:base"'; echo ,; target tools/big/a:a cxx_binary a.c '"jui//tools/big:b"' ''; echo '}'; } > "$work/targets"
expect() { # expect WHAT CODE WORDS LIST
  local code=0 said
  cases=$((cases + 1))
  printf '%b' "$4" > "$work/list"
  said="$("$here/layers.sh" "$work/targets" "$work/list" 2>&1)" || code=$?
  if [ "$code" != "$2" ] || [[ "$said" != *"$3"* ]]; then echo "layers_test: $1: exit $code, $said"; fail=1; fi
}
expect "every use is allowed, and tests use what they like" 0 "3 uses between folders, each allowed" '# why\ncore\tbase\nplatform/web\tcore base\n'
expect "a use that no row allows" 1 "jui//core:core uses jui//base:base: layers.tsv does not allow core to use base" 'core\t\nplatform/web\tcore base\n'
expect "a folder without a row" 1 "does not allow platform/web to use core" 'core\tbase\n'
expect "what a library hands on counts" 1 "jui//platform/web:host uses jui//base:base" 'core\tbase\nplatform/web\tcore\n'
expect "a row for one target" 0 "each allowed" 'core\t\njui//core:core\tbase\nplatform/web\tcore base\n'
expect "a use that is gone" 1 "base does not use core any more" 'base\tcore\ncore\tbase\nplatform/web\tcore base\n'
expect "a row twice" 1 "there twice: core" 'core\tbase\ncore\tbase\nplatform/web\tcore base\n'
expect "a row without a tab" 1 "not a folder, a tab and folders: base" 'base\ncore\tbase\nplatform/web\tcore base\n'
echo nothing > "$work/targets"
expect "an answer that cannot be read" 2 "cannot be read" 'core\tbase\n'
[ "$fail" = 0 ] && echo "layers_test: $cases cases ok"
exit "$fail"
