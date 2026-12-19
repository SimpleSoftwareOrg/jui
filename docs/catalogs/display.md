# The `display` catalog

*Tickets #67, #68 · catalog id `io.github.simplesoftwareorg.jui.display.v1` · schema [`catalogs/display/catalog.json`](../../catalogs/display/catalog.json)
· package [`packages/display`](../../packages/display) · plan §5*

Read-only displays beyond Basic: a tree, a timeline and a QR code. Nothing here uses floating point.

## Components

| Component | Properties (slot order) | Children | Behaviour |
|---|---|---|---|
| `Tree` | `selection`, `lines`, `action` | TreeItems | a column of items; the item whose `key` equals `selection` is drawn selected |
| `TreeItem` | `label`, `key`, `icon`, `expanded` | nested TreeItems | a row with a plus or minus when it has children, an optional icon and the label; ArrowRight and ArrowLeft or a tap on the plus/minus write `expanded`; Enter, Space or a tap on the row selects it |
| `Timeline` | `mode`, `pending`, `reverse` | TimelineItems | a vertical line with one dot per item; `pending` draws a tail after the last |
| `TimelineItem` | `time`, `title`, `variant` | `child`: optional body | the dot (a check for success, a warning sign for warning and error, a filled dot otherwise), the title, the time and the body |
| `QRCode` | `value`, `level`, `size`, `label` | none | the QR symbol of `value` (byte mode, versions 1 to 9, up to 180 bytes at level M), with a four-module quiet zone, `size` pixels square |

Every component also takes `weight`.

## Status

Done and tested natively (`packages/display/tests`, 9 tests): the QR encoder after ISO/IEC 18004: Reed-Solomon over GF(256)
(the standard's `HELLO WORLD` vector), block interleaving, format and version BCH codes, the eight masks with the four penalty rules,
the capacity tables of versions 1 to 9 at every level, and a read-back of every mask. Drawn and running in the scenario runner
(`scenarios/packages/display.jsonl`): the tree with its expanded and collapsed items (a collapsed item's children are left out with
`sdk_hide`) and its selected item (the tree hands `sdk_text_hash` of `selection` down to its items), item hover, pressed and keyboard
focus, the timeline with its variants and pending tail, and the QR symbol as runs of dark modules.

Stubbed in `packages/display/src/sdk_next.c`:

| Stub | SDK addition (core lane) | For |
|---|---|---|
| `display_read_text(node, slot, out, capacity)` | copy a text slot's bytes into the package | QRCode `value` (today the symbol encodes the empty text) |
| `display_select(item)` | write a text into the tree's binding from an item (`sdk_parent(node)` and a text write) | choosing a tree item, then the tree's `action` |

Also needed: a box that stays dark on light in every theme for the QR modules (the caret box follows the theme, so the dark themes
draw a light-on-dark symbol, which some scanners refuse), ArrowUp/ArrowDown moves between tree items, the tree's guide `lines` and
the timeline's `alternate` mode (`reverse` works).

## Window and size

The package uses 3,312 bytes of its 4 KiB window, most of it the encoder's codeword buffers and the symbol (2,217 bytes owned);
5,393 bytes gzipped against the 22,528 budget.

## Keyboard reach (#44)

`scenarios/packages/display_reach.jsonl` covers:

- Every visible TreeItem takes Tab, and a collapsed folder's children leave the Tab order.
- ArrowRight expands a folder and ArrowLeft collapses it.

Enter selects, but the selection is not written yet: `display_select` is a stub, because an item cannot write its key into the Tree's binding (a cross-node text write, core lane). In Ant, the focused item (a borderless box) draws no visible ring.
