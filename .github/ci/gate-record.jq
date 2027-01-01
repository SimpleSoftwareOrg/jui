# The rows of gate-record. Every definition gives lines PIECE<TAB>ROW, the row as JSON; gate-record sorts them into files.
def out($piece): "\($piece)\t\(tojson)";
def none: if . == "" then null else . end;

# What leaves the machine is masked first: these files are public.
# No groups in these patterns: jq counts from the start of the text for each group of each match.
def secrets: "(gh[pousr]_|github_pat_|sk-|xox[abprs]-|AKIA|AIza|eyJ)[A-Za-z0-9_.\\-]{12,}|(?i:bearer|basic) [A-Za-z0-9+/=_.\\-]{12,}|(?<=:)[^/:@\\s]{6,}(?=@)"
  + "|-----BEGIN[^\\n-]*KEY-----(?:[^-]|-(?!----))*(?:-----END[^\\n-]*-----)?"
  + "|(?<![^\\n])(?=[^\\n]*[A-Z])(?=[^\\n]*[a-z])(?=[^\\n]*[0-9+/])[A-Za-z0-9+/]{60,}={0,2}(?![^\\n])"; # a line of a key whose first line stands elsewhere
def word: "(?:TOKEN|SECRET|PASSW(?:OR)?D|PASSPHRASE|API[_-]?KEY|PRIVATE[_-]?KEY|CREDENTIAL)";
def quoted: "\\\\+\"(?:(?!\\\\+\")[^\\n])*(?:\\\\+\")?|\"(?:\\\\.|[^\"\\\\\\n])*\"?|'[^'\\n]*'?"; # with its marks, also when these are escaped
def named: "(?i)(?<![A-Z0-9_])(?:[A-Z0-9_]*\(word)[A-Z0-9_]*(?:\\\\*[\"'])?\\s*[=:]\\s*|(?<!-)--[A-Z0-9-]*\(word)[A-Z0-9-]*(?:=|[ \\t]+))\\K(?:\(quoted)|\\S+)"
  + "|(?i)(?<![A-Z0-9_-])(?:(?:proxy-)?authorization|(?:set-)?cookie)(?:\\\\*[\"'])?[ \\t]*[:=][ \\t]*\\K(?:\(quoted)|[^\\n\"']+)";
def clean($cap):
  (if test("[\\x00-\\x08\\x0b-\\x1f\\x7f]") then explode | map(if (. < 32 and . != 9 and . != 10) or . == 127 then 32 else . end) | implode else . end)
  | gsub("(?![ \\n\\t])[\\p{C}\\p{Z}]"; " ") | gsub(secrets; "***") | gsub(named; "***") | gsub("[\\w.+-]+@[\\w-]+\\.[\\w.-]+"; "<mail>")
  | if length > $cap then .[:$cap * 3 / 4] + "\n... cut ...\n" + .[-($cap / 4):] else . end;

# Files come as lines PATH<TAB>LINE (gate-record: bundle), each cut at its number of bytes.
def files: reduce (inputs | capture("^(?<path>[^\t]*)\t(?<line>.*)$")) as $one ({}; .[$one.path] += [$one.line]);
def text($cap): if . == null then "" else join("\n") + "\n" | if utf8bytelength > $cap then .[:-1] else . end end;

def listed: split("\n")[] | select(test("^[^ ]+ .")) | capture("^(?<target>[^ ]+) (?<path>.*)$");
def targets($mode): listed | {target, mode: $mode, state: "success"} | out("targets");

