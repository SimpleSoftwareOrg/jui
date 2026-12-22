#!/usr/bin/env bash
# tools/ci/tests/apt_test.sh: .github/ci/apt.sh against stand-ins for apt-get and dpkg: it installs, gets over a hang and a failure, repairs
# between attempts, leaves the mirror alone while attempts succeed, and fails with a clear line after three.
set -uo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
cat > "$work/apt-get" <<'STUB'
#!/usr/bin/env bash
# PLAN names what each call does in turn: ok, fail or hang; past its end every call is ok.
echo "apt-get $*" >> "$WORK/calls"
count="$(grep -c '^apt-get' "$WORK/calls")"
read -ra plan <<< "$PLAN"
case "${plan[count - 1]:-ok}" in
  ok) exit 0 ;;
  fail) exit 100 ;;
  hang) sleep 30; echo "outlived its limit" >> "$WORK/calls" ;;
esac
STUB
cat > "$work/dpkg" <<'STUB'
#!/usr/bin/env bash
echo "dpkg $*" >> "$WORK/calls"
STUB
chmod +x "$work/apt-get" "$work/dpkg"
failed=0
check() { # check WHAT CONDITION...
  local what="$1"
  shift
  "$@" || { echo "apt_test: FAIL $what"; sed 's/^/  /' "$work/output" "$work/calls"; failed=1; }
}
run() { # run PLAN
  : > "$work/calls"
  echo 'http://azure.archive.ubuntu.com/ubuntu/' > "$work/mirrors"
  WORK="$work" PLAN="$1" APT_SUDO= APT_GET="$work/apt-get" APT_DPKG="$work/dpkg" APT_SECONDS=1 APT_PAUSE=0 APT_SOURCES="$work/mirrors" \
    "$here/../../../.github/ci/apt.sh" one two > "$work/output" 2>&1
  status=$?
}
called() { [ "$(grep -c "$1" "$work/calls")" = "$2" ]; }

run ""
check "a good run succeeds" [ "$status" = 0 ]
check "with one update" called 'update$' 1
check "and one install of the packages" called 'install -y --no-install-recommends one two$' 1
check "and no repair" called '^dpkg' 0
check "on the runner's own mirror" grep -q azure "$work/mirrors"

start=$SECONDS
run "ok hang"
check "a hung install is tried again" [ "$status" = 0 ]
check "within its limit" [ "$((SECONDS - start))" -lt 20 ]
check "and is said" grep -q 'install did not finish in 1 s' "$work/output"
check "after dpkg is repaired" called '^dpkg --configure -a$' 1
check "from archive.ubuntu.com" grep -qx 'http://archive.ubuntu.com/ubuntu/' "$work/mirrors"
check "the hung call was killed" called 'outlived' 0

run "fail"
check "a failed update is tried again" [ "$status" = 0 ]
check "without installing from it" called 'install' 1

run "fail hang fail"
check "three failures fail" [ "$status" = 1 ]
check "with a clear line" grep -q '^::error::apt.sh: three attempts failed, not installed: one two$' "$work/output"
check "after three updates" called 'update$' 3

[ "$failed" = 0 ] || exit 1
echo "apt_test: ok"
