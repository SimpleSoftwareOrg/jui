#!/usr/bin/env bash
# tools/buck_checks/check.sh [--json FILE] [ROOT]: checks headers and build script globs from one Buck2 targets answer.
set -euo pipefail
export LC_ALL=C

json_file=""
root=""
while [ "$#" -gt 0 ]; do
  case "$1" in
    --json) [ "$#" -ge 2 ] || { echo "buck_checks: --json needs a file" >&2; exit 1; }; json_file="$2"; shift 2 ;;
    --json=*) json_file="${1#--json=}"; shift ;;
    -*) echo "buck_checks: unknown option: $1" >&2; exit 1 ;;
    *) [ -z "$root" ] || { echo "buck_checks: unexpected argument: $1" >&2; exit 1; }; root="$1"; shift ;;
  esac
done

if [ -z "$root" ]; then root="$(cd "$(dirname "$0")/../.." && pwd)"
else [ -d "$root" ] || { echo "buck_checks: root directory not found: $root" >&2; exit 1; }; root="$(cd "$root" && pwd)"; fi

if [ -n "$json_file" ]; then
  [ -f "$json_file" ] || { echo "buck_checks: json file not found: $json_file" >&2; exit 1; }
  answer="$(< "$json_file")"
else
  buck2="${BUCK2:-gate/tools/buck2}"
  config="${BUCK2_CONFIG:-.github/ci/local.buckconfig}"
  answer="$(cd "$root" && "$buck2" targets --config-file "$config" //... --json --output-attribute '^(name|srcs|headers|buck.type|buck.package)$')" || {
    echo "buck_checks: buck2 targets failed" >&2; exit 1;
  }
fi

if [ -z "$answer" ]; then echo "buck_checks: empty or targetless buck2 answer" >&2; exit 1; fi

jq_lib='
def norm:
  if . == "" then "." elif test("\\\\|//|(^|/)\\.\\.?(/|$)") then
    gsub("\\\\"; "/") | split("/")
    | reduce .[] as $part ([]; if $part == "" or $part == "." then . elif $part == ".." then (if length > 0 and .[-1] != ".." then .[0:-1] else . + [$part] end) else . + [$part] end)
    | if length == 0 then "." else join("/") end
  else . end;
def strip_cell: sub("^(jui)?//"; "");
def resolve($pkg): if test("^[a-z_]+//") and (startswith("jui//") | not) then . elif contains("//") then (strip_cell | norm) elif $pkg == "" then norm else ($pkg + "/" + . | norm) end;
def owner($pkgs):
  (split("/") | .[0:-1]) as $dirs
  | (reduce range($dirs | length; 0; -1) as $len (null; if . != null then . else ($dirs[0:$len] | join("/")) as $cand | if $pkgs[$cand] then $cand else null end end))
  // (if $pkgs["."] then "." elif ($dirs | length) > 0 then ($dirs | join("/")) else "." end);
'

disk_headers="$(cd "$root" && find . \( -path ./.git -o -path ./.buckd -o -path ./.buck2-client -o -path ./buck-out -o -path ./cache -o -path ./gate -o -path ./prototypes -o -path ./spikes -o -name .git -o -name __pycache__ \) -prune -o -type f -name '*.h' -print | sed 's|^\./||' | sort)"
list_rows=""
for list_name in parts.txt engine.txt new.txt; do
  [ -f "$root/tools/headers_named/$list_name" ] || continue
  list_rows+="$(sed "s/^/${list_name}"$'\t'"/" "$root/tools/headers_named/$list_name")"$'\n'
done

scripts_json='[]'
disk_c=""
missing_text=""
for script in platform/linux/build.sh platform/linux/vulkan/build.sh platform/android/vulkan/host.sh; do
  [ -f "$root/$script" ] || { missing_text+="$script: missing"$'\n'; continue; }
  parsed="$(jq -c -n --arg script "$script" --rawfile text "$root/$script" "$jq_lib"'
    ($script | split("/") | .[0:-1] | join("/")) as $here | {root: "", here: $here, vulkan: "platform/linux/vulkan"} as $bases
    | ([$text | scan("\"\\$(root|here|vulkan)/([A-Za-z0-9_/]+)/\"\\*\\.c") | (if $bases[.[0]] == "" then .[1] else $bases[.[0]] + "/" + .[1] end | norm)]
       + [$text | scan("(?m)^libraries=\\(([^)]*)\\)") | .[0] | scan("\\S+") | (. + "/src" | norm)])
      | (reduce .[] as $item ([]; if index($item) == null then . + [$item] else . end)) as $folders
    | {script: $script, folders: $folders, excepted: ([$text | scan("(?m)^# not in the target:[ \t]+(\\S+)") | .[0] | norm] | unique)}')"
  scripts_json="$(jq -c --argjson entry "$parsed" '. + [$entry]' <<< "$scripts_json")"
  while IFS= read -r folder; do
    for src_path in "$root/$folder/"*.c; do if [ -f "$src_path" ]; then disk_c+="$folder"$'\t'"$folder/${src_path##*/}"$'\n'; fi; done
  done < <(jq -r '.folders[]' <<< "$parsed")
