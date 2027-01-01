#!/usr/bin/env bash
# .github/factory/live.sh SCENARIO.jsonl...: the scenarios in a real Chrome, by mouse and by touch side by side, with the page and the player of the
# hosted jobs `web live` (platform/web/tests/run.sh, scenario_live.mjs); run.sh says which of the two plays a page. Not here: WebGL2 and WebKit.
# In the order of the names, and none is begun later than LIVE_WITHIN seconds (240) after the page is built; the last one has two minutes more.
# A line `FAIL FILE:LINE: by mouse and touch: what differed` for each place, eight at most, and one that names the other red files. A line NOT PLAYED
# for what had no time, or when Chrome did not start. All that the players said stays in buck-out/factory-live until the next run.
# Exit 0: each was played and none failed; 1: one failed, or the page does not build, or a player broke off; 3: none failed, but not all were played.
set -uo pipefail
cd "$(dirname "$0")/../.." || exit 1
[ "$#" -gt 0 ] || { echo "usage: .github/factory/live.sh SCENARIO.jsonl..." >&2; exit 1; }
unset LIVE_ALL LIVE_SHARD LIVE_RETRY LIVE_RENDER_MAIN LIVE_LAG LIVE_TOUCH LIVE_CLOCK LIVE_LATE JUI_WEBGL JUI_WEBKIT # the words of other passes
root="$PWD" place="$PWD/buck-out/factory-live" run=platform/web/tests/run.sh passes=(mouse touch)
shown() { echo "${1//[[:cntrl:]]/?}"; } # a file's name in one line
files=()
for file; do
  file="${file#"$root/"}"
  [ -f "$file" ] && [[ "$file" == scenarios/*.jsonl ]] || { echo "live.sh: $(shown "$file") is no file scenarios/*.jsonl" >&2; exit 1; }
  files+=("$file")
done
if ! command -v "${CHROME:-google-chrome}" > /dev/null; then
  echo "NOT PLAYED, there is no Chrome here (CHROME): $(shown "${files[*]}")"
  exit 3
fi
mkdir -p buck-out && exec 8> buck-out/factory-live.lock && flock -n 8 || { echo "FAIL another live.sh runs in this tree, or buck-out/ cannot be written"; exit 1; } # nothing that goes on after this script may hold it: 8>&-
rm -rf "${place:?}" && mkdir -p "$place/tmp" || { echo "FAIL $place cannot be written"; exit 1; }
JUI_WEB_LIST=1 LIVE_PART=live "$run" > "$place/list" 2> "$place/list.log" 8>&- && listed="$(grep -F scenario_live.mjs "$place/list")" || { echo "FAIL $run does not say which scenarios it plays: $(tail -n 1 "$place/list.log" | cut -c 1-200)"; exit 1; }
kept="$root/gate/toolchains/prefetched/jui-tools"
if [ -z "${JUI_TOOLS_CACHE:-}${ESBUILD:-}" ] && compgen -G "$kept/esbuild-*" > /dev/null; then export JUI_TOOLS_CACHE="$kept"; fi
if ! JUI_WEB_CACHE="$place" JUI_WEB_MINIFY=1 JUI_WEB_STAGE_ONLY="$place/paths" "$run" > "$place/build.log" 2>&1 8>&-; then
  echo "FAIL the page for the browser does not build, see buck-out/factory-live/build.log"
  { grep -aE 'error:|Action failed: ' "$place/build.log" || tail -n 5 "$place/build.log"; } | head -n 5 | cut -c 1-200
  exit 1
fi
{ read -r ring_check && read -r runner; } < "$place/paths" && cp "$ring_check" "$place/ring_check" && cp "$runner" "$place/runner" || { echo "FAIL $run names no runner"; exit 1; }
icd="${LVP_ICD:-/usr/share/vulkan/icd.d/lvp_icd.json}"
[ -f "$icd" ] || icd=""
export TMPDIR="$place/tmp" RING_CHECK="$place/ring_check" LIVE_CORE=recording
end_players() { # each player is in a group of its own, which a signal to this script's group does not reach; `timeout` hands it on to Chrome
  trap - TERM INT HUP
  for pass in "${passes[@]}"; do [ ! -s "$place/$pass/player" ] || kill -TERM "$(< "$place/$pass/player")" 2> /dev/null; done
  exit 1
}
trap end_players TERM INT HUP
end=$((SECONDS + ${LIVE_WITHIN:-240}))
for pass in "${passes[@]}"; do # each with a page of its own, for a player keeps what it writes there under the scenario's name
  touch=""
  if [ "$pass" = touch ]; then touch=1 lines="$(grep -F LIVE_TOUCH=1 <<< "$listed")"; else lines="$(grep -vF LIVE_TOUCH=1 <<< "$listed")"; fi
  mkdir -p "$place/$pass/queue" && cp -r "$place/stage" "$place/$pass/" && : > "$place/$pass/files" || { echo "FAIL $place cannot be written"; exit 1; }
  mine=()
  for file in "${files[@]}"; do [[ " ${lines//$'\n'/ } " != *" $root/$file "* ]] || mine+=("$root/$file"); done
  [ "${#mine[@]}" -gt 0 ] || continue
  printf '%s\0' "${mine[@]#"$root/"}" > "$place/$pass/files" || { echo "FAIL $place cannot be written"; exit 1; }
  (
    LIVE_QUEUE="$place/$pass/queue" LIVE_TOUCH="$touch" timeout -k 10 "$((end - SECONDS + 120))" node --experimental-websocket platform/web/tests/scenario_live.mjs \
      "$root" "$place/$pass/stage" "$place/$pass/chrome" "$icd" "$place/runner" "${mine[@]}" < /dev/null > "$place/$pass/log" 2>&1 &
    echo "$!" > "$place/$pass/player"
    wait "$!"
    echo "$?" > "$place/$pass/code"
  ) 8>&- &
done
while [ -n "$(jobs -rp)" ]; do # a player begins what nobody took from its queue: when the time is over, all of it is taken
  [ "$SECONDS" -lt "$end" ] || for pass in "${passes[@]}"; do seq -f "$place/$pass/queue/%.0f" 0 "${#files[@]}" | xargs -d '\n' mkdir 2> /dev/null; done
  sleep 1
done
wait
rm -rf "${place:?}"/{mouse,touch}/{stage,chrome,queue} 2> /dev/null
printf '%s\0' "${files[@]}" > "$place/files" || { echo "FAIL $place cannot be written"; exit 1; }
node --input-type=module - "$place" "${passes[@]}" <<'JS'
import { existsSync, readFileSync } from 'node:fs';

const [place, ...passes] = process.argv.slice(2);
const most = 8;
const read = (name) => (existsSync(`${place}/${name}`) ? readFileSync(`${place}/${name}`, 'utf8') : '');
const names = (name) => read(name).split('\0').slice(0, -1);
const shown = (text, length = 240) => {
  const line = text.replace(/[\x00-\x1f\x7f]/g, '?');
  return line.length > length ? `${line.slice(0, length)}...` : line;
};
const parsed = (text) => { try { return JSON.parse(text); } catch { return undefined; } };
const actions = (list) => list.map(({ name, context }) => `${name} ${JSON.stringify(context ?? {})}`).join(', ') || 'none';

// The two lists of actions without what each action has besides its name and its context, and a digest as what it stands for.
function inShort(text) {
  if (/^digest [0-9a-f]+, native [0-9a-f]+$/.test(text)) return 'another picture than the native one';
  const lists = text.startsWith('actions ') ? text.slice(8) : '';
  for (let at = lists.indexOf(', expected '); at >= 0; at = lists.indexOf(', expected ', at + 1)) {
    const [came, wanted] = [parsed(lists.slice(0, at)), parsed(lists.slice(at + 11))];
    if (came && wanted) return `the browser sent ${came.length === 1 ? 'the action' : `${came.length} actions`} ${actions(came)}; expected ${actions(wanted)}`;
  }
  return text;
}

const found = new Map(); // by file, then by line: what was said there, and in which passes
function tell(file, line, pass, text) {
  const places = found.get(file) ?? found.set(file, new Map()).get(file);
  const said = places.get(line) ?? places.set(line, new Map()).get(line);
  said.set(text, (said.get(text) ?? new Set()).add(pass));
}

const missed = [];
for (const pass of passes) {
  const files = names(`${pass}/files`);
  if (!files.length) continue;
  const log = read(`${pass}/log`).split('\n');
  const code = Number(read(`${pass}/code`) || 1);
  let [file, open, played, reds] = ['', null, 0, 0];
  const close = () => { if (open) tell(file, 0, pass, open); open = null; };
  for (const line of log) {
    const time = /^time: (.*) [0-9.]+ s$/.exec(line);
    const detail = /^  scenario .*?, mode [^:]*: (?:line ([0-9]+): )?(.*)$/.exec(line);
    if (time) {
      close();
      [file, played] = [`scenarios/${time[1]}.jsonl`, played + 1];
    } else if (line.startsWith('FAIL live scenario ')) {
      close();
      [open, reds] = [line.slice(5), reds + 1];
    } else if (line.startsWith('FAIL ')) {
      tell('the player', 0, pass, line.slice(5));
      reds += 1;
    } else if (open !== null && detail) {
      tell(file, Number(detail[1] ?? 0), pass, inShort(detail[2]));
      open = '';
    } else if (/^[a-z]/.test(line)) close();
  }
  close();
  const left = files.slice(played);
  const start = log.find((line) => /^Error: (chrome did not start \(twice\)|spawn .* (ENOENT|EACCES))/.test(line));
  const cut = code === 124 || code === 137;
  const broke = code !== 0 && !cut && !start && !reds;
  if (broke) tell('the player', 0, pass, `broke off with exit ${code}: ${log.find((line) => /^[A-Za-z]*Error\b/.test(line)) ?? log.filter(Boolean).at(-1) ?? ''}`);
  if (left.length) missed.push([start ? `Chrome did not start: ${start.trim()}` : cut ? 'no time left, or no end' : broke ? 'the player broke off' : 'no time left', pass, left]);
}

const told = [...found].flatMap(([file, places]) => [...places].sort(([one], [other]) => (one || Infinity) - (other || Infinity))
  .map(([line, said], rank) => ({ file, line, said, rank })));
// the first place of every red file comes before the second one of any
const chosen = new Set([...told].sort((one, other) => one.rank - other.rank).slice(0, most));
for (const each of told) {
  if (!chosen.has(each)) continue;
  const by = [...new Set([...each.said.values()].flatMap((some) => [...some]))].join(' and ');
  console.log(`FAIL ${shown(`${each.file}${each.line ? `:${each.line}` : ''}: by ${by}: ${[...each.said.keys()].join('; ')}`)}`);
}
const unnamed = [...found.keys()].filter((file) => ![...chosen].some((each) => each.file === file));
if (told.length > chosen.size) console.log(`FAIL and ${told.length - chosen.size} more places${unnamed.length ? `, also in ${shown(unnamed.join(' '), 600)}` : ''}`);
const anywhere = new Set(passes.flatMap((pass) => names(`${pass}/files`)));
const nowhere = names('files').filter((file) => !anywhere.has(file));
if (nowhere.length) missed.push(['run.sh gives them to no pass', '', nowhere]);
for (const [why, pass, left] of missed) console.log(`NOT PLAYED${pass && ` by ${pass}`}, ${shown(why)}: ${shown(left.join(' '), 2000)}`);
const short = new Set(missed.flatMap(([, , left]) => left)).size;
console.log(`live: ${names('files').length} scenarios in Chrome by ${passes.join(' and ')}, ${found.size} red, ${short} not played in every pass`);
process.exit(found.size ? 1 : short ? 3 : 0);
JS
