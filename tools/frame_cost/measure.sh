#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$root"
buck2="${BUCK2:-gate/tools/buck2}"
if [ "$(basename "$buck2")" = "b2" ]; then
  b2_flags=()
else
  b2_flags=(--config-file "${BUCK2_CONFIG:-.github/ci/local.buckconfig}")
fi
frames="${FRAMES:-20}"
reps="${REPS:-5}"
jobs="${JOBS:-$(nproc)}"
work="$(mktemp -d "${TMPDIR:-/tmp}/frame_cost.XXXXXX")"
trap 'rm -rf "$work"' EXIT

"$buck2" build "${b2_flags[@]}" --target-platforms prelude//platforms:default --show-full-output \
  toolchains//:llvm toolchains//:sysroot > "$work/toolchains.listing"
llvm="$(awk '$1 == "toolchains//:llvm" { print $2 }' "$work/toolchains.listing")"
sysroot="$(awk '$1 == "toolchains//:sysroot" { print $2 }' "$work/toolchains.listing")"
clang="$llvm/bin/clang-19"

python3 - "$root/gate/rules/c.bzl" > "$work/cflags" <<'PY'
import re
import sys

text = open(sys.argv[1]).read()


def extract(name):
    match = re.search(r'(?m)^' + re.escape(name) + r'\s*=', text)
    if not match:
        raise SystemExit('measure: missing ' + name + ' in gate/rules/c.bzl')
    index = match.end()
    start = index
    depth = 0
    in_string = None
    escaped = False
    while index < len(text):
        char = text[index]
        if in_string:
            if escaped:
                escaped = False
            elif char == '\\':
                escaped = True
            elif char == in_string:
                in_string = None
        else:
            if char in "'\"":
                in_string = char
            elif char == '#':
                end = text.find('\n', index)
                index = len(text) if end < 0 else end
                continue
            elif char in '([{':
                depth += 1
            elif char in ')]}':
                depth -= 1
            elif char == '\n' and depth == 0:
                break
        index += 1
    return text[start:index].strip()


def choose(value):
    return value.get('DEFAULT', []) if isinstance(value, dict) else value


env = {'select': choose}
for name in ['_SEALED_HEAD', '_FRAME_LIMIT', '_SEALED_TAIL', '_STRICT_FLEX', '_HARDENED_RELEASE', '_RELEASE_COMPILE']:
    env[name] = eval(extract(name), {'__builtins__': {'range': range}}, env)
for flag in env['_RELEASE_COMPILE'] + env['_SEALED_HEAD'] + env['_FRAME_LIMIT'] + env['_SEALED_TAIL']:
    print(flag)
PY
mapfile -t cflags < "$work/cflags"

python3 - "$root" "$work/gen" <<'PY'
import os
import re
import sys

root = sys.argv[1]
out = sys.argv[2]
chunk_dir = os.path.join(root, 'tools/fonts/chunks')
target = os.path.join(out, 'tools/fonts/chunks')
os.makedirs(target, exist_ok=True)
text = open(os.path.join(chunk_dir, 'BUCK')).read()
for block in re.findall(r'c_embed\((.*?)\n\)', text, re.S):
    name = re.search(r'name\s*=\s*"([^"]+)"', block).group(1)
    source = re.search(r'src\s*=\s*"([^"]+)"', block).group(1)
    symbol = re.search(r'symbol\s*=\s*"([^"]+)"', block).group(1)
    data = open(os.path.join(chunk_dir, source), 'rb').read()
    header = os.path.join(target, name + '.h')
    source_path = os.path.join(target, name + '.c')
    guard = 'EMBED_' + name.upper() + '_H'
    with open(header, 'w') as handle:
        handle.write('#ifndef ' + guard + '\n#define ' + guard + '\n#include <stddef.h>\n')
        handle.write('extern const unsigned char ' + symbol + '[];\nextern const size_t ' + symbol + '_len;\n#endif\n')
    with open(source_path, 'w') as handle:
        handle.write('#include "tools/fonts/chunks/' + name + '.h"\n#include <stddef.h>\n')
        handle.write('const unsigned char ' + symbol + '[' + str(len(data)) + '] = {\n')
        for start in range(0, len(data), 16):
            handle.write('    ' + ', '.join('0x%02x' % byte for byte in data[start:start + 16]) + ',\n')
        handle.write('};\nconst size_t ' + symbol + '_len = ' + str(len(data)) + ';\n')
