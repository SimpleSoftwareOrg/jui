#!/usr/bin/env bash
# platform/android/tests/emulator.sh start|stop: a headless x86_64 Android 14 emulator for the device checks (#283), software GPU only
# (`-gpu swiftshader_indirect`, never the host GPU), 2 GiB of guest memory and 4 cores (the emulator process stays under 4 GiB of the
# 8 GiB a command may use). The emulator, platform-tools and the Google APIs system image come from dl.google.com at pinned versions,
# each checked against its SHA-1 before it is unpacked into JUI_ANDROID_CACHE (about 5 GB unpacked); the AVD is written by hand (no
# avdmanager). Needs KVM (/dev/kvm readable and writable), unzip or python3, curl. `start` returns when the system has booted and prints
# the boot time; `stop` ends the emulator and the adb server. ANDROID_ADB_SERVER_PORT (default 5037) is honoured.
set -euo pipefail
cache="${JUI_ANDROID_CACHE:?set JUI_ANDROID_CACHE to a cache directory}"
sdk="$cache/emulator-sdk"
avd_home="$cache/emulator-avd"
log="$cache/emulator.log"
boot_limit=600
export ANDROID_HOME="$sdk" ANDROID_SDK_ROOT="$sdk" ANDROID_AVD_HOME="$avd_home" ANDROID_EMULATOR_HOME="$cache/emulator-home"
export ANDROID_USER_HOME="$cache/emulator-home"
export PATH="$sdk/platform-tools:$sdk/emulator:$PATH"

pinned() {
  cat << 'EOF'
platform-tools_r37.0.3-linux.zip e1579b288a7ae4e9bc28dedec6a154d78b3c04ed .
emulator-linux_x64-16970787.zip 5f7314368fc6c05c937f6991bb4106214dc389e7 .
sys-img/google_apis/x86_64-34_r14.zip e0f6c9a0691aa27bd597d0deb1bcfdc943ac8ca7 system-images/android-34/google_apis
EOF
}

unpack() {
  if command -v unzip > /dev/null && unzip -v > /dev/null 2>&1; then
    unzip -q -o "$1" -d "$2"
  else
    python3 -I -c 'import sys, zipfile; zipfile.ZipFile(sys.argv[1]).extractall(sys.argv[2])' "$1" "$2"
  fi
}

fetch() {
  local name sum place zip
  mkdir -p "$sdk" "$cache/downloads"
  while read -r name sum place; do
    [ -f "$sdk/.$sum" ] && continue
    zip="$cache/downloads/$(basename "$name")"
    [ -f "$zip" ] && [ "$(sha1sum "$zip" | cut -d' ' -f1)" = "$sum" ] || curl -fsSL --retry 3 -o "$zip" "https://dl.google.com/android/repository/$name"
    [ "$(sha1sum "$zip" | cut -d' ' -f1)" = "$sum" ] || { echo "emulator: $name does not match its SHA-1" >&2; exit 1; }
    mkdir -p "$sdk/$place"
    unpack "$zip" "$sdk/$place"
    rm -f "$zip"
    touch "$sdk/.$sum"
  done < <(pinned)
  chmod +x "$sdk"/emulator/emulator "$sdk"/emulator/qemu/linux-x86_64/* "$sdk"/platform-tools/adb 2> /dev/null || true
  mkdir -p "$sdk/platforms" "$sdk/platform-tools"
}

write_avd() {
  mkdir -p "$avd_home/jui.avd" "$ANDROID_EMULATOR_HOME"
  printf 'avd.ini.encoding=UTF-8\npath=%s\ntarget=android-34\n' "$avd_home/jui.avd" > "$avd_home/jui.ini"
  cat > "$avd_home/jui.avd/config.ini" << 'EOF'
AvdId=jui
avd.ini.displayname=jui
PlayStore.enabled=false
abi.type=x86_64
hw.cpu.arch=x86_64
hw.cpu.ncore=4
hw.ramSize=2048
hw.gpu.enabled=yes
hw.gpu.mode=swiftshader_indirect
hw.lcd.width=1080
hw.lcd.height=1920
hw.lcd.density=420
hw.keyboard=yes
hw.audioInput=no
hw.audioOutput=no
hw.camera.back=none
hw.camera.front=none
hw.sdCard=no
disk.dataPartition.size=4294967296
image.sysdir.1=system-images/android-34/google_apis/x86_64/
tag.id=google_apis
hw.initialOrientation=portrait
showDeviceFrame=no
EOF
}

start() {
  [ -r /dev/kvm ] && [ -w /dev/kvm ] || { echo "emulator: /dev/kvm is not usable" >&2; exit 1; }
  fetch
  write_avd
  local began=$SECONDS
  adb start-server > /dev/null 2>&1
  nohup setsid emulator -avd jui -no-window -no-audio -no-boot-anim -no-snapshot -gpu swiftshader_indirect -cores 4 -memory 2048 \
    -no-metrics > "$log" 2>&1 &
  adb wait-for-device
  until [ "$(adb shell getprop sys.boot_completed 2> /dev/null | tr -d '\r')" = 1 ]; do
    [ $((SECONDS - began)) -lt "$boot_limit" ] || { tail -n 40 "$log" >&2; echo "emulator: no boot in ${boot_limit}s" >&2; exit 1; }
    sleep 2
  done
  echo "emulator: booted in $((SECONDS - began))s"
}

stop() {
  adb emu kill > /dev/null 2>&1 || true
  for _ in $(seq 20); do adb get-state > /dev/null 2>&1 || break; sleep 0.5; done
  adb kill-server > /dev/null 2>&1 || true
  echo "emulator: stopped"
}

case "${1:-}" in
  start) start ;;
  stop) stop ;;
  *) echo "usage: $0 start|stop" >&2; exit 2 ;;
esac
