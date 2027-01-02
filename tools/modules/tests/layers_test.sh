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
{ echo '{'; target base:base cxx_library 'src/base.c", "jui//base/tests/x.c' '"jui//core:core"' ''; echo ,; target core:core cxx_library src/core.c '' ''; echo ,
  target base:kit cxx_library 'tests/a.c", "jui//base/tests/b.c' '"jui//core:core"' ''; echo '}'; } > "$work/targets"
expect "one source below tests/ makes no test of a library" 1 "jui//base:base uses jui//core:core" 'base\t\n'
expect "a library whose sources are all below tests/ uses what it likes" 1 "layers: 1 red" 'base\t\n'
echo nothing > "$work/targets"
expect "an answer that cannot be read" 2 "cannot be read" 'core\tbase\n'
asked() { # asked WHAT CODE WORDS: without a file of targets, so the script asks the Buck2 of this test
  local code=0 said
  cases=$((cases + 1))
  said="$(BUCK2="$work/buck2" "$here/layers.sh" "" "$work/list" 2>&1)" || code=$?
  if [ "$code" != "$2" ] || [[ "$said" != *"$3"* ]]; then echo "layers_test: $1: exit $code, $said"; fail=1; fi
}
printf 'core\tbase\n' > "$work/list"
printf '#!/bin/sh\ncase "$*" in *cxx_library*cxx_binary*cxx_test*) ;; *) exit 1 ;; esac\necho "{}"\n' > "$work/buck2"; chmod +x "$work/buck2"
asked "it asks for libraries, programs and tests" 1 "core does not use base any more"
printf '#!/bin/sh\necho "no daemon" >&2\nexit 1\n' > "$work/buck2"
asked "Buck2 has no answer" 2 "Buck2 did not name the targets"
[ "$fail" = 0 ] && echo "layers_test: $cases cases ok"
exit "$fail"
