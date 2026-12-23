#!/usr/bin/env bash
# platform/linux/budget.sh JUI_LINUX OUT.json: the budget numbers of jui-linux (build.sh), which Buck2 does not build, as two fragments
# for tools/budget/record.sh, one per side of J19 as on Android: target jui_linux is the render side (the window, the driver around the
# render core, the core, render and text), target jui_linux_protocol the protocol side (platform/linux/client with the transport's
# buffers, the protocol, its catalogs, the app's package list). Owned RAM is the data and bss symbols of the binary (nm types D d B b S s G
# g V v; it links libc and the system libraries dynamically, so every one of them is JUI's); the link map JUI_LINUX.map that build.sh
# writes names the object, so the library, each symbol comes from. On the Vulkan path glyph tiles go to the GPU atlas and no CPU atlas is
# touched: jui_linux owned_ram_bytes is the render side without the CPU rasteriser's atlas (cpu_texels in app/src/present.c, 1 MiB),
# cpu_fallback_owned_ram_bytes the render side with it. file_bytes: the binary. Prints both sides' largest pools. NM names the nm
# (default nm). Exit 0: the fragments are written.
set -euo pipefail
binary="${1:?usage: platform/linux/budget.sh JUI_LINUX OUT.json}"
out="${2:?usage: platform/linux/budget.sh JUI_LINUX OUT.json}"
map="$binary.map"
[ -f "$map" ] || { echo "budget: no link map $map (platform/linux/build.sh writes it)" >&2; exit 1; }
profile="${JUI_PROFILE:-default}"
case "$profile" in
  default) target="jui_linux"; protocol_target="jui_linux_protocol"; artefact="platform/linux/build.sh jui-linux" ;;
  desktop) target="jui_linux_desktop"; protocol_target="jui_linux_desktop_protocol"; artefact="JUI_PROFILE=desktop platform/linux/build.sh jui-linux" ;;
  *) echo "budget: unknown JUI_PROFILE '$profile' (expected default or desktop)" >&2; exit 1 ;;
esac
"${NM:-nm}" -S "$binary" | awk -v out="$out" -v bytes="$(wc -c < "$binary")" -v target="$target" -v protocol_target="$protocol_target" -v artefact="$artefact" '
  function hex(text,   value, i) {
    sub(/^0x/, "", text); value = 0
    for (i = 1; i <= length(text); i++) value = value * 16 + index("0123456789abcdef", tolower(substr(text, i, 1))) - 1
    return value
  }
  function take(address, size, file,   start) {
    start = hex(address)
    if (start == 0 || hex(size) == 0) return
    count++; from[count] = start; upto[count] = start + hex(size); owner[count] = file; at[start] = file
  }
  function library(file) { if (file !~ /\/obj\//) return file; sub(/.*\/obj\//, "", file); sub(/\/src\/[^\/]*$/, "", file); sub(/\.c\.o$/, "", file); return file }
  function protocol(name) { return name ~ /^(protocol|platform\/linux\/transport|platform\/linux\/client|platform\/native\/apps)(\/|$)/ }
  function owner_of(address,   i) {
    if (address in at) return at[address]
    for (i = 1; i <= count; i++) if (address >= from[i] && address < upto[i]) return owner[i]
    return "unknown"
  }
  FNR == NR {
    if ($0 ~ /^Linker script and memory map/) started = 1
    if (!started) next
    if (pending && NF == 3 && $1 ~ /^0x/) { take($1, $2, $3); pending = 0; next }
    pending = 0
    if ($0 ~ /^ (\.(t?data|t?bss)[^ ]*|COMMON)/) { if (NF == 4) take($2, $3, $4); else if (NF == 1) pending = 1 }
    next
  }
  NF == 4 && $3 ~ /^[DdBbSsGgVv]$/ {
    size = hex($2); name = library(owner_of(hex($1))); side = protocol(name) ? "protocol" : "render"
    if ($4 == "cpu_texels") { cpu += size; next }
    total[side] += size; pool[side SUBSEP name " " $4] += size
  }
  END {
    if (cpu == 0) { print "budget: no cpu_texels in the binary" > "/dev/stderr"; exit 1 }
    if (count == 0) { print "budget: no data or bss sections in the link map" > "/dev/stderr"; exit 1 }
    printf "{\"target\": \"%s\", \"artefact\": \"%s, render side\", \"owned_ram_bytes\": %d, ", target, artefact, total["render"] > out
    printf "\"cpu_fallback_owned_ram_bytes\": %d, \"file_bytes\": %d}\n", total["render"] + cpu, bytes > out
    printf "{\"target\": \"%s\", \"artefact\": \"%s, protocol side\", \"owned_ram_bytes\": %d}\n", protocol_target, artefact, total["protocol"] > out
    printf "budget: render side %d B (CPU fallback %d B with cpu_texels), protocol side %d B\n", total["render"], total["render"] + cpu, total["protocol"]
    for (key in pool) if (pool[key] >= 4096) { split(key, part, SUBSEP); printf "budget:   %s %d %s\n", part[1], pool[key], part[2] | "sort -k2,2 -k3,3nr" }
  }' "$map" -