PY

cat > "$work/compile_one.sh" <<'SH'
#!/usr/bin/env bash
set -euo pipefail
clang="$1"
flags_file="$2"
source_file="$3"
object_file="$4"
mapfile -t flags < "$flags_file"
exec "$clang" "${flags[@]}" -c "$source_file" -o "$object_file"
SH
chmod +x "$work/compile_one.sh"

target_cflags=(
  "--target=x86_64-unknown-linux-gnu"
  "-nostdinc"
  "-fdebug-compilation-dir=."
  "-fcoverage-compilation-dir=."
  "-resource-dir=$llvm/lib/clang/19"
  "-isystem" "$llvm/lib/clang/19/include"
  "-isystem" "$sysroot/usr/include/x86_64-linux-gnu"
  "-isystem" "$sysroot/usr/include"
  "-I$work/gen"
  "-I$root"
  "-I$root/gate"
)
link_flags=(
  "--target=x86_64-unknown-linux-gnu"
  "-resource-dir=$llvm/lib/clang/19"
  "--sysroot=$sysroot"
  "--gcc-install-dir=$sysroot/usr/lib/gcc/x86_64-linux-gnu/10"
  "-fuse-ld=lld"
  "--ld-path=$llvm/bin/ld.lld"
  "-rtlib=libgcc"
  "-unwindlib=libgcc"
)
sources=(
  core/arena/src/arena.c
  core/components/basic/src/choice.c
  core/components/basic/src/controls.c
  core/components/basic/src/field.c
  core/components/basic/src/layout.c
  core/components/basic/src/media.c
  core/components/basic/src/names.c
  core/components/basic/src/package.c
  core/components/basic/src/slider.c
  core/components/basic/src/tabs.c
  core/data/src/build.c
  core/data/src/data.c
  core/data/src/node.c
  core/data/src/number.c
  core/data/src/path.c
  core/data/src/pointer.c
  core/data/src/tree.c
  core/data/src/write.c
  core/draw/src/cpu.c
  core/draw/src/draw.c
  core/draw/src/images.c
  core/engine/src/apply.c
  core/engine/src/bar.c
  core/engine/src/build.c
  core/engine/src/capture.c
  core/engine/src/catalogs.c
  core/engine/src/collection.c
  core/engine/src/convert.c
  core/engine/src/diagnose.c
  core/engine/src/focused.c
  core/engine/src/input.c
  core/engine/src/overlay.c
  core/engine/src/packages.c
  core/engine/src/passes.c
  core/engine/src/press.c
  core/engine/src/property.c
  core/engine/src/route.c
  core/engine/src/scopes.c
  core/engine/src/scroll.c
  core/engine/src/scroll_reveal.c
  core/engine/src/select.c
  core/engine/src/shortcuts.c
  core/engine/src/tab.c
  core/engine/src/window.c
  core/eval/src/checks.c
  core/eval/src/date.c
  core/eval/src/format.c
  core/eval/src/logic.c
  core/eval/src/numbers.c
  core/eval/src/route.c
  core/eval/src/route_names.c
  core/eval/src/route_value.c
  core/eval/src/rpc.c
  core/eval/src/run.c
  core/eval/src/values.c
  core/expr/src/constant.c
  core/expr/src/eval.c
  core/expr/src/format.c
  core/expr/src/functions.c
  core/expr/src/integer.c
  core/expr/src/members.c
  core/expr/src/stringify.c
  core/frame/src/accessibility.c
  core/frame/src/action.c
  core/frame/src/checks.c
  core/frame/src/context.c
  core/frame/src/edit.c
  core/frame/src/edit_input.c
  core/frame/src/edit_keys.c
  core/frame/src/editor.c
  core/frame/src/history.c
  core/frame/src/model.c
  core/frame/src/sdk_call.c
  core/frame/src/sdk_draw.c
  core/frame/src/sdk_host.c
  core/frame/src/sdk_layout.c
  core/frame/src/sdk_lists.c
  core/frame/src/sdk_local.c
  core/frame/src/sdk_log.c
  core/frame/src/sdk_option.c
  core/frame/src/sdk_overlay.c
  core/frame/src/overlay_fit.c
  core/frame/src/sdk_reading.c
  core/frame/src/sdk_rows.c
  core/frame/src/sdk_scroll.c
  core/frame/src/sdk_shapes.c
  core/frame/src/sdk_text.c
  core/frame/src/sdk_tree.c
  core/frame/src/sdk_values.c
  core/frame/src/sdk_window.c
  core/frame/src/selection.c
  core/frame/src/shortcut.c
  core/frame/src/write.c
  core/host/src/fallback.c
  core/host/src/fonts.c
  core/host/src/motion.c
  core/host/src/text.c
  core/host/src/tokens.c
  core/log/src/log.c
  core/regex/src/regex.c
  core/regex/src/regex_class.c
  core/regex/src/regex_compile.c
  core/regex/src/regex_match.c
  core/regex/src/regex_parse.c
  core/regex/src/regex_safety.c
  core/regex/src/regex_tree.c
  core/replay/src/note.c
  core/replay/src/ring.c
  core/scroll/src/fling.c
  core/scroll/src/velocity.c
  core/tables/src/block.c
  core/tables/src/fields.c
  core/tables/src/rows.c
  core/tables/src/surface.c
  icons/src/icons.c
  icons/src/names.c
  records/src/layouts.c
  records/src/program.c
  records/src/records.c
  records/src/refusal.c
  render/images/src/images.c
  render/images/src/pixels.c
  render/images/src/shelves.c
  render/paint/src/boxes.c
  render/paint/src/looks.c
  render/paint/src/paint.c
  render/paint/src/pictures.c
  render/paint/src/scroll.c
  render/paint/src/shapes.c
  render/paint/src/words.c
  render/raster/src/raster.c
  render/shade/src/atlas.c
  render/shade/src/maths.c
  render/shade/src/shade.c
  render/shade/src/shapes.c
  render/src/arcs.c
  render/src/fills.c
  render/src/geometry.c
  render/src/layers.c
  render/src/list.c
  render/src/strokes.c
  text/atlas/src/atlas.c
  text/atlas/src/index.c
  text/atlas/src/shelves.c
  text/atlas/src/tiles.c
  text/breaks/src/breaks.c
  text/breaks/src/table.c
  text/edit/src/areas.c
  text/edit/src/clusters.c
  text/edit/src/lines.c
  text/edit/src/words.c
  text/font/src/cmap.c
  text/font/src/kerning.c
  text/font/src/outline.c
  text/font/src/tables.c
  text/glyph/src/glyph.c
  text/layout/src/draw.c
  text/layout/src/measure.c
  text/layout/src/walk.c
  text/layout/src/wrap.c
  text/msdf/src/artifacts.c
  text/msdf/src/colour.c
  text/msdf/src/correct.c
  text/msdf/src/crossings.c
  text/msdf/src/distance.c
  text/msdf/src/field.c
  text/msdf/src/maths.c
  text/msdf/src/shape.c
  theme/src/ant_metrics.c
  theme/src/ant_palettes.c
  theme/src/material_metrics.c
  theme/src/material_palettes.c
  theme/src/registry.c
  theme/src/theme.c
  tools/frame_cost/src/bench.c
  tools/frame_cost/src/bench_tree.c
  tools/frame_cost/src/main.c
  tools/scenario/fonts/fonts.c
)

