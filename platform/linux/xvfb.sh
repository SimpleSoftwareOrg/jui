# platform/linux/xvfb.sh (sourced by smoke.sh and desktop_log.sh): Xvfb on a display number of its own choosing.
# start_xvfb OUT WHO: sets xserver to its pid; OUT/xvfb.display holds the number, OUT/xvfb.log its messages. When no number comes within
# 20 s, or the server ends first, its log is printed and it is started a second time, once: a slow runner has taken over 5 s (#1441), and a
# server that is there ends the wait at once.
start_xvfb() {
  local out="$1" who="$2" attempt state
  for attempt in 1 2; do
    rm -f "$out/xvfb.display"
    "${XVFB:-Xvfb}" -displayfd 5 -nolisten tcp -screen 0 1024x768x24 5> "$out/xvfb.display" 2> "$out/xvfb.log" &
    xserver=$!
    for _ in $(seq 200); do
      [ ! -s "$out/xvfb.display" ] || return 0
      kill -0 "$xserver" 2> /dev/null || break
      sleep 0.1
    done
    state="still running after 20 s"
    kill -0 "$xserver" 2> /dev/null || state="ended"
    echo "$who: Xvfb did not start (attempt $attempt of 2, $state); its log:" >&2
    cat "$out/xvfb.log" >&2
    # -9: a hung server may ignore a plain kill, and the wait below would then never end
    kill -9 "$xserver" 2> /dev/null || true
    wait "$xserver" 2> /dev/null || true
  done
  return 1
}
