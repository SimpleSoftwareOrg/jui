# The `mark` catalog

*Ticket #1700 · catalog id `io.github.simplesoftwareorg.jui.mark.v1` · schema [`catalogs/mark/catalog.json`](../../catalogs/mark/catalog.json)
· package [`packages/mark`](../../packages/mark)*

Look at a page or a picture and say what is wrong where, and see two of them together.

**Today every part is a stub** that draws its `label` as text and, below it, what is inside ([work.md](work.md) says more, also how long a
[reference to a field of a row](work.md#reading-the-fields-of-a-row) holds). The properties in full stand in the schema.

## Tones and signs

As in [work.md](work.md#tones-and-signs).

## Parts

### MarkLayer

A stub, filled by #1718. Scenario: `scenarios/packages/mark_mark_layer.jsonl`.

A layer over one child in which a press sets a place, with numbered marks. Properties, in the order of the schema: `child`, `width`, `on`,
`marks`, `place`, `label`, `words`, `action`. The stub draws its `label` and, below it, what is inside.

### Compare

A stub, filled by #1719. Scenario: `scenarios/packages/mark_compare.jsonl`.

Two things side by side, or one of them with a switch where there is no room. Properties, in the order of the schema: `children`,
`labels`, `shown`, `label`. The stub draws its `label` and, below it, what is inside.
