# The `pos` catalog

*Ticket #69 · catalog id `io.github.simplesoftwareorg.jui.pos.v1` · schema [`catalogs/pos/catalog.json`](../../catalogs/pos/catalog.json)
· package [`packages/pos`](../../packages/pos) · plan §5, milestone 0.6*

Touch-first till components. Business rules stay in the agent: tiles and lines show the strings it sends (prices through
`formatMinorUnits`, or `formatCurrency` for amounts such as 4.5), the package only types numbers and steps quantities in the data model.

## Components

| Component | Properties (slot order) | Children | Behaviour |
|---|---|---|---|
| `Keypad` | `value`, `keys`, `max`, `action`, `label`, `currency`, `locale` | none | a readout of `value` (end-aligned, `label` as its caption, #333; with `currency` an amount in minor units, 5000 as €50.00, written and read as a `MoneyInput` of the same `locale` does, #1563) over a 3 by 4 grid in calculator order (7 8 9, 4 5 6, 1 2 3, 00 0 delete) over a full-width OK key; a digit appends to `value`, `00` appends two zeros, delete drops the last digit (and repeats while held: after 500 ms, then every 150 ms, as one undo step), nothing passes `max`; an amount below zero counts as nothing typed yet; OK and Enter send `action`; typed digits and Backspace work as the keys; focused, it is a key editor (`sdk_key_editor`, `sdk_editor_number`), so a phone shows the number keyboard; [read-only without a path](basic.md#an-input-without-a-path) |
| `ProductGrid` | `columns` | ProductTiles | tiles in `columns` equal columns (3 by default), fewer when a tile would be narrower than four body font sizes (large text on a narrow screen, #680), rows as tall as the tallest tile |
| `ProductTile` | `label`, `price`, `icon`, `badge`, `disabled`, `action` | none | a button: icon (one of the 59 Basic catalog icon names or `localBar`, #1728), name and price, each on one line ending in an ellipsis when it does not fit (the accessible name keeps the whole name); `badge` in a pill in the corner; a tap, Enter or Space sends `action`; `disabled` dims it and takes no input |
| `CartLine` | `label`, `quantity`, `price`, `note`, `min`, `action` | none | minus, the quantity, plus, then the name with its note and the line price at the end (below the name and note when they do not fit beside it, #679; when the room beside the stepper is under 96 px or narrower than the price and the name or price does not fit there, the name and note span the full width above the stepper and the price sits at the end of the stepper's line when it fits with a gap or on a line below it, #1586; name and note end in an ellipsis when they do not fit); minus and plus repeat while held (after 600 ms, then every 200 ms, sending `action` once when released as one undo step); minus and plus (and ArrowDown, ArrowUp) write `quantity` within `min` and send `action`; [read-only without a path](basic.md#an-input-without-a-path) in `quantity`: minus and plus are drawn off and send nothing |

Every component also takes `weight`. `keys` carries the twelve key labels so the agent sends the user's digits; the delete key
draws the back arrow whatever its label.

What the Keypad writes is an integer, for money in minor units. `formatMinorUnits(value, currency)` shows it in a Text, a tile's or a line's
`price` ([form.md](form.md)):

```json
{"@call": "formatMinorUnits", "catalogId": "io.github.simplesoftwareorg.jui.pos.v1", "args": {"value": {"@path": "/tendered"}, "currency": "EUR"}}
```

## Status

Done and running in the scenario runner (`scenarios/packages/pos.jsonl`, Material and Ant goldens): the grid with a badge and a
disabled tile, cart lines stepping their quantities by key, the keypad typing an amount with digits, Backspace and Enter. Tested
natively (`packages/pos/tests`, 6 tests): digit, double-zero and delete arithmetic against the limit, and the grid's rows and cells.

SDK additions that would help (core lane): a package constant text (`sdk_literal(text)`, a reference like `sdk_model`) so the Keypad
draws its digits without `keys`; a pressed key per region of one node (the keypad tracks its pressed key itself; the hovered
key it reads with `sdk_hover_point`, as the CartLine reads its stepper); a dimmed caption style for a disabled tile's price.

## Window and size

2,154 bytes gzipped against the 14,336 budget; 1,136 bytes of its 2 KiB window used (the 1 KiB stack and 108 bytes of data).

## Keyboard reach (#44)

`scenarios/packages/pos_reach.jsonl` covers:

- ProductTiles take Tab and Enter or Space, and a disabled tile is skipped.
- A CartLine steps with ArrowUp and ArrowDown.
- `quantity` and the Keypad's `value` hold up to 2^31 - 1. With anything else at the path, a text, a list or a larger number, both are read-only and the agent is told
  (#1543); a larger number is shown as it is, and the Keypad shows "–" for what is no number up to 2^53 - 1.
- The Keypad takes digits, Backspace and Enter.
