#!/usr/bin/env bash
# platform/linux/wayland/tools/opcodes.sh XML_DIR OUTPUT [--check]: writes or checks wayland/src/opcodes.h, the opcode of every
# request, event and enumeration value JUI's Wayland client uses, read from the protocol XML of XML_DIR (the fixed form of the
# pinned files; a tag it does not understand is an error, never a shorter header). Exit 0: written or up to date; 1: a form it
# cannot read or a difference; 2: usage.
set -euo pipefail
export LC_ALL=C

[ $# -ge 2 ] && [ $# -le 3 ] || { echo "usage: opcodes.sh XML_DIR OUTPUT [--check]" >&2; exit 2; }
directory="$1"
output="$2"
check=""
[ "${3:-}" = "" ] || [ "${3:-}" = "--check" ] || { echo "usage: opcodes.sh XML_DIR OUTPUT [--check]" >&2; exit 2; }
[ "${3:-}" = "--check" ] && check=yes

generate() {
  awk '
  function fail(message) {
    print "opcodes: " message > "/dev/stderr"
    broken = 1
    exit 1
  }
  function attr(line, key,    found, text) {
    found = match(line, key "[ \t]*=[ \t]*\"[^\"]*\"")
    if (!found) return ""
    text = substr(line, RSTART, RLENGTH)
    sub(/^[^"]*"/, "", text)
    sub(/".*/, "", text)
    return text
  }
  function emit(line) {
    body[bcount] = line
    bcount++
  }
  function wrap_emit(line,    segment, comma, absolute, rel) {
    while (length(line) > 150) {
      segment = substr(line, 1, 150)
      comma = 0
      absolute = 1
      while ((rel = index(substr(segment, absolute), ", ")) > 0) {
        comma = absolute + rel - 1
        absolute = comma + 2
      }
      if (comma == 0) fail("an enum line has no comma to wrap")
      print substr(line, 1, comma)
      line = "    " substr(line, comma + 2)
    }
    print line
  }
  function close_interface(    parts, i, key) {
    if (!used) return
    emit("enum { " cur "_version = " version " };")
    if (reqn > 0) {
      parts = ""
      for (i = 0; i < reqn; i++) {
        parts = parts (i ? ", " : "") cur "_" req[i] " = " i
      }
      emit("enum { " parts " };")
    }
    if (evn > 0) {
      parts = ""
      for (i = 0; i < evn; i++) {
        parts = parts (i ? ", " : "") cur "_" ev[i] "_event = " i
      }
      emit("enum { " parts " };")
    }
    for (i = 0; i < enumn; i++) {
      emit(enum_line[cur SUBSEP i])
    }
  }
  BEGIN {
    want["wl_display"] = "wayland.xml"
    want["wl_registry"] = "wayland.xml"
    want["wl_callback"] = "wayland.xml"
    want["wl_compositor"] = "wayland.xml"
    want["wl_shm"] = "wayland.xml"
    want["wl_shm_pool"] = "wayland.xml"
    want["wl_buffer"] = "wayland.xml"
    want["wl_surface"] = "wayland.xml"
    want["wl_seat"] = "wayland.xml"
    want["wl_pointer"] = "wayland.xml"
    want["wl_keyboard"] = "wayland.xml"
    want["wl_data_device_manager"] = "wayland.xml"
    want["wl_data_device"] = "wayland.xml"
    want["wl_data_source"] = "wayland.xml"
    want["wl_data_offer"] = "wayland.xml"
    want["xdg_wm_base"] = "xdg-shell.xml"
    want["xdg_surface"] = "xdg-shell.xml"
    want["xdg_toplevel"] = "xdg-shell.xml"
    want["wp_viewporter"] = "viewporter.xml"
    want["wp_viewport"] = "viewporter.xml"
    want["wp_fractional_scale_manager_v1"] = "fractional-scale-v1.xml"
    want["wp_fractional_scale_v1"] = "fractional-scale-v1.xml"
    want["zwp_text_input_manager_v3"] = "text-input-unstable-v3.xml"
    want["zwp_text_input_v3"] = "text-input-unstable-v3.xml"
    want["wp_cursor_shape_manager_v1"] = "cursor-shape-v1.xml"
    want["wp_cursor_shape_device_v1"] = "cursor-shape-v1.xml"
    enums["wl_pointer" SUBSEP "button_state"] = 1
    enums["wl_pointer" SUBSEP "axis"] = 1
    enums["wl_keyboard" SUBSEP "keymap_format"] = 1
    enums["wl_keyboard" SUBSEP "key_state"] = 1
    enums["wl_seat" SUBSEP "capability"] = 1
    enums["xdg_toplevel" SUBSEP "state"] = 1
    enums["xdg_toplevel" SUBSEP "resize_edge"] = 1
    enums["wp_cursor_shape_device_v1" SUBSEP "shape"] = 1
    enums["zwp_text_input_v3" SUBSEP "content_purpose"] = 1
    enums["zwp_text_input_v3" SUBSEP "change_cause"] = 1
    bcount = 0
    cur = ""
    used = 0
    in_enum = 0
    broken = 0
  }
  {
    sub(/\r$/, "")
    line = $0
    if (line ~ /^[ \t]*<interface([ \t>]|$)/) {
      if (cur != "" && used) close_interface()
      if (index(line, ">") == 0) fail(FILENAME ":" FNR ": an interface element over two lines")
      cur = attr(line, "name")
      version = attr(line, "version")
      if (cur == "" || version == "") fail(FILENAME ":" FNR ": an interface without a name or version")
      used = (cur in want)
      if (used) found[cur] = 1
      reqn = 0
      evn = 0
      enumn = 0
      next
    }
    if (line ~ /^[ \t]*<\/interface>/ && cur != "" && used) {
      close_interface()
      cur = ""
      used = 0
      next
    }
    if (!used) next
    if (line ~ /^[ \t]*<request([ \t>]|$)/) {
      if (index(line, ">") == 0) fail(FILENAME ":" FNR ": a request element over two lines")
      name = attr(line, "name")
      if (name == "") fail(FILENAME ":" FNR ": a request without a name")
      req[reqn] = name
      reqn++
      next
    }
    if (line ~ /^[ \t]*<event([ \t>]|$)/) {
      if (index(line, ">") == 0) fail(FILENAME ":" FNR ": an event element over two lines")
      name = attr(line, "name")
      if (name == "") fail(FILENAME ":" FNR ": an event without a name")
      ev[evn] = name
      evn++
      next
    }
    if (line ~ /^[ \t]*<enum([ \t>]|$)/) {
      if (index(line, ">") == 0) fail(FILENAME ":" FNR ": an enum element over two lines")
      name = attr(line, "name")
      if (name == "") fail(FILENAME ":" FNR ": an enum without a name")
      in_enum = ((cur SUBSEP name) in enums)
      enum_name = name
      entryn = 0
      next
    }
    if (line ~ /^[ \t]*<\/enum>/ && in_enum) {
      parts = ""
      for (i = 0; i < entryn; i++) {
        parts = parts (i ? ", " : "") entry[i]
      }
      enum_line[cur SUBSEP enumn] = "enum { " parts " };"
      enumn++
      in_enum = 0
      next
    }
    if (line ~ /^[ \t]*<entry([ \t>]|$)/ && in_enum) {
      name = attr(line, "name")
      value = attr(line, "value")
      if (name == "" || value == "") fail(FILENAME ":" FNR ": an entry over two lines")
      entry[entryn] = cur "_" enum_name "_" name " = " value
      entryn++
      next
    }
  }
  END {
    if (broken) exit 1
    for (name in want) {
      if (!(name in found)) fail("unknown interface " name)
    }
    if (broken) exit 1
    print "#ifndef JUI_PLATFORM_LINUX_WAYLAND_OPCODES_H"
    print "#define JUI_PLATFORM_LINUX_WAYLAND_OPCODES_H"
    print ""
    for (i = 0; i < bcount; i++) wrap_emit(body[i])
    print ""
    print "#endif"
  }
  ' "$directory"/wayland.xml "$directory"/xdg-shell.xml "$directory"/viewporter.xml \
    "$directory"/fractional-scale-v1.xml "$directory"/text-input-unstable-v3.xml "$directory"/cursor-shape-v1.xml
}

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
generate > "$work/header"

if [ "$check" = yes ]; then
  if [ -f "$output" ] && cmp -s "$work/header" "$output"; then
    echo "opcodes: up to date"
    exit 0
  fi
  echo "opcodes: $output differs from the protocol XML"
  exit 1
fi

cat "$work/header" > "$output"
