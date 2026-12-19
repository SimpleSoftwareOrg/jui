# The `edit` catalog

*Ticket #127 · catalog id `io.github.simplesoftwareorg.jui.edit.v1` · schema [`catalogs/edit/catalog.json`](../../catalogs/edit/catalog.json)
· package [`packages/edit`](../../packages/edit)*

Client-side undo and redo of the user's own edits on a surface: text typed in fields and values set by controls. The history is the
core's (#127, [sdk.md](../sdk.md)): typing undoes a word at a time, and an agent update to a path clears it. Ctrl+Z, Ctrl+Shift+Z and
Ctrl+Y work without this catalog; it adds controls for touch screens and for discoverability.

## Functions

| Function | Arguments | What it does |
|---|---|---|
| `undo` | none | `sdk_undo` on the calling component's surface, only when `sdk_history` says there is something to undo |
| `redo` | none | `sdk_redo` likewise |

A Basic Button can use either as its `action`: `{"functionCall": {"@call": "undo", "catalogId": "io.github.simplesoftwareorg.jui.edit.v1"}}`.

## Components

| Component | Properties (slot order) | Children | Behaviour |
|---|---|---|---|
| `HistoryButton` | `direction` (`undo`, `redo`) | `child`, its label (a Text or an Icon) | a button that undoes or redoes on a tap, Enter or Space; while `sdk_history` reports nothing to undo (redo), it is drawn disabled, announced disabled and is not a focus or hit target |

## Scenario

`scenarios/packages/edit.jsonl` covers these steps:

1. Both buttons start disabled.
2. After typing, Undo is enabled.
3. Two taps on Undo step back a word at a time.
4. Redo steps forward again.
5. A Basic Button whose action is the `redo` function finishes the redo.
