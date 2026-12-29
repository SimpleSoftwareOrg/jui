# The `display` catalog

*Tickets #67, #68 · catalog id `io.github.simplesoftwareorg.jui.display.v1` · schema [`catalogs/display/catalog.json`](../../catalogs/display/catalog.json)
· package [`packages/display`](../../packages/display) · plan §5*

Read-only displays beyond Basic: a tree, a timeline, a QR code and a picture. Nothing here uses floating point.

## Components

| Component | Properties (slot order) | Children | Behaviour |
|---|---|---|---|
| `Tree` | `selection`, `lines`, `action` | TreeItems | a column of items; the item whose `key` equals `selection` is drawn selected |
| `TreeItem` | `label`, `key`, `icon`, `expanded` | nested TreeItems | a row with a plus or minus when it has children, an optional icon (one of the 59 Basic catalog icon names or `localBar`, #1728) and the label. Keys follow the WAI-ARIA tree view: Down and Up move to the next and previous visible item, Right opens a closed folder and enters an open one, Left closes an open folder or goes to the parent item, Home and End go to the first and last visible item, and a typed letter moves to the next visible item whose `label` begins with it (case-insensitive, wrapping round, without opening folders, selecting or sending `action`); Enter, Space or a tap on the label writes `key` into the tree's `selection` and sends its `action`; a tap on the plus/minus writes `expanded`. A11y: list items with selected and (for folders) expanded state |
| `Timeline` | `mode`, `pending`, `reverse` | TimelineItems, or a template (`{"path": "/steps", "componentId": "step"}`): the agent appends a step with `updateDataModel` (`scenarios/demo/run_status.jsonl`) | a vertical line with one dot per item; `pending` adds a dashed tail after the last item (Ant `pending`); `reverse` draws the items last to first and reads them in that drawn order too (the list sets `sdk_a11y_drawn_order`), so the screen and a screen reader agree (`scenarios/packages/display_timeline_reverse.jsonl`) |
| `TimelineItem` | `time`, `title`, `variant` | `child`: optional body | the dot (a check for success, a warning sign for warning and error, a filled dot otherwise), the title, the time and the body; a screen reader hears "Ordered, 20:14" (#1639) |
| `QRCode` | `value`, `level`, `size`, `label` | none | the QR symbol of `value` (byte mode, versions 1 to 9, up to 180 bytes at level M), dark modules on a white ground in every theme, with a white quiet zone of four modules, `size` pixels square |
| `Picture` | `url`, `description`, `ratio`, `fit` | none | a picture as wide as its place; its height is the width divided by `ratio` (held between 0.1 and 10), so nothing moves when it arrives. Without `ratio` the box is 4:5 (width by height). `fit` is CSS object-fit and `contain` by default, unlike Basic `Image`: never cropped, never stretched. A11y: an image named by `description` |

Every component also takes `weight`.

## Status

Done and tested natively (`packages/display/tests`, 9 tests): the QR encoder after ISO/IEC 18004: Reed-Solomon over GF(256)
(the standard's `HELLO WORLD` vector), block interleaving, format and version BCH codes, the eight masks with the four penalty rules,
the capacity tables of versions 1 to 9 at every level, and a read-back of every mask. Drawn and running in the scenario runner
(`scenarios/packages/display.jsonl`): the tree with its expanded and collapsed items (a collapsed item's children are left out with
`sdk_hide`) and its selected item (the tree hands `sdk_text_hash` of `selection` down to its items), item hover, pressed and keyboard
focus, the timeline with its variants and pending tail, and the QR symbol as runs of dark modules.

The QRCode reads its `value` through `display_read_text` (`packages/display/src/sdk_next.c`, over `sdk_text_byte` from #259).

Also needed: ArrowUp/ArrowDown moves between tree items. The tree's guide `lines`
(a rail under each open item with a tick to each child) and the timeline's `alternate` mode (the rail in the middle, items on
alternating sides, the start-side ones end-aligned) draw (`scenarios/packages/display_modes.jsonl`).

## Window and size

The package uses 3,312 bytes of its 4 KiB window, most of it the encoder's codeword buffers and the symbol (2,217 bytes owned);
5,393 bytes gzipped against the 22,528 budget.

## Keyboard reach (#44)

`scenarios/packages/display_reach.jsonl` covers:

- Every visible TreeItem takes Tab, and a collapsed folder's children leave the Tab order.
- ArrowRight expands a folder and ArrowLeft collapses it; `scenarios/packages/display_tree.jsonl` walks a three-level tree with Down, Up, Right, Left, Home and End and picks items with Enter.

Enter, Space or a release inside the row selects: the item writes its `key` into the Tree's bound `selection` with `sdk_write_to` (#237) and sends the Tree's `action`; the Tree draws the item with that key selected (`scenarios/packages/display_reach.jsonl` checks `/picked`). A press that is cancelled selects nothing. 