done
report="$(jq -r -s --arg disk "$disk_headers" --arg lists "$list_rows" --argjson scripts "$scripts_json" --arg disk_c "$disk_c" --arg missing "$missing_text" "$jq_lib"'
  if (length == 1 and (.[0] | type == "array" and length > 0 and all(.[]; type == "object" and has("name") and has("buck.type") and ((.["buck.package"]? // "") | startswith("jui//"))))) | not
  then error("buck_checks: not one whole answer of buck2 about this repository") else .[0] end
  | . as $targets | ($disk | split("\n") | map(select(length > 0)) | unique) as $all_headers
  | (reduce ($targets[] | (.["buck.package"] | strip_cell | norm)) as $pkg ({}; .[$pkg] = true)) as $pkgs
  | (reduce ($targets[] | (.["buck.package"] | strip_cell | norm) as $pkg | (.headers? // []) | .. | strings | select(endswith(".h")) | resolve($pkg)) as $hdr ({}; .[$hdr] = true)) as $named
  | [$all_headers[] | select($named[.] | not)] as $unnamed | (reduce $unnamed[] as $hdr ({}; .[$hdr] = true)) as $unnamed_set
  | (reduce ($lists | split("\n") | map(select(length > 0))[]) as $row ({listed: {}, dups: []};
      ($row | split("\t")) as $parts | ($parts[0]) as $fname | ($parts[1:] | join("\t") | sub("^[[:space:]]+"; "") | sub("[[:space:]]+$"; "")) as $entry
      | if ($entry == "" or ($entry | startswith("#"))) then . else ($entry | norm) as $normed
        | if .listed[$normed] != null then .dups += [{entry: $normed, first: .listed[$normed], second: $fname}] else .listed[$normed] = $fname end end)) as $list_state
  | [$unnamed[] | select($list_state.listed[.] == null)] as $unlisted
  | [$list_state.listed | keys[] | select($unnamed_set[.] | not)] as $repaired
  | ([$list_state.dups[] | "duplicate: \(.entry) (\(.first), \(.second))"] + [$unlisted[] | "unlisted: \(.)"] + [$repaired[] | "repaired: \(.) (\($list_state.listed[.]))"]) as $hdr_problems
  | (reduce ($disk_c | split("\n") | map(select(length > 0))[]) as $row ({}; ($row | split("\t")) as $kv | .[$kv[0]] = ((.[$kv[0]] // []) + [$kv[1]]))) as $files_by_folder
  | (reduce ($targets[] | select((.["buck.type"]? // "") | test("(^|:)c(xx)?_(library|binary)$"))) as $tgt ({};
      ($tgt["buck.package"] | strip_cell | norm) as $pkg | .[$pkg] = ((.[$pkg] // []) + [{name: $tgt.name, srcs: [($tgt.srcs? // []) | .. | strings | resolve($pkg)]}]))) as $rules_by_pkg
  | (($missing | split("\n") | map(select(length > 0))) + [
      $scripts[] | .script as $script | (reduce .excepted[] as $exc ({}; .[$exc] = true)) as $exc_set
      | if (.folders | length) == 0 then "\($script): no folder found that it compiles by *.c; this check reads it in another form"
        else .folders[] | . as $folder | ($folder | split("/")) as $parts
        | (if ($parts[-1] == "src" or $parts[-1] == "open") then ($parts[0:-1] | join("/")) else $folder end) as $pkg
        | ($pkg | split("/") | last) as $pkg_name | ($rules_by_pkg[$pkg] // []) as $rules
        | if ($rules | any(.name == $pkg_name) | not) then empty
          else (reduce ($rules[] | select(.name == $pkg_name) | .srcs[]) as $src ({}; .[$src] = true)) as $own
          | (reduce ($rules[] | select(.name == $pkg_name or (.srcs | all($own[.] | not))) | .srcs[] | select(endswith(".c"))) as $src ({}; .[$src] = true)) as $listed
          | (($files_by_folder[$folder] // []) | unique[]) | select(($listed[.] | not) and ($exc_set[.] | not))
          | "\($script) compiles \(.), which no target of //\($pkg) builds beside //\($pkg):\($pkg_name): list it there, or name it in the script (\"# not in the target: \(.)\") and leave it out" end end
    ]) as $glob_problems
  | ($unnamed[] | "\(.)\t\(owner($pkgs))"), ($hdr_problems[]),
    (if ($hdr_problems | length) > 0 then "headers_named: fail (\($unlisted | length) unlisted, \($repaired | length) repaired, \($list_state.dups | length) duplicate, \($unnamed | length) unnamed of \($all_headers | length) headers)"
     else "headers_named: ok (\($unnamed | length) known gaps, \($all_headers | length) headers checked)" end),
    (if ($glob_problems | length) > 0 then ($glob_problems[]) else "build_globs: ok" end),
    (if (($hdr_problems | length) + ($glob_problems | length)) > 0 then "1" else "0" end)
' <<< "$answer")" || { echo "buck_checks: not one whole answer of buck2 about this repository" >&2; exit 1; }
printf '%s\n' "${report%$'\n'*}"
exit "${report##*$'\n'}"
