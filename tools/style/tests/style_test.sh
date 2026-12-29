#!/usr/bin/env bash
# tools/style/tests/style_test.sh: the house rules (tools/style/style.awk) on the files of cases/, with every awk found of gawk, mawk and awk.
# Exit 0: good.c passes and every other case fails with its own problem.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
failed=0
check() { # check AWK FILE WANTED: WANTED empty means no problem, else a text the output must hold
  local tool="$1" file="$2" wanted="$3" out code=0
  out="$("$tool" -f "$here/../../report_only/list.awk" -f "$here/../style.awk" "$here/cases/$file" 2>&1)" || code=$?
  if [ -z "$wanted" ] && [ "$code" = 0 ] && [ -z "$out" ]; then echo "ok   $tool $file"; return; fi
  if [ -n "$wanted" ] && [ "$code" != 0 ] && grep -qF "$wanted" <<< "$out"; then echo "ok   $tool $file"; return; fi
  echo "FAIL $tool $file: exit $code, wanted '${wanted:-no problem}'"; sed 's/^/     /' <<< "$out"; failed=1
}
for tool in gawk mawk awk; do
  command -v "$tool" > /dev/null || continue
  check "$tool" good.c ""
  check "$tool" comment.c "a comment"
  check "$tool" line_comment.c "a comment"
  check "$tool" pragma.c "a pragma"
  check "$tool" macro.c "a macro of more than one expression: TWO_STATEMENTS"
  check "$tool" undef.c "a directive that is no #include"
  check "$tool" short.c "a short name: xy"
  check "$tool" alloc.c "an allocation: malloc"
  check "$tool" text_width.c "a text drawn without a width"
done
exit "$failed"
