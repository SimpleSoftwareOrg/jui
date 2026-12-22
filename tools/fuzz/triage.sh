#!/usr/bin/env bash
# tools/fuzz/triage.sh BIN FINDING LABEL WORK: one finding of the nightly fuzz campaign (tools/fuzz/campaign.sh). FINDING is
# libFuzzer's artifact (crash-, leak-, timeout- or oom-<sha1>) for the c_fuzz target LABEL built as BIN. A crash or leak is minimised
# first (-minimize_crash, at most 60 s); the input then runs once more under the sanitizers for a clean report. The signature
# "<kind> in <first function of the product>" names it; the issue title is "fuzz: <target>: <signature>". WORK gets <sha1>.title,
# <sha1>.md (the issue body: run, reproduce commands, the reproducer as Base64, the report) and <sha1>.input. With FILE_ISSUES=1 it
# files the issue with gh, or comments on the open issue of the same title. Exit 0: triaged (a finding is still a finding).
set -uo pipefail
bin="$1" finding="$2" label="$3" work="$4"
package="${label%%:*}" package="${package#//}" name="${label##*:}"
base="$(basename "$finding")" kind="${base%%-*}" id="${base#*-}"
mkdir -p "$work"
input="$work/$id.input" report="$work/$id.report"
cp "$finding" "$input"
if [ "$kind" = crash ] || [ "$kind" = leak ]; then
  timeout 120 "$bin" -minimize_crash=1 -max_total_time=60 -exact_artifact_path="$work/$id.min" "$finding" > /dev/null 2>&1
  [ -s "$work/$id.min" ] && cp "$work/$id.min" "$input"
fi
timeout 120 "$bin" -timeout=25 -rss_limit_mb=2048 "$input" > "$report" 2>&1

what() {
  local line
  line="$(grep -m 1 -oE 'ERROR: (AddressSanitizer|LeakSanitizer|libFuzzer): (deadly signal|[A-Za-z-]+)|runtime error: .*' "$report")"
  case "$line" in
    "runtime error: "*) echo "${line#runtime error: }" | sed -E 's/[0-9]+/N/g' | cut -c1-70 ;;
    *LeakSanitizer*) echo "memory leak" ;;
    ERROR:*) echo "${line##*: }" ;;
    *) echo "$kind" ;;
  esac
}

where() {
  local frame location
  while read -r frame location; do
    [ -f "${location%%:*}" ] && { echo "$frame"; return; }
  done < <(sed -nE 's/^ *#[0-9]+ 0x[0-9a-f]+ in ([^ ]+) ([^ ]+)$/\1 \2/p' "$report")
}

lane() {
  case "$package" in
    conformance | protocol* | records*) echo protocol ;;
    core*) echo core ;;
    render* | text*) echo render ;;
    packages* | core/components*) echo catalog ;;
  esac
}

body() {
  local bytes sha
  bytes="$(wc -c < "$input")" sha="$(sha256sum "$input" | cut -c1-64)"
  echo "The nightly fuzz campaign (\`nightly.yml\`, job \`fuzz\`, \`tools/fuzz/campaign.sh\`) found a $kind in \`$label\`."
  echo
  echo "- Signature: \`$signature\`"
  echo "- Commit: ${GITHUB_SHA:-local}"
  echo "- Run: ${GITHUB_SERVER_URL:-https://github.com}/${GITHUB_REPOSITORY:-local}/actions/runs/${GITHUB_RUN_ID:-0}"
  echo "- Reproducer: $bytes bytes, sha256 \`$sha\`$( [ "$kind" = crash ] || [ "$kind" = leak ] && echo ', minimised')"
  echo
  echo "Reproduce from the root (the input is the Base64 block below):"
  echo
  echo '```sh'
  echo "buck2 build --config-file .github/ci/local.buckconfig --target-platforms toolchains//:linux_fuzz --show-full-output //$package:${name}__bin"
  echo "base64 -d > reproducer <<'EOF'"
  if [ "$bytes" -le 8192 ]; then base64 -w 76 "$input"; else echo "(over 8 KiB: see the run's fuzz-findings artifact)"; fi
  echo "EOF"
  echo "<the ${name}__bin path printed above> reproducer"
  echo '```'
  echo
  echo "Report (first 80 lines):"
  echo
  echo '```text'
  awk '/ERROR: |runtime error: |ALARM: / { found = 1 } found' "$report" | head -n 80
  echo '```'
  echo
  echo "After the fix, add the reproducer to \`$package/tests/corpus/\` so CI's corpus replay keeps it fixed."
}

file_issue() {
  local title="$1" number
  if grep -qxF "$title" "$work/filed.txt" 2> /dev/null; then
    echo "triage: already filed this night"
    return
  fi
  echo "$title" >> "$work/filed.txt"
  number="$(gh issue list --state open --limit 1000 --json number,title \
    | jq -r --arg t "$title" '.[] | select(.title == $t) | .number' | head -n 1)"
  if [ -n "$number" ]; then
    gh issue comment "$number" --body "Seen again by the nightly fuzz campaign: ${GITHUB_SERVER_URL:-}/${GITHUB_REPOSITORY:-}/actions/runs/${GITHUB_RUN_ID:-0} on ${GITHUB_SHA:-local}, reproducer sha256 \`$(sha256sum "$input" | cut -c1-64)\`." > /dev/null
    echo "triage: seen again in #$number"
  else
    gh issue create --title "$title" --body-file "$work/$id.md" ${lane_label:+--label "$lane_label"}
  fi
}

place="$(where)"
signature="$(what)${place:+ in $place}"
title="fuzz: $name: $signature"
lane_label="$(lane)"
echo "$title" > "$work/$id.title"
body > "$work/$id.md"
echo "triage: $title"
[ "${FILE_ISSUES:-0}" != 1 ] || file_issue "$title"
