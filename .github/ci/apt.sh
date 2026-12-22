#!/usr/bin/env bash
# .github/ci/apt.sh PACKAGE...: apt-get update and install on a hosted runner, so that a stalled download or a stuck lock costs minutes and
# not the job's whole time limit. Each update and each install runs under a hard time limit; apt's own network timeouts and retries are low.
# Up to three attempts: before the next one, a dpkg that was interrupted is finished, and Azure's Ubuntu mirror (what hosted runners use) is
# replaced by archive.ubuntu.com. Sources and signature checks are otherwise as the runner has them. Exit 1 when every attempt failed.
# For its test: APT_SUDO, APT_GET, APT_DPKG, APT_SECONDS (the limit), APT_PAUSE, APT_SOURCES (the files that name the mirror).
set -uo pipefail
[ "$#" -gt 0 ] || { echo "apt.sh: no package" >&2; exit 2; }
read -ra sudo <<< "${APT_SUDO-sudo}"
apt_get="${APT_GET:-apt-get}" dpkg="${APT_DPKG:-dpkg}" seconds="${APT_SECONDS:-90}" pause="${APT_PAUSE:-10}"
read -ra sources <<< "${APT_SOURCES-/etc/apt/apt-mirrors.txt /etc/apt/sources.list /etc/apt/sources.list.d/ubuntu.sources}"
options=(-o Acquire::Retries=1 -o Acquire::http::Timeout=15 -o Acquire::https::Timeout=15 -o DPkg::Lock::Timeout=60)
limited() { # limited COMMAND...: as root, killed with its children after $seconds
  "${sudo[@]}" timeout -k 10 "$seconds" env DEBIAN_FRONTEND=noninteractive "$@" < /dev/null
}
attempt() { # attempt PACKAGE...
  local step status
  for step in update install; do
    if [ "$step" = update ]; then
      limited "$apt_get" -q "${options[@]}" update
    else
      limited "$apt_get" -q "${options[@]}" install -y --no-install-recommends "$@"
    fi
    status=$?
    [ "$status" != 124 ] && [ "$status" != 137 ] || echo "apt.sh: $step did not finish in $seconds s"
    [ "$status" = 0 ] || return 1
  done
}
for number in 1 2 3; do
  echo "apt.sh: attempt $number: $*"
  start=$SECONDS
  if attempt "$@"; then
    echo "apt.sh: installed in $((SECONDS - start)) s, attempt $number"
    exit 0
  fi
  echo "apt.sh: attempt $number failed after $((SECONDS - start)) s"
  [ "$number" != 3 ] || break
  sleep "$pause"
  for file in "${sources[@]}"; do
    [ ! -f "$file" ] || "${sudo[@]}" sed -i 's#//azure\.archive\.ubuntu\.com/#//archive.ubuntu.com/#g' "$file"
  done
  limited "$dpkg" --configure -a || echo "apt.sh: dpkg --configure -a failed"
done
echo "::error::apt.sh: three attempts failed, not installed: $*"
exit 1
