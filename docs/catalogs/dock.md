# The `dock` catalog

*Tickets #1389, #1390 · catalog id `io.github.simplesoftwareorg.jui.dock.v1` · schema [`catalogs/dock/catalog.json`](../../catalogs/dock/catalog.json)
· package [`packages/dock`](../../packages/dock)*

Panels beside each other and behind each other, placed by one short text. The agent writes the text; the package reads it and places the
panels. A person opens the tabs. Nothing can be dragged yet: the text is the only thing that moves a panel.

## Components

| Component | Properties (slot order) | Children | Behaviour |
|---|---|---|---|
| `Dock` | `layout` (the text below), `change` (written: what the person has just done), `tabs` (1 to 16 of `value` and `title`), `words` (not read yet), `action` (sent after `change`) | a `DockMark`, then one content per tab, in the order of `tabs` | the groups of the layout, 12 px apart, each with a strip of tabs and the content of its open tab. Role `tablist`, named by `@accessibility`; every tab is a `tab` with its title and its selected state |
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

- **Least sizes first.** Every group gets 200 by 120 px (more height where its rows of tabs need it, as with large text), a split what its
  parts need, and the shares deal out what is left. So a share of 50 at 1,280 px still shows a panel one can read.
- **One stack** when the Dock is narrower than 600 px or the least sizes do not fit together: all tabs in reading order, wrapped into rows,
  and one panel below. The text stays as it is; with more room the groups are back.
- **A name nobody knows is left out**, and so is a group with no name left: its neighbours take its place. A tab that the text does not
  name is hidden.
- **A text that cannot be read** shows all tabs as one group, so that nothing is lost.
- A content keeps its state when the text moves it, also while it is hidden: a List is where it was scrolled to.

## Tabs