def test_row($files; $path):
  ($path | sub("[^/]*$"; "san_report.txt")) as $san
  | try ([$files[$path][]? | select(test("\\S")) | fromjson] as $all
    | [$all[] | select(has("summary") | not)] as $rows | [$rows[] | select(.status != "pass")] as $bad
    | {total: ($rows | length), passed: (($rows | length) - ($bad | length)),
       whole: (([$all[] | select(has("summary")) | .summary.total] | last) == ($rows | length)),
       bad: [$bad[:200][] | {id: (.id | tostring | clean(200)), status: (.status | tostring | clean(40)), reason: (.reason // "" | tostring | clean(1000))}]}
      + if $bad == [] then {} else {san: ($files[$san] | text(4000) | clean(4000))} end)
    catch {unreadable: (tostring | clean(200))};
def verdict_row($files; $path; $target):
  ($path | sub("[^/]*$"; "")) as $folder | ($files[$path] | text(6000)) as $report | ($files[$folder + "stats.json"] | text(2000)) as $stats
  | ($files[$folder + "verdict"] | text(200) | [scan("\\S+")] | join(" "))
  | if . == "" then ($report[:400] | (capture("^(?:fuzz|sim): .*verdict: (?<word>.+)") | .word) // "") else . end
  | select(. != "" or ($target | test("_(fuzz|sim)$"))) | . as $word
  | {verdict: ($word | none // "no verdict file" | clean(200)), stats: (($stats | clean(2000) | fromjson? | objects) // null)}
    + if $word == "pass" then {} else {report: ($report | clean(6000))} end;
def results($mode; $found):
  files as $files | $found | split("\n")[] | select(. != "") | split("\t") as [$target, $path]
  | if $path | endswith("/results.jsonl") then {target: $target, mode: $mode} + test_row($files; $path) | out("tests")
    else {target: $target, mode: $mode} + verdict_row($files; $path; $target) | out("verdicts") end;

# The lines of Simple's fuzz.sh: TARGET, SEED, VERDICT and, when it says them, KIND and TRIES.
def fuzzed: split("\n")[] | select(. != "") | split("\t") | {target: .[0], seed: (.[1] // ""), word: (.[2] // ""), kind: (.[3] // "" | clean(40) | none // "ordinary"),
  tries: (.[4] // "" | clean(40))} | .before = ((.word | capture("^passed before \\(run (?<run>[1-9][0-9]*)\\)$") | .run | tonumber) // null);
def hex: "0123456789abcdef" as $digits | "_" + $digits[(. / 16 | floor):][:1] + $digits[(. % 16):][:1];
def folder_name: [@uri | scan("%..|.") | if test("^[A-Za-z0-9]$") then . elif length == 3 then "_" + (.[1:] | ascii_downcase) else explode[0] | hex end] | add;
def report_path($kept): "\($kept)/\(.target | folder_name)\(if .kind == "long" then "-long" else "" end)-seed-\(.seed)/report.txt";
def wants_report: .before == null and .word != "pass";
def fuzz_verdicts($kept; $verdicts): files as $files | $verdicts | fuzzed
  | {target, mode: "linux_fuzz", seed, kind, verdict: (.word | clean(200))} + if .tries == "" then {} else {tries} end
    + if .before then {passed_before: .before} else {} end + if wants_report then {report: ($files[report_path($kept)] | text(6000) | clean(6000))} else {} end
  | out("verdicts");

# One row per target, mode and category of Buck2's actions, and one of its own for each that failed.
def kind_of: {"1": "ran", "2": "ran", "8": "ran", "3": "cached", "5": "cached", "7": "cached", "9": "cached", "10": "cached"}[tostring];
def action:
  .Event as $event | ($event.data.SpanEnd.data.ActionExecution? // empty) | (.execution_kind | kind_of) as $kind | select($kind or .failed)
  | ([(.key.owner // {})[]][0] // {}) as $owner | ([.commands[]?.details][-1] // {}) as $last
  | {target: (if $owner.label then "\($owner.label.package):\($owner.label.name)" else "?" end), mode: ($owner.configuration.full_name // "" | split("#")[0] // "" | split(":")[-1] // ""),
     category: .name.category, identifier: .name.identifier, kind: ($kind // "ran"), failed: (.failed == true), us: (.wall_time_us // 0),
     at: ($event.timestamp[0] + $event.timestamp[1] / 1000000000), exit: $last.signed_exit_code, stderr: ($last.stderr // ""), error: (.error | tojson)};
def add_action($one): .failed += [$one | select(.failed)] | .sums[[$one.target, $one.mode, $one.category] | tojson] |= (
    (. // {target: $one.target, mode: $one.mode, category: $one.category, ran: 0, cached: 0, failed: 0, us: 0, insn: null, first: $one.at, last: $one.at})
    | .[$one.kind] += 1 | .us += $one.us | .failed += (if $one.failed then 1 else 0 end) | .first = ([.first, $one.at] | min) | .last = ([.last, $one.at] | max));
def actions:
  reduce (inputs | action) as $one ({}; add_action($one))
  | (.sums // {} | .[] | out("actions")),
    (.failed // [] | .[] | {target, mode, category, identifier, at, exit, stderr: (.stderr | clean(6000)), error: (.error | clean(400))} | out("failed_actions"));

def debt: reduce (inputs | objects) as $row ({counts: {}, rows: []}; .counts[[$row.rule, $row.severity] | tojson] += 1 | if $row.severity == "info" then . else .rows += [$row] end)
  | (.rows[] | out("debt")), (.counts | to_entries[] | (.key | fromjson) as [$rule, $severity] | {rule: $rule, severity: $severity, n: .value} | out("debt_counts"));
def said($file): inputs | select(. != "" and (startswith("credited\t") | not)) | {file: $file, line: clean(2000)} | out("said");
def each($n; $code): {n: $n, exit: ($code | tonumber? // null), command: null, out: clean(if $code == "0" then 1500 else 60000 end)} | out("each");

# The code around each place that a finding names: a later run can tell whether the same place changed.
def places: scan("(?<![\\w/.+-])(?:(?:[\\w.+-]+/)*[\\w.+-]+\\.(?:c|h|inc|bzl|bxl|py|sh|mjs|js|toml|S)|(?:[\\w.+-]+/)*BUCK):\\d+") | split(":") | join("\t");
def opens: capture("^(?!#|\\}|//|/\\*|\\s|static_assert|typedef\\b[^(]*;)[^;={]*?\\b(?<name>[A-Za-z_]\\w*)\\s*\\(").name;
def around($lines; $at):
  first(range($at; [$at - 600, -1] | max; -1) | . as $top | $lines[$top] | (opens | [$top, .]), (select($top < $at and startswith("}")) | [$top, null])) // [0, null]
  | . as [$top, $name] | select($name)
  | first(range($top; [$top + 900, ($lines | length)] | min) | . as $n | select($lines[$n] | startswith("}") or ($n == $top and test(";\\s*$")))) as $end | select($end >= $at)
  | {function: $name, function_from: ($top + 1), function_to: ($end + 1),
     body: ([$lines[$top:$end + 1][] | [scan("\\S+")] | join(" ") | select(. != "")] | join("\n"))};
def code_at($file; $wanted): split("\n") as $lines | $wanted | split("\n")[] | select(. != "") | tonumber as $line
  | ([([$line, 1] | max), ($lines | length)] | min - 1) as $at | ([$at - 3, 0] | max) as $from
  | {file: $file, line: $line, from: ($from + 1), near: [$lines[$from:$at + 4][] | .[:400]]} + (around($lines; $at) // {})
  | "\(del(.body) | tojson)\t\(.body // "" | @base64)";
