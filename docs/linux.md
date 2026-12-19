# Linux driver

*Ticket #23 · decisions J11, J14 · transport: [transport.md](transport.md)*

`jui-linux` is a Wayland window that opens an A2UI session with an agent and draws the render core's frames. It is built by
[`platform/linux/build.sh`](../platform/linux/build.sh) outside Buck2 (the toolchain has no xkbcommon and no Vulkan), from the same sources
the Buck2 libraries below build and test.

| Part | Where | Does |
|---|---|---|
| window | `platform/linux/wayland` | its own Wayland wire client (no libwayland): xdg-shell, fractional scale, pointer, keyboard through xkbcommon (compose for dead keys), IME through text-input-v3 |
| input | `platform/linux/input` (Buck2, tested) | Wayland input to platform records: positions in 1/64 device pixel below the title bar, keys as logical codes (the Unicode scalar of a printable key, or `records_key_named_base` plus the index in the named-key table of `platform/native/keys`), presses and releases, typed text and IME preedit as `text` records, the viewport without the title bar |
| client | `platform/linux/client` (Buck2, tested against a loopback agent) | the session: `platform/linux/transport` and the protocol in, the render core (`platform/native/driver`) in the middle, action records out |
| access | `platform/linux/access` (Buck2, tested) | the accessibility tree the core's semantic updates describe; the IME cursor follows the focused text box, and the test script finds nodes by name |
| app | `platform/linux/app` | decorations (title bar, minimise, maximise, close, resize edges) drawn by the CPU rasteriser with their own small atlas; the content through Vulkan on lavapipe or the CPU rasteriser |
| native | `platform/native` | shared with Android: the driver around the core, the package list of the app (Basic) |

## Running it

```sh
platform/linux/build.sh                                    # JUI_RENDER_CACHE names the output directory
node demo/agent/server.mjs --port 8040 &
$JUI_RENDER_CACHE/linux/jui-linux                          # the gallery of the agent on 127.0.0.1:8040
$JUI_RENDER_CACHE/linux/jui-linux --agent http://127.0.0.1:8040/till.jsonl --actions http://127.0.0.1:8040/till/actions --theme material
```

Options: `--agent URL` (the A2UI stream), `--actions URL` (where actions are posted), `--fonts DIR` (the font chunks, default `fonts/`
beside the binary, where `build.sh` copies them), `--theme ant|material`, `--dark`, `--frames N`, `--shot FILE.ppm`, `--script FILE`.
`JUI_RASTER=cpu` draws with the CPU rasteriser, `JUI_VALIDATE=1` turns on the Khronos validation layer. The Vulkan loader is pinned to
lavapipe unless `VK_DRIVER_FILES` is set.

Fonts are the theme family's per-script chunks and the icon font, mapped read-only from the font directory and handed to the core
(J17). The text atlas is 512 texels square: on Vulkan its texels live in the GPU image and glyph tiles go up as they are made; the CPU
rasteriser keeps them in memory.

## The test script

`--script FILE` drives the window as a user would, through the same input path as the compositor's events. One command per line:

| Command | |
|---|---|
| `wait PREFIX` | until a node whose name starts with `PREFIX` is in the accessibility tree |
| `tap NAME` | pointer move, press and release at the centre of the node named `NAME` |
| `answered` | until the agent took the last tap's action, its answer was applied and a frame drew it |
| `type TEXT` | committed text, as from the keyboard or an IME |
| `key NAME` | `Tab`, `Return`, `BackSpace`, `Left`, `Right`, `Up`, `Down`, `Home`, `End`, `Delete`, `Escape`, `space` |
| `value NAME = TEXT` | until the node named `NAME` has the value `TEXT` |
| `shot [FILE]` | saves the next settled frame (default `--shot`) |

A command that waits gives up after 30 s; the run then prints the tree and exits 1.

## CI

`platform/linux/smoke.sh` runs [`gallery.script`](../platform/linux/gallery.script) against the demo agent on a headless Weston, once on
Vulkan (lavapipe, validation layer) and once on the CPU rasteriser. Both must finish the script, the agent must log both Primary actions,
the runs must end on the same display-list digest and the two frames must agree within 8 steps per channel.

## Not covered here

- GNOME (mutter) and KWin: only Weston (CI) and COSMIC were tried. They need a person at those desktops.
- Bulgarian and dead-key input by hand: the xkbcommon compose path and text-input-v3 are built, and committed Cyrillic text is tested,
  but a real keyboard layout and IME need a person.
- Real GPUs: frames go through shm (right for lavapipe); `VK_KHR_wayland_surface` or dmabuf needs hardware.