- **Opening.** A press opens a tab, by mouse, by finger or by assistive technology (`activate` on the tab). A press by a finger means what
  stood there 200 ms before (#1284), so a text that arrives meanwhile does not put another tab under it. The pressed tab, the marked tab and
  the tab opened last are known by their `value`, not by their place: the tab that was pressed opens, also when `tabs` changes before the lift.
- **What the program hears.** Opening a tab writes the line `open NAME` into the text bound to `change` and then sends `action`, whichever way it
  was opened. The panel is shown at once and waits for no answer, so the program learns which panels need contents. Nothing is written or
  sent for a tab that is open already, for a tab that a new text opens, or when the Dock becomes a stack or groups again.
- **Keyboard.** The whole Dock is one Tab stop; the next one is in the first panel. Left and Right only move the mark, the focus ring, through
  all tabs in reading order, from group to group: passing five tabs loads no panel. Enter or Space opens the marked tab. The mark stands on
  the open tab until an arrow moves it, stays on its tab when a new text moves that tab, and goes back to the open one when the text
  leaves the tab out or a tab is opened. A key that a panel does not use is not taken by the Dock.
- **Which tab is open.** The tab a person opened stays open, also when a new text moves it or its neighbours. The star counts in a group
  where nobody has opened a tab, where two opened tabs meet, and for a panel that the text before did not hold. A panel that the text leaves
  out is forgotten. What a person opened belongs to the `value` of the tab: tabs that come, go or change places in `tabs` move it nowhere,
  and when the `value` itself is gone, its group shows the star or its first tab again. In the stack the tab opened last is in front. The
  core keeps this with the `Dock` as words of its own (`sdk_set_word`), the names as 32-bit hashes of their values, so replay and snapshots
  hold it. Four Docks on a page can keep it, from the first tab a person opens or as soon as they are a stack; a fifth keeps
  only the tab opened last, its other groups show their stars, and the agent is told once. Each item of a List counts as a Dock of its own.
  A Dock or an item off the page can lose its place when a fifth needs one.
  Moving the mark changes none of it.
- **Width.** Tabs of a group that do not fit shrink to a common width and their titles are cut; none becomes narrower than a control is high
  (44 px at touch density). Where that is not enough, the strip gets more rows. The rows of a stack keep whole titles as long as they take
  at most half of its height. A screen reader gets the whole title. Showing a cut one in full under the pointer is #873.

Not decided yet (#982, #995): the role `tablist` is on the whole Dock, as Basic's Tabs has it today, so the contents lie inside it, and the
tabs come after the contents in the accessibility tree.

## What the agent has to do

- **Bind `change` and give `action` its path**, and fill the panel when the action comes:
  `"change": {"@path": "/dock/change"}, "action": {"event": {"name": "layout.change", "context": {"change": {"@path": "/dock/change"}}}}`.
  Leave out of the `context` what changes together with the layout. The core sends no action whose context has changed in the last 200 ms
  ([sdk.md](../sdk.md), #1334): the tab does not open then, the text at `change` goes back to what it was, the person reads "Not sent: the page
  has just changed" and presses again. The text at `change` counts as well, so the agent reads it and leaves the writing to the Dock. A new
  `layout` alone stops no press. With an agent that writes ten times a second, measured from 20 moments between two writes:

  | The agent writes | A press on a tab |
  |---|---|
  | another path, or the `change` or `layout` of another item of a List | the first one is sent, 20 of 20 |
  | this Dock's own `layout` | the first one is sent, 20 of 20 |
  | this Dock's own `change` | the first one is refused, 20 of 20; the next one 0.6 s or more after it is sent |

  Take the opening from the `context` of the action, not from the text at `change` read later: Ctrl+Z sets that text back and leaves the tab
  open (#1753).
- **Give the Dock a height**: a `weight` in a Column that fills the page. In a place without a height it is 480 px high, or as high as its
  least sizes need.
- **Give it contents that scroll and clip themselves**: a `List`, a `DataGrid`, a `LogView`. A content gets exactly the space of its group
  and the Dock scrolls nothing. A Column that is higher than its group is cut at the edge of the Dock only, so it would lie on the group
  below.
- **Give it a name**: `"@accessibility": {"label": "Panels"}`, as every control without a text of its own.
- **Values must be different**: nothing reports two tabs with the same `value`, and a press on the second opens the first.
- **Change `tabs` and `children` together**, in any order of the tabs: the Dock takes the content of a tab by its place, one child per tab
  after the mark. `children` holds exactly one id more than `tabs` has entries, and each id must exist as a component. An id left out moves
  the contents after it to the wrong tabs, and nothing reports it (#1770); an id whose component has not come yet shows an empty panel. To
  close a panel for a while, leave its name out of the text: a tab that leaves `tabs` is forgotten, one that keeps its entry is not.
- Keep the titles short: titles that do not fit are cut to the same width.

## Scenarios

- `scenarios/packages/dock.jsonl`: two groups, a new text that moves a panel and has a name nobody knows, a text that cannot be read.
- `scenarios/packages/dock_nested.jsonl`: four groups in nested splits with a DataGrid, two Lists and a LogView.
- `scenarios/packages/dock_scroll.jsonl`: 30 lines in a group 300 px high, scrolled to the end, moved, hidden and shown again.
- `scenarios/packages/dock_tabs.jsonl`: opening tabs, and which one is open after each new text.
- `scenarios/packages/dock_keys.jsonl`: 12 tabs, one Tab stop, the arrow keys that move the mark, Enter and Space, and Page Down inside a panel.
- `scenarios/packages/dock_open.jsonl`: what is written and sent when a tab is opened, and when nothing is.
- `scenarios/packages/dock_stack.jsonl`: the stack on a phone, the groups from 600 px on, and back.
- `scenarios/packages/dock_finger.jsonl`: a finger that scrolls a List, and one that comes down right after a new text.
- `scenarios/packages/dock_pressed_moves.jsonl`, `dock_pressed_moves_touch.jsonl`: a tab in front of all tabs comes together with the lift.
- `scenarios/packages/dock_tabs_change.jsonl`, `dock_tabs_change_narrow.jsonl`: `tabs` changes and the layout text does not, wide and as a stack.
- `scenarios/packages/dock_left_out.jsonl`, `dock_mark_gone.jsonl`, `dock_stack_star.jsonl`: a panel, or the mark, that the text leaves out and
  names again; a new panel with a star in one stack.
- `scenarios/packages/dock_held_back.jsonl`, `dock_held_back_touch.jsonl`, `dock_held_back_keys.jsonl`, `dock_held_back_reader.jsonl`: a press right
  after the agent wrote the text at `change`; `dock_held_back_undo.jsonl`: it leaves nothing to undo.
- `scenarios/packages/dock_two.jsonl`, `dock_five.jsonl`: several Docks on a page keep their opened tabs apart; the fifth keeps only the tab opened last.
- `scenarios/packages/dock_list.jsonl`, `dock_list_five.jsonl`: a Dock in each item of a List: items go, come and change places.
- `scenarios/packages/dock_narrow_tabs.jsonl`: long titles in narrow strips.
