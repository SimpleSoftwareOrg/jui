#!/usr/bin/env bash
# platform/linux/budget.sh JUI_LINUX OUT.json: the budget numbers of jui-linux (build.sh), which Buck2 does not build, as a fragment for
# tools/budget/record.sh (target jui_linux in budgets.json). owned_ram_bytes: the data and bss symbols of the binary (nm types D d B b S s
# G g V v; it links libc and the system libraries dynamically, so every one of them is JUI's) on the Vulkan path, where glyph tiles go
# to the GPU atlas and no CPU atlas is touched: all of them but the CPU rasteriser's atlas (cpu_texels in app/src/present.c, 1 MiB).
# cpu_fallback_owned_ram_bytes: all of them. file_bytes: the binary. NM names the nm (default nm). Exit 0: the fragment is written.
set -euo pipefail
binary="${1:?usage: platform/linux/budget.sh JUI_LINUX OUT.json}"
out="${2:?usage: platform/linux/budget.sh JUI_LINUX OUT.json}"
"${NM:-nm}" -S "$binary" | awk -v out="$out" -v bytes="$(wc -c < "$binary")" '
  function hex(text,   value, i) { value = 0; for (i = 1; i <= length(text); i++) value = value * 16 + index("0123456789abcdef", tolower(substr(text, i, 1))) - 1; return value }
  NF == 4 && $3 ~ /^[DdBbSsGgVv]$/ { size = hex($2); all += size; if ($4 == "cpu_texels") cpu += size }
  END {
    if (cpu == 0) { print "budget: no cpu_texels in the binary" > "/dev/stderr"; exit 1 }
    printf "{\"target\": \"jui_linux\", \"artefact\": \"platform/linux/build.sh jui-linux\", \"owned_ram_bytes\": %d, ", all - cpu > out
    printf "\"cpu_fallback_owned_ram_bytes\": %d, \"file_bytes\": %d}\n", all, bytes > out
  }'
echo "budget: $(cat "$out")"
