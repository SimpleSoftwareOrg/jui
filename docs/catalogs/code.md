# The `code` catalog

*Ticket #1700 · catalog id `io.github.simplesoftwareorg.jui.code.v1` · schema [`catalogs/code/catalog.json`](../../catalogs/code/catalog.json)
· package [`packages/code`](../../packages/code)*

What changed in a file, line by line.

**Today every part is a stub** that draws its `label` as text and nothing else ([work.md](work.md) says more, also how long a
[reference to a field of a row](work.md#reading-the-fields-of-a-row) holds). The properties in full stand in the schema.

## Parts

### DiffView

A stub, filled by #1716. Scenario: `scenarios/packages/code_diff_view.jsonl`.

The lines of a change with their old and new numbers. Properties, in the order of the schema: `rows`, `remarks`, `selection`, `columns`,
`label`, `action`, `foldAction`.