build_binary() {
  local tag="$1"
  shift
  local dir="$work/$tag"
  local objdir="$dir/obj"
  mkdir -p "$objdir"
  {
    printf '%s\n' "${target_cflags[@]}"
    printf '%s\n' "${cflags[@]}"
    printf '%s\n' "$@"
  } > "$dir/compile_flags"
  : > "$dir/commands"
  local index=0
  local source_file
  for source_file in "${sources[@]}" "$work"/gen/tools/fonts/chunks/*.c; do
    local object_file
    object_file="$objdir/$(printf '%04u' "$index")_$(printf '%s' "$source_file" | tr '/.' '__').o"
    printf '%s\0%s\0' "$source_file" "$object_file" >> "$dir/commands"
    index=$((index + 1))
  done
  if ! xargs -0 -n 2 -P "$jobs" bash "$work/compile_one.sh" "$clang" "$dir/compile_flags" < "$dir/commands"; then
    echo "measure.sh: compilation failed" >&2
    exit 1
  fi
  "$clang" "${link_flags[@]}" -o "$dir/frame_cost" "$objdir"/*.o
  printf '%s\n' "$objdir"
}

static_bytes() {
  local objdir="$1"
  "$llvm/bin/llvm-nm" -P -S -t d --defined-only "$objdir"/*_core_frame_src_*.o "$objdir"/*_core_engine_src_*.o |
    awk 'NF == 4 && $2 ~ /^[DdBbSsGgVv]$/ { sum += $4 } END { print sum + 0 }'
}

field() {
  tr '\t' '\n' <<< "$1" | awk -F= -v key="$2" '$1 == key { print $2; exit }'
}

if [ "${1:-}" = "--check" ]; then
  source "$root/tools/frame_cost/check.sh"
fi

configs=(
  "512:512:1024:512:65536:1024:131072"
  "2048:2048:4096:2048:262144:2048:131072"
  "8192:8192:16384:8192:1048576:8192:131072"
)
echo "arch=$(uname -m) cores=$(nproc) reps=$reps frames=$frames"
results="$work/results.tsv"
: > "$results"
for entry in "${configs[@]}"; do
  IFS=: read -r nodes node_cap draw_cap target_cap text_bytes row_cap arena_cap <<< "$entry"
  caps=(-DJUI_FRAME_COST=1 "-DJUI_FRAME_NODE_CAP=$node_cap" "-DJUI_DRAW_CAP=$draw_cap"
        "-DJUI_TARGET_CAP=$target_cap" "-DJUI_FRAME_TEXT_BYTES=$text_bytes"
        "-DJUI_ROW_CAP=$row_cap" "-DJUI_ROW_ARENA_CAPACITY=$arena_cap")
  objdir="$(build_binary "size$nodes" "${caps[@]}")"
  bin="$work/size$nodes/frame_cost"
  sbytes="$(static_bytes "$objdir")"
  for rep in $(seq 1 "$reps"); do
    line="$("$bin" "$nodes" "$frames" | tr '\n' '\t')"
    refused="$(field "$line" refused)"
    overflows="$(field "$line" overflows)"
    coordinates="$(field "$line" coordinates)"
    clock_failures="$(field "$line" clock_failures)"
    if [ "$refused" != "0" ] || [ "$overflows" != "0" ] || [ "$coordinates" != "0" ] || [ "$clock_failures" != "0" ]; then
      echo "frame_cost: aborting nodes=$nodes rep=$rep refused=$refused overflows=$overflows coordinates=$coordinates clock_failures=$clock_failures" >&2
      exit 1
    fi
    sizeof_engine="$(field "$line" sizeof_engine)"
    engine_frame_ram="$((sizeof_engine + sbytes))"
    printf "rep=%s\tstatic_bytes=%s\tengine_frame_ram=%s\t%s\n" "$rep" "$sbytes" "$engine_frame_ram" "$line" >> "$results"
    printf "rep=%s\tstatic_bytes=%s\tengine_frame_ram=%s\t%s\n" "$rep" "$sbytes" "$engine_frame_ram" "$line"
  done
done

python3 - "$results" <<'PY'
import math
import sys

rows = {}
with open(sys.argv[1]) as handle:
    for line in handle:
        fields = {}
        for part in line.strip().split('\t'):
            if '=' in part:
                key, value = part.split('=', 1)
                fields[key] = int(value)
        rows.setdefault(fields['nodes'], []).append(fields)

sizes = sorted(rows)
metrics = [
    ('build_ns', 'build'),
    ('constrain_ns', 'constrain'),
    ('measure_ns', 'measure'),
    ('paint_ns', 'paint'),
    ('tab_ns', 'tab order'),
    ('hit_ns', 'hit test'),
    ('frame_ns', 'frame_now'),
    ('raster_ns', 'cpu raster'),
    ('total_ns', 'total frame'),
]
med = {}
spread = {}
print('\nsummary:')
for size in sizes:
    runs = rows[size]
    first = runs[0]
    print('size=%d nodes=%d draws=%d targets=%d text_used=%d refused=%d overflows=%d coordinates=%d clock_failures=%d rebuilds_med=%d rebuilds_max=%d tab_calls=%d-%d hit_calls=%d-%d engine_frame_ram=%d sizeof_engine=%d sizeof_frame=%d static_bytes=%d' % (
        size, first['nodes'], first['draws'], first['targets'], first['text_used'], max(r['refused'] for r in runs),
        max(r['overflows'] for r in runs), max(r['coordinates'] for r in runs), max(r['clock_failures'] for r in runs),
        max(r['rebuilds_med'] for r in runs), max(r['rebuilds_max'] for r in runs),
        min(r['tab_calls_min'] for r in runs), max(r['tab_calls_max'] for r in runs),
        min(r['hit_calls_min'] for r in runs), max(r['hit_calls_max'] for r in runs),
        first['engine_frame_ram'], first['sizeof_engine'], first['sizeof_frame'], first['static_bytes']))
    med[size] = {}
    spread[size] = {}
    for key, label in metrics:
        values = sorted(r[key] for r in runs)
        minimum, maximum = values[0], values[-1]
        middle = values[len(values) // 2]
        med[size][key] = middle
        spread[size][key] = (minimum, maximum)
        pct = (maximum - minimum) / middle * 100.0 if middle else 0.0
        print('  %s: min=%.1fus med=%.1fus max=%.1fus spread=%.1f%%' % (
            label, minimum / 1000.0, middle / 1000.0, maximum / 1000.0, pct))

if len(sizes) == 3:
    first, second, third = sizes
    steps = [(first, second), (second, third)]
    print('\nstep growth (exponent, min-max from sample spreads):')
    for key, label in metrics:
        growth = []
        for earlier, later in steps:
            ratio = math.log(later / earlier)
            low = math.log(spread[later][key][0] / spread[earlier][key][1]) / ratio
            high = math.log(spread[later][key][1] / spread[earlier][key][0]) / ratio
            middle = math.log(med[later][key] / med[earlier][key]) / ratio
            growth.append((low, high, middle))
        superlinear = any(entry[0] > 1.15 for entry in growth)
        linear = all(entry[1] <= 1.15 for entry in growth)
        verdict = 'superlinear' if superlinear else ('linear' if linear else 'not determined by this data')
        print('  %s: %d->%d=%.2f-%.2f med=%.2f | %d->%d=%.2f-%.2f med=%.2f | %s' % (
            label, first, second, growth[0][0], growth[0][1], growth[0][2],
            second, third, growth[1][0], growth[1][1], growth[1][2], verdict))
PY
