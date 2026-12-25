#!/usr/bin/env bash
# tools/fonts/fetch.sh DIRECTORY < PINS: brings the pinned files into DIRECTORY, one line `NAME URL SHA256` each. A copy kept there (in CI from
# the Actions cache) is judged by the same SHA-256 as a fetched one, before anything uses it: one that differs is fetched again. A source
# that does not answer is said in one line. The last line says how many were kept and how many fetched. Exit 0: every file has its pin.
set -euo pipefail
directory="${1:?usage: fetch.sh DIRECTORY < PINS}"
mkdir -p "$directory"
pinned() { echo "$2  $1" | sha256sum -c --quiet - > /dev/null 2>&1; }
kept=0 fetched=0
while read -r name url sum; do
  [ -n "$name" ] || continue
  [[ "$sum" =~ ^[0-9a-f]{64}$ ]] || { echo "fonts: $name has no SHA-256 to hold it to" >&2; exit 1; }
  path="$directory/$name"
  if pinned "$path" "$sum"; then
    kept=$((kept + 1))
    continue
  fi
  [ ! -e "$path" ] || echo "fonts: the kept copy of $name does not match its pinned SHA-256, fetching it" >&2
  rm -f "$path" "$path.new"
  answer="$(curl -fsSL --retry 5 --retry-all-errors --connect-timeout 20 -w '%{http_code}' -o "$path.new" "$url" 2> /dev/null)" || {
    rm -f "$path.new"
    said="answers ${answer: -3}"
    [[ "$answer" =~ [1-5][0-9][0-9]$ ]] || said="does not answer"
    echo "fonts: the source of $name $said, and no copy is kept: $url" >&2
    exit 1
  }
  pinned "$path.new" "$sum" || { rm -f "$path.new"; echo "fonts: $name as fetched does not match its pinned SHA-256: $url" >&2; exit 1; }
  mv "$path.new" "$path"
  fetched=$((fetched + 1))
done
echo "fonts: $kept pinned files kept, $fetched fetched"
