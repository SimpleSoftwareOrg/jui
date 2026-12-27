#!/usr/bin/env bash
set -euo pipefail

cache="${JUI_RENDER_CACHE:?set JUI_RENDER_CACHE to a cache directory}"
app_bin="$cache/linux/jui-linux"
[ -x "$app_bin" ] || { echo "disconnect_cost: missing $app_bin" >&2; exit 1; }

seconds="${1:-60}"
case "$seconds" in
  ''|*[!0-9]*) echo "usage: platform/linux/disconnect_cost.sh [SECONDS]" >&2; exit 2 ;;
esac
[ "$seconds" -gt 0 ] || { echo "disconnect_cost: SECONDS must be > 0" >&2; exit 2; }

python3 -I - "$app_bin" "$seconds" <<'PY'
import ctypes, json, os, re, shutil, signal, socket, struct, subprocess, sys, tempfile, time

app_bin = sys.argv[1]
measure_seconds = int(sys.argv[2])

tmp = tempfile.mkdtemp(prefix="jui-dc-cost-")
if len(os.path.join(tmp, "s.sock")) > 107:
    shutil.rmtree(tmp, ignore_errors=True)
    tmp = tempfile.mkdtemp(prefix="jui-dc-")
sock = os.path.join(tmp, "s.sock")
runtime = os.path.join(tmp, "rt")
os.makedirs(runtime, mode=0o700)

env = os.environ.copy()
env["XDG_RUNTIME_DIR"] = runtime
env["NO_AT_BRIDGE"] = "1"
env.setdefault("JUI_RASTER", "cpu")

weston_bin = env.get("WESTON", "weston")
sock_name = "jui-dc-cost"

def read_proc_stat(pid):
    with open(f"/proc/{pid}/stat", "r", encoding="ascii", errors="replace") as handle:
        after_comm = handle.read().rsplit(")", 1)[1].split()
    return int(after_comm[11]), int(after_comm[12])

def open_instr_counter(pid):
    libc = ctypes.CDLL("libc.so.6", use_errno=True)
    attr = bytearray(128)
    struct.pack_into("<IIQQQ", attr, 0, 0, 128, 1, 0, 0)
    struct.pack_into("<Q", attr, 40, (1 << 5) | (1 << 6))
    fd = libc.syscall(298, bytes(attr), pid, -1, -1, 0)
    if fd < 0:
        return -1, ctypes.get_errno()
    return fd, 0

def read_counter(fd):
    return struct.unpack("<Q", os.read(fd, 8))[0]

weston = subprocess.Popen(
    [weston_bin, "--backend=headless", "--width=1024", "--height=720", f"--socket={sock_name}", "--idle-time=0"],
    env=env,
    stdout=subprocess.DEVNULL,
    stderr=subprocess.DEVNULL,
)
app = None
srv = None
counter_fd = -1
try:
    socket_path = os.path.join(runtime, sock_name)
    for _ in range(200):
        if os.path.exists(socket_path):
            break
        time.sleep(0.05)
    if not os.path.exists(socket_path):
        sys.stderr.write("disconnect_cost: weston did not start\n")
        sys.exit(1)

    env["WAYLAND_DISPLAY"] = sock_name
    srv = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    srv.bind(sock)
    srv.listen(1)
    srv.settimeout(10.0)

    app = subprocess.Popen(
        [app_bin, "--connect", f"unix:{sock}"],
        env=env,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.PIPE,
    )
    conn, _ = srv.accept()
    payload = (
        json.dumps({
            "version": "1.0",
            "createSurface": {
                "surfaceId": "main",
                "catalogId": "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json",
            },
        }) + "\n" +
        json.dumps({
            "version": "1.0",
            "updateComponents": {
                "surfaceId": "main",
                "components": [{"id": "root", "component": "Text", "text": "Ready"}],
            },
        }) + "\n"
    ).encode()
    conn.sendall(payload)
    time.sleep(0.3)
    conn.close()
    srv.close()
    srv = None
    if os.path.exists(sock):
        os.unlink(sock)

    time.sleep(0.5)
    if app.poll() is not None:
        sys.stderr.write("disconnect_cost: app exited before measurement\n")
        sys.exit(1)

    counter_fd, errno_val = open_instr_counter(app.pid)
    i0 = read_counter(counter_fd) if counter_fd >= 0 else None
    u0, s0 = read_proc_stat(app.pid)
    t0 = time.monotonic()
    time.sleep(measure_seconds)
    t1 = time.monotonic()
    u1, s1 = read_proc_stat(app.pid)
    i1 = read_counter(counter_fd) if counter_fd >= 0 else None

    app.send_signal(signal.SIGTERM)
    _, stderr_bytes = app.communicate(timeout=5)
    app_rc = app.returncode
    app = None

    stderr_text = stderr_bytes.decode("utf-8", errors="replace")
    match = re.search(r"jui:\s+(\d+)\s+frames,", stderr_text)
    frames = int(match.group(1)) if match else -1
    hz = os.sysconf("SC_CLK_TCK")
    utime = (u1 - u0) / hz
    stime = (s1 - s0) / hz
    total_cpu = utime + stime
    instructions = (i1 - i0) if (i0 is not None and i1 is not None) else None

    result = {
        "raster": env["JUI_RASTER"],
        "seconds": round(t1 - t0, 3),
        "frames_total": frames,
        "utime_s": round(utime, 3),
        "stime_s": round(stime, 3),
        "cpu_s": round(total_cpu, 3),
        "instructions": instructions,
        "exit_code": app_rc,
    }
    print(json.dumps(result))
    if instructions is None:
        sys.stderr.write(f"disconnect_cost: perf_event_open unavailable (errno={errno_val}: {os.strerror(errno_val)})\n")
    if app_rc != 0:
        sys.stderr.write(stderr_text)
        sys.exit(1)
finally:
    if counter_fd >= 0:
        os.close(counter_fd)
    if srv is not None:
        srv.close()
    if app is not None and app.poll() is None:
        app.kill()
        app.wait()
    if weston.poll() is None:
        weston.terminate()
        try:
            weston.wait(timeout=3)
        except subprocess.TimeoutExpired:
            weston.kill()
    shutil.rmtree(tmp, ignore_errors=True)
PY
