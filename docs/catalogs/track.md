# The `track` catalog

*Ticket #1700 · catalog id `io.github.simplesoftwareorg.jui.track.v1` · schema [`catalogs/track/catalog.json`](../../catalogs/track/catalog.json)
· package [`packages/track`](../../packages/track)*

Where the time went and where the work stands: named bars over time, and rows that go through steps.

**Today every part is a stub** that draws its `label` as text and nothing else ([work.md](work.md) says more, also how long a
[reference to a field of a row](work.md#reading-the-fields-of-a-row) holds). The properties in full stand in the schema.

## Tones and signs

As in [work.md](work.md#tones-and-signs).

## Parts

### Spans

A stub, filled by #1717. Scenario: `scenarios/packages/track_spans.jsonl`.

Named bars over time, on rows with names at the left. Properties, in the order of the schema: `rows`, `bars`, `from`, `to`, `unit`, `now`,
`selection`, `label`, `action`.

### StepMap

A stub, filled by #1727. Scenario: `scenarios/packages/track_step_map.jsonl`.

One row for each request and one column for each step. Properties, in the order of the schema: `steps`, `rows`, `marks`, `links`,
`selection`, `label`, `action`, `toggleAction`.
