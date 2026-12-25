#!/usr/bin/env bash
# tools/fonts/tests/fetch_test.sh: tools/fonts/fetch.sh against a stand-in for curl: a kept file with its pinned SHA-256 is not fetched, a kept
# one that differs is fetched again and never used, a fetched one that differs fails, and a source that is away is one line that names it.
set -uo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/bin"
cat > "$work/bin/curl" <<'STUB'
#!/usr/bin/env bash
# ANSWER: a text is what the source holds; 503 fails as curl does after its retries, none is a host that does not answer.
echo "$*" >> "$WORK/calls"
while [ "$1" != -o ]; do shift; done
case "$ANSWER" in
  503) for _ in 1 2 3; do echo "curl: (22) The requested URL returned error: 503" >&2; done; printf 503; exit 22 ;;
  none) echo "curl: (6) Could not resolve host" >&2; printf 000; exit 6 ;;
  *) printf '%s' "$ANSWER" > "$2"; printf 200 ;;
esac
STUB
chmod +x "$work/bin/curl"
sum="$(printf good | sha256sum | cut -d' ' -f1)"
failed=0 code=0
run() { # run ANSWER: one pinned file, "good", from a source that gives ANSWER
  : > "$work/calls"
  code=0
  echo "one.ttf https://fonts.example/one.ttf $sum" | WORK="$work" ANSWER="$1" PATH="$work/bin:$PATH" "$here/../fetch.sh" "$work/kept" > "$work/output" 2>&1 || code=$?
}
check() { # check WHAT CONDITION...
  local what="$1"
  shift
  "$@" || { echo "fetch_test: FAIL $what (exit $code)"; sed 's/^/  /' "$work/output" "$work/calls"; failed=1; }
}
holds() { [ "$(cat "$work/kept/one.ttf" 2> /dev/null)" = "$1" ]; }
says() { grep -qF "$1" "$work/output"; }
lines() { [ "$(wc -l < "$work/output")" = "$1" ]; }
calls() { [ "$(wc -l < "$work/calls")" = "$1" ]; }

run 503
check "a source that is away fails when nothing is kept" [ "$code" = 1 ]
check "it is told in one line" lines 1
check "the line names the file, the answer and the source" says 'fonts: the source of one.ttf answers 503, and no copy is kept: https://fonts.example/one.ttf'
run none
check "a host that does not answer is told so" says 'fonts: the source of one.ttf does not answer, and no copy is kept'
run bad
check "a fetched file with another SHA-256 fails" [ "$code" = 1 ]
check "the line says that it was fetched" says 'one.ttf as fetched does not match its pinned SHA-256'
check "it is not kept" [ ! -e "$work/kept/one.ttf" ]
run good
check "a fetched file with its SHA-256 is kept" holds good
check "the last line counts it" says 'fonts: 0 pinned files kept, 1 fetched'
run 503
check "a kept file needs no source" [ "$code" = 0 ]
check "nothing is asked of the source" calls 0
check "the last line says that it was kept" says 'fonts: 1 pinned files kept, 0 fetched'
printf bad > "$work/kept/one.ttf"
run 503
check "a kept file with another SHA-256 is not used when the source is away" [ "$code" = 1 ]
check "it is told, with the source" says 'the kept copy of one.ttf does not match its pinned SHA-256'
check "nor is it left there" [ ! -e "$work/kept/one.ttf" ]
printf bad > "$work/kept/one.ttf"
run good
check "a kept file with another SHA-256 is fetched again" holds good
sum=
run good
check "a file without a SHA-256 is refused" [ "$code" = 1 ]
[ "$failed" = 0 ] && echo "fetch_test: ok"
exit "$failed"
