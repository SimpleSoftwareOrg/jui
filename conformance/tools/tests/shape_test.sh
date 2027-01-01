#!/usr/bin/env bash
# conformance/tools/tests/shape_test.sh: a case of a suite whose field has the wrong kind stops the generator with the name of the case and the place, and
# the same case as it should be goes through (conformance/tools/shape.jq). tools/catalog/tests/gen_test.sh runs it.
set -euo pipefail
export LC_ALL=C.UTF-8
tools="$(cd "$(dirname "$0")/.." && pwd)"
root="$(cd "$tools/../.." && pwd)"
looks=0 failures=0
said() { # said CASE: what the generator says of it
  jq -rn -L "$root/tools/catalog" -L "$tools" --argjson case "$1" 'include "emit"; include "shape";
    $case | try (check_shape | "fits") catch (., ({suite: "made_up", case: $case} | try (build_case({}) | "built") catch .))'
}
look() { # look WANTED CASE
  looks=$((looks + 1))
  local got
  got="$(said "$2" 2>&1)" || true
  [ "$got" = "$1" ] || { failures=$((failures + 1)); printf 'shape_test: %s\n  says    %s\n  wanted  %s\n' "$2" "$got" "$1" >&2; }
}
wrong() { look "$1"$'\n'"the case made: $1" "$2"; } # wrong WORDS CASE

look fits '{"name": "made", "action": "validate", "catalogPaths": ["a.json"], "steps": [{"messages": [1], "expectError": "no"}]}'
wrong 'catalogPaths is a text, not a list' '{"name": "made", "action": "validate", "catalogPaths": "a.json", "steps": []}'
look fits '{"name": "made", "action": "process_messages", "steps": [{"messages": [{"createSurface": "wrong on purpose"}], "expect": {"surfaces": {"s": {"exists": false}}}}]}'
wrong 'steps is a text, not a list' '{"name": "made", "action": "process_messages", "steps": "x"}'
wrong 'steps is a text, not a list' '{"name": "made", "action": "data_model", "steps": "x"}'
wrong 'steps.0.expect.surfaces.s.exists is a text, not a flag' '{"name": "made", "action": "process_messages", "steps": [{"expect": {"surfaces": {"s": {"exists": "no"}}}}]}'
wrong 'messages has no messages' '{"name": "made", "action": "process_messages", "messages": {}}'
look fits '{"name": "made", "action": "handle_rpc", "args": {"outboundCall": {"callFunction": {"@call": "f"}}}, "expect": null}'
wrong 'expect is a number, not an object' '{"name": "made", "action": "handle_rpc", "expect": 1}'
wrong 'args is a list, not an object; catalogs.0 is a flag, not an object' '{"name": "made", "action": "handle_rpc", "args": [], "catalogs": [true]}'
look fits '{"name": "made", "action": "data_model", "initial": 1, "steps": [{"op": "get", "path": "/a", "expect": [1]}], "watch": null}'

[ "$failures" = 0 ] || exit 1
echo "shape_test: $looks passed"
