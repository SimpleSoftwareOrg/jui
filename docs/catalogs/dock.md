# The `dock` catalog

*Ticket #1389 · catalog id `io.github.simplesoftwareorg.jui.dock.v1` · schema [`catalogs/dock/catalog.json`](../../catalogs/dock/catalog.json)
· package [`packages/dock`](../../packages/dock)*

Panels beside each other and behind each other, placed by one short text. The agent writes the text; the package reads it and places the
panels. Nothing can be dragged and no tab can be chosen yet: the text is the only thing that moves a panel.

## Components

| Component | Properties (slot order) | Children | Behaviour |
|---|---|---|---|
| `Dock` | `layout` (the text below), `change` (event, not sent yet), `tabs` (1 to 16 of `value` and `title`), `words` (not read yet), `action` (not sent yet) | a `DockMark`, then one content per tab, in the order of `tabs` | the groups of the layout, 12 px apart, each with a strip of titles and the content of its open tab. Role `group`; every title of the strips is announced as a text |
| `DockMark` | none | none | draws nothing: it stands for the mark a dragged tab will show |

Both take `weight`.

## The layout text

```
row(600:tabs(runs,alarms*),400:column(300:tabs(log),700:tabs(cost)))
```

- `tabs(a,b*)` is a group. The names are the `value`s of `tabs`; the star marks the open tab; without one the first is open
  (a star on the first is not allowed: there is one way to write each layout).
- `row(share:part,share:part)` puts parts side by side, `column(...)` one below the other. A part is a group or another split. The shares
  of a split are whole numbers from 1 to 999 and add up to 1,000. A split has at least two parts and none of its own direction.
- At most 512 bytes, 8 groups, 12 names, 8 of them in one group, 7 splits and four splits inside each other. No spaces.
- `packages/dock/tests/layouts.txt` holds the good and the bad texts. The same file is used by other readers of this text, so that all of
  them agree; a change goes to all.

What the package does with a text:

- **Least sizes first.** Every group gets 200 by 120 px, a split what its parts need, and the shares deal out what is left. So a share of
  50 at 1,280 px still shows a panel one can read. When the least sizes do not fit, all give way in proportion.
- **A name nobody knows is left out**, and so is a group with no name left: its neighbours take its place. A tab that the text does not
  name is hidden.
- **A text that cannot be read** shows all tabs as one group, so that nothing is lost.
- A content keeps its state when the text moves it, also while it is hidden: a List is where it was scrolled to.

## What the agent has to do

- **Give the Dock a height**: a `weight` in a Column that fills the page. In a place without a height it is 480 px high, or as high as its
  least sizes need.
- **Give it contents that scroll and clip themselves**: a `List`, a `DataGrid`, a `LogView`. A content gets exactly the space of its group
  and the Dock scrolls nothing. A Column that is higher than its group is cut at the edge of the Dock only, so it would lie on the group
  below.
- Keep the titles short: titles that do not fit are cut to the same width.

## Scenarios

- `scenarios/packages/dock.jsonl`: two groups, a new text that moves a panel and has a name nobody knows, a text that cannot be read.
- `scenarios/packages/dock_nested.jsonl`: four groups in nested splits with a DataGrid, two Lists and a LogView.
- `scenarios/packages/dock_scroll.jsonl`: 30 lines in a group 300 px high, scrolled to the end, moved, hidden and shown again.
