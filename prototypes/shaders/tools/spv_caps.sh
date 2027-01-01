#!/usr/bin/env bash
# spv_caps.sh FILE.spv...: the version, the capabilities and the extensions of each SPIR-V file, then the union of the capabilities.
set -euo pipefail
export LC_ALL=C
[ "$#" -gt 0 ] || { echo "usage: spv_caps.sh FILE.spv..." >&2; exit 2; }
for file in "$@"; do
  printf 'file %s\n' "$file"
  od -An -v -t u1 "$file"
done | awk '
  function stop(why) { print name ": " why > "/dev/stderr"; bad = 1; exit 1 }
  function finish(    list, at) {
    if (name == "") return
    if (words < 5 || left || held) stop("not a whole SPIR-V file")
    print name ": SPIR-V " version "; capabilities " caps "; extensions " (exts == "" ? "none" : exts)
  }
  function word(value) { # the next word of the file
    words++
    if (words == 1 && value != 119734787) stop("not SPIR-V")
    if (words == 2) version = int(value / 65536) % 256 "." int(value / 256) % 256
    if (words <= 5) return
    if (!left) { left = int(value / 65536); code = value % 65536; text = ""; ended = 0; if (!left) stop("an instruction without a length") }
    else if (code == 17) { cap = value in known ? known[value] : value ""; caps = caps (caps == "" ? "" : ", ") cap; all[cap] = 1 }
    else if (code == 10) for (part = 1; part <= 4 && !ended; part++) if (byte[part]) text = text sprintf("%c", byte[part]); else ended = 1
    if (!--left && code == 10) exts = exts (exts == "" ? "" : ", ") text
  }
  BEGIN {
    count = split("0 Matrix 1 Shader 2 Geometry 3 Tessellation 4 Addresses 5 Linkage 6 Kernel 9 Float16 10 Float64 11 Int64 12 Int64Atomics 13 ImageBasic " \
      "17 ImageRect 18 SampledRect 22 Int16 39 Int8 44 StorageImageExtendedFormats 45 ImageQuery 49 MultiViewport 50 SampledBuffer " \
      "4433 VariablePointersStorageBuffer 4434 VariablePointers 5345 VulkanMemoryModel", pair, " ")
    for (at = 1; at < count; at += 2) known[pair[at]] = pair[at + 1]
  }
  /^file / { finish(); name = substr($0, 6); words = left = held = 0; caps = exts = ""; next }
  { for (field = 1; field <= NF; field++) { byte[++held] = $field; if (held == 4) { held = 0; word(byte[1] + 256 * (byte[2] + 256 * (byte[3] + 256 * byte[4]))) } } }
  END {
    if (bad) exit 1
    finish()
    for (cap in all) { for (at = ++size; at > 1 && sorted[at - 1] > cap; at--) sorted[at] = sorted[at - 1]; sorted[at] = cap }
    line = "union of capabilities: "
    for (at = 1; at <= size; at++) line = line (at > 1 ? ", " : "") sorted[at]
    print line
  }'
