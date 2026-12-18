#!/usr/bin/env bash
# Ticket #4: RAM of a minimal Vulkan app, step by step.
#   ./ram.sh            lavapipe (plain Vulkan) and the Vulkan SC emulation stack on lavapipe
#   RADV=1 ./ram.sh     also the identical plain-Vulkan binary on the real GPU through radv
#                       (one validation run plus two measurement runs, one process at a time)
set -euo pipefail
. "$(dirname "$0")/lib.sh"
RUNS=${RUNS:-3}

build_vulkan
size "$OUT/quad_vk" "$OUT/quad_sc" | tee "$LOGS/static-size.txt"

run_plain "$LVP_ICD" --device llvmpipe --validate --crop "$OUT/lavapipe.rgba" 2>&1 | tee "$LOGS/lavapipe-validate.log"
for run in $(seq "$RUNS"); do run_plain "$LVP_ICD" --device llvmpipe > "$LOGS/lavapipe-$run.log" 2>&1; done

run_safety_critical --device llvmpipe --validate --crop "$OUT/sc.rgba" 2>&1 | tee "$LOGS/sc-validate.log"
for run in $(seq "$RUNS"); do run_safety_critical --device llvmpipe > "$LOGS/sc-$run.log" 2>&1; done

if [ "${RADV:-0}" = 1 ]; then
  export JUI_REAL_GPU_APPROVED=1
  run_plain "$RADV_ICD" --device AMD --validate --crop "$OUT/radv.rgba" 2>&1 | tee "$LOGS/radv-validate.log"
  for run in 1 2; do run_plain "$RADV_ICD" --device AMD > "$LOGS/radv-$run.log" 2>&1; done
fi

breakdown() {
  local label=$1; shift
  "$@" > "$LOGS/$label-linger.log" 2>&1 &
  local waiter=$!
  for attempt in $(seq 50); do grep -q '^lingering' "$LOGS/$label-linger.log" && break; sleep 0.1; done
  local pid
  pid=$(sed -n 's/^lingering pid=//p' "$LOGS/$label-linger.log")
  python3 -I "$HERE/tools/smaps_top.py" "$pid" 12 > "$LOGS/$label-smaps.md"
  wait "$waiter"
  echo "### $label: largest mappings after the first draw"
  cat "$LOGS/$label-smaps.md"
}

python3 -I "$HERE/tools/ram_table.py" "$LOGS"
breakdown lavapipe run_plain "$LVP_ICD" --device llvmpipe --linger
breakdown sc run_safety_critical --device llvmpipe --linger
