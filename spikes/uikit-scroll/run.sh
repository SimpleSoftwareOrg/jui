#!/usr/bin/env bash
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
bundle=org.example.scrollmeasure
work=${WORK:?a folder for the build and the results}
out=$work/out

say() { printf '== %s\n' "$*"; }

newest_ios() {
  xcrun simctl list runtimes -j | jq -r '[.runtimes[] | select(.isAvailable and (.name | startswith("iOS "))) | .version]
    | sort_by(split(".") | map(tonumber)) | last // empty'
}

choose_xcode() {
  local app version found
  for app in $(ls -d /Applications/Xcode_*.app | grep -E 'Xcode_[0-9]+\.[0-9]+\.app$' | sort -rV); do
    export DEVELOPER_DIR=$app/Contents/Developer
    version=$(basename "$app" .app)
    version=${version#Xcode_}
    found=$(newest_ios || true)
    say "Xcode $version sees iOS ${found:-nothing}"
    case "$found" in "$version"*) return 0 ;; esac
  done
  unset DEVELOPER_DIR
  say "no Xcode with a runtime of its own version, taking the default one"
}

choose_phone() {
  xcrun simctl list -j | jq -r --arg version "$1" '[.runtimes[] | select(.isAvailable and .version == $version and (.name | startswith("iOS "))) | .identifier] as $ids
    | [.devices | to_entries[] | select(.key as $key | $ids | index($key)) | .value[] | select(.isAvailable and (.name | startswith("iPhone")))]
    | (map(select(.name | test("Pro Max"))) + .) | first | select(. != null) | "\(.udid) \(.name)"'
}

build() {
  local app=$work/ScrollMeasure.app
  mkdir -p "$app"
  cp "$here/Info.plist" "$app/Info.plist"
  plutil -lint "$app/Info.plist"
  xcrun -sdk iphonesimulator clang -target "$(uname -m)-apple-ios17.0-simulator" -std=gnu17 -fobjc-arc -O1 -g -Wall \
    -Wno-deprecated-declarations -framework Foundation -framework QuartzCore -framework CoreGraphics -framework UIKit -framework WebKit \
    "$here/main.m" "$here/plans.m" "$here/recorder.m" "$here/touch.m" -o "$app/ScrollMeasure"
  codesign --force --sign - --timestamp=none "$app"
}

play() {
  local part=$1 version phone udid
  mkdir -p "$out"
  choose_xcode
  xcodebuild -version
  version=$(newest_ios)
  phone=$(choose_phone "$version")
  udid=${phone%% *}
  [ -n "$udid" ] || { say "no iPhone for iOS $version"; exit 1; }
  printf '%s\n' "$udid" > "$work/udid"
  say "iOS $version, ${phone#* }"
  xcrun simctl boot "$udid" || true
  say "building while the phone starts"
  build
  xcrun simctl bootstatus "$udid" -b | tail -3
  sleep 20
  xcrun simctl install "$udid" "$work/ScrollMeasure.app"
  say "playing $part"
  xcrun simctl launch --console --terminate-running-process "$udid" "$bundle" --part "$part" --seconds 560 2>&1 | tee "$out/$part.log" || true
  collect "$part"
  tail -1 "$out/$part.jsonl" | grep -q '"done":true' || { say "$part is not complete"; explain "$udid"; exit 1; }
}

collect() {
  local part=$1 udid data
  [ -s "$work/udid" ] || return 0
  udid=$(cat "$work/udid")
  data=$(xcrun simctl get_app_container "$udid" "$bundle" data) || return 0
  cp "$data/Documents/$part.jsonl" "$out/" || say "the app wrote no file"
  ls -l "$out"
}

explain() {
  local report
  xcrun simctl io "$1" screenshot "$out/screen.png" || true
  sleep 5
  for report in "$HOME"/Library/Logs/DiagnosticReports/ScrollMeasure*.ips; do
    [ -f "$report" ] || continue
    say "crash report"
    tail -n +2 "$report" | jq -c '{exception, termination, asi, frames: [.threads[] | select(.triggered) | .frames[:20][] | .symbol]}' || true
  done
}

case "${1:-}" in
  play) play "$2" ;;
  collect) collect "$2" ;;
  *) say "usage: run.sh play|collect release|series|reset|edge|web|pause|open"; exit 2 ;;
esac
