"""Writes platform/linux/wayland/src/opcodes.h: the opcode of every request and event JUI's Wayland client uses, read from
the protocol XML of platform/linux/wayland/xml. Arguments: XML_DIR OUTPUT [--check]."""

import pathlib
import sys
import xml.etree.ElementTree as tree

USED = {
    "wayland.xml": ["wl_display", "wl_registry", "wl_callback", "wl_compositor", "wl_shm", "wl_shm_pool", "wl_buffer", "wl_surface",
                    "wl_seat", "wl_pointer", "wl_keyboard", "wl_data_device_manager", "wl_data_device", "wl_data_source", "wl_data_offer"],
    "xdg-shell.xml": ["xdg_wm_base", "xdg_surface", "xdg_toplevel"],
    "viewporter.xml": ["wp_viewporter", "wp_viewport"],
    "fractional-scale-v1.xml": ["wp_fractional_scale_manager_v1", "wp_fractional_scale_v1"],
    "text-input-unstable-v3.xml": ["zwp_text_input_manager_v3", "zwp_text_input_v3"],
    "cursor-shape-v1.xml": ["wp_cursor_shape_manager_v1", "wp_cursor_shape_device_v1"],
}
ENUMS = {("wl_pointer", "button_state"), ("wl_keyboard", "key_state"), ("wl_keyboard", "keymap_format"),
         ("xdg_toplevel", "state"), ("xdg_toplevel", "resize_edge"), ("wl_seat", "capability"), ("wp_cursor_shape_device_v1", "shape"),
         ("zwp_text_input_v3", "content_purpose"), ("zwp_text_input_v3", "change_cause"), ("wl_pointer", "axis")}


def lines_for(path, interfaces):
    found = []
    root = tree.parse(path).getroot()
    for interface in root.iter("interface"):
        name = interface.get("name")
        if name not in interfaces:
            continue
        found.append(f"enum {{ {name}_version = {interface.get('version')} }};")
        for kind in ("request", "event"):
            messages = [message.get("name") for message in interface.iter(kind)]
            if messages:
                suffix = "" if kind == "request" else "_event"
                entries = ", ".join(f"{name}_{message}{suffix} = {index}" for index, message in enumerate(messages))
                found.append(f"enum {{ {entries} }};")
        for enum in interface.iter("enum"):
            if (name, enum.get("name")) in ENUMS:
                entries = ", ".join(f"{name}_{enum.get('name')}_{entry.get('name')} = {entry.get('value')}" for entry in enum.iter("entry"))
                found.append(f"enum {{ {entries} }};")
    return found


def header(directory):
    body = []
    for file, interfaces in USED.items():
        body += lines_for(directory / file, interfaces)
    wrapped = []
    for line in body:
        while len(line) > 150:
            cut = line.rindex(", ", 0, 150)
            wrapped.append(line[: cut + 1])
            line = "    " + line[cut + 2 :]
        wrapped.append(line)
    guard = "JUI_PLATFORM_LINUX_WAYLAND_OPCODES_H"
    return "\n".join([f"#ifndef {guard}", f"#define {guard}", ""] + wrapped + ["", "#endif", ""])


def main():
    directory, output = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
    text = header(directory)
    if "--check" in sys.argv[3:]:
        same = output.is_file() and output.read_text(encoding="utf-8") == text
        print("opcodes: up to date" if same else f"opcodes: {output} differs from the protocol XML")
        return 0 if same else 1
    output.write_text(text, encoding="utf-8")
    return 0


if __name__ == "__main__":
    sys.exit(main())
