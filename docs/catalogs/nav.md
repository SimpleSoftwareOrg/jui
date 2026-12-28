# The `nav` catalog

*Ticket #39 · catalog id `io.github.simplesoftwareorg.jui.nav.v1` · schema [`catalogs/nav/catalog.json`](../../catalogs/nav/catalog.json) ·
package [`packages/nav`](../../packages/nav) · plan §5, milestone 0.3*

A2UI has no routing, page stack or back button. The `nav` catalog adds them as components and two client-side functions, with the
state in the surface data model: `sendDataModel`, the agent and replay see the route and the back stack like any other value.

## Data model

| Path (convention) | Type | Who writes it |
|---|---|---|
| `/nav/route` | string | the agent (deep link, redirect) or `navigate` / `back` |
| `/nav/stack` | array of strings, oldest first | `navigate` pushes the route it leaves; `back` pops |

A deep link is an agent message that writes `/nav/route` (and, if wanted, `/nav/stack`). System back (Android) and browser history
(web) arrive as input records and call `back`; at an empty stack they fall through to the platform.

## Components

| Component | Properties (slot order) | Children | Behaviour |
|---|---|---|---|
| `NavHost` | `route`, `routes`, `stack` | one page per route | shows the child whose entry in `routes` equals `route` (the first for an unknown route); the others are not laid out |
| `NavItem` | `label`, `icon`, `route`, `badge`, `action`, `mark`, `foot` | — | a destination: icon (one of the 59 Basic catalog icon names or `localBar`, #1728) over label in a bar or rail; in a Drawer a row (icon, gap, label, `badge` at the end, #730); current while the enclosing bar, rail or drawer has its route; `badge` is a pill whose lower start corner is the icon's centre, and icon and badge grow with the text (#1904); `mark` (`none`, `warning`, `error`, also from a path): with `warning` and a `badge` the count is drawn in the warning tone without the red pill (right edge at the pill's place in a Drawer; beside the icon in a bar or rail, clear of its strokes), without a badge the `warning` sign is drawn; `error` draws the `error` sign (keeping the red pill beside it if there is a `badge`); an unknown word draws the plain entry; a screen reader hears `"<badge>, needs you"`, `"needs you"`, `"trouble"` or `"<badge>, trouble"`; `foot` puts the item at the lower end of a Drawer or NavigationRail that has room to spare (in order, following the others when low; write such items last in `children`, because Tab goes in that order; ignored by a NavBar); a tap, Enter or Space navigates to its route (unless it is already current) and sends `action` if it has one |
| `NavBar` | `route` | NavItems | bottom bar of touch layouts: the items share its width in equal parts of at most 168 px (the group centred when that leaves room), and the whole part is the item's target; each centres icon and label. When a label does not fit its part and every entry has an icon, only the chosen entry shows its word, under its icon and over the room of its neighbours, so no entry moves when another is chosen; the others keep icon, name for a screen reader and marks. Whether a label fits is judged at the weight of a chosen one. A count or sign that has no room beside a centred icon moves the icon towards the start and stays inside its part. In a bar with an entry without an icon a label that is too long ends in "…" |
| `NavigationRail` | `route` | NavItems | a narrow column of items (80 px) |
| `Drawer` | `route`, `variant`, `open`, `dense`, `note` | NavItems, Text, Divider | a 256 px column, its first child one `padding` token below the top edge; `dense` makes each entry one `control_height` high and half a `gap` apart, keeping a whole `gap` above a Text; `note` is one quiet `caption` line below the foot entries (or at the lower end alone without foot entries), aligned with the entries' words, at most two lines ending in "…", drawn as written (a heading mark like `"## "` stays literal) and told whole to a screen reader after the last entry; empty or missing leaves the Drawer unchanged; `modal` shows only while `open`, as a modal overlay panel at the start edge over a scrim (Tab stays inside), and writes `open` false when Escape, a press on the scrim or the choice of one of its NavItems closes it; entries that are higher than the window scroll, from the top each time it opens (#930, `scenarios/packages/nav_high_drawer.jsonl`) |
| `Breadcrumb` | `separator` | the levels, root first | a row with a slash or chevron between levels; the words of the earlier levels are grey (`sdk_style_quiet`, as in Ant; Material has no Breadcrumb), the last is the current page, in the colour of text, and carries the `current` flag (`sdk_a11y_child_state`, #728). Levels and separators that do not fit wrap onto the next line, each level kept whole (a level wider than the Breadcrumb is cut to its width), as Ant's wrapping list does (#790) |
| `Steps` | `current`, `direction`, `status` | one Text per step | numbered markers joined by a connector line before the titles: done steps show a tick, the current one is filled with its number (a cross in the error style with `status: error`), later ones show their number muted; the current step's node carries `current`, and `invalid` with `status: error` (#728). A screen reader hears each step as an item with its place ("2 of 4", #1641); the tick of a done step is told as "Done" after its title, and an `accessibility.description` of the step's Text says it in the words of the page instead (#1944). Horizontal steps that do not fit the width wrap onto the next row, each step kept whole (a step wider than the Steps is cut to its width); vertical steps stack as before (#825) |
| `ListDetail` | `chosen`, `listWidth` | list, detail, optional empty state | from 900 px of its own width, shows list (`listWidth`, default 384, held between 240 and 560, scaled with body text up to half the width), a `sdk_box_divider` line of border width with `card_padding` of empty room on each side and none added at the outer edges, and detail (or the third child while `chosen` is empty; the other is hidden with `sdk_hide`); each pane scrolls on its own where the part has a given height: as the root, or with `weight` in a Column that has one (`Row > Column (weight 1) > ListDetail (weight 1)` beside a rail); elsewhere the page scrolls as a whole. Below 900 px, shows only the list while `chosen` is empty or the detail while `chosen` is set, never the third child; when `chosen` is a path, Escape clears it and the list returns (from a control inside the part, or while nothing has focus); the back button of Android does the same unless a NavHost has a step to go back, which it takes first. Without a given width there is one pane. The detail keeps its scroll place from row to row: give what scrolls in it another id per row if each row shall start at the top. It makes no entry in the browser's history: where each detail has an address of its own, write `chosen` as plain text with the page of that address, let a row open the address, and back, reload and a sent link work by themselves. At 900 px and wider with `chosen` set, the row of a borderless Button in a template whose item `id` equals `chosen` is drawn as current (`sdk_box_mark`, `sdk_a11y_current`), and a row of the detail with the same `id` is marked too |

Every component also takes `weight` (slot 7), as Basic's do.

## Functions

| Function | Arguments | Effect |
|---|---|---|
| `navigate` | `route`, `replace` (default false) | pushes `/nav/route` on `/nav/stack` (unless `replace`), then writes `route` to it |
| `back` | — | pops `/nav/stack` into `/nav/route`; nothing at an empty stack |

Both run in the renderer, so navigation needs no round trip; an agent that wants to know listens with `sendDataModel` or gives the
NavItem an `action` event instead.

## Keyboard and accessibility

NavItems are focus targets in reading order; Enter and Space activate them. Breadcrumb levels are the children's own controls
(Buttons). Bars, rails and drawers report the group role, NavItems the button role with their label as name.

## Status

The package builds for the web and natively, registers with the core, and runs in the scenario runner
(`scenarios/packages/nav*.jsonl`, goldens in every theme and density of the matrix):

- `NavHost` lays out the page whose `routes` entry equals `route` (`sdk_text_hash`) and leaves the others out (`sdk_hide`);
- `NavigationRail` is 80 px wide, and four times the caption's size when the text is larger (104 px in Ant at 200 %, #972); a label that is still too long ends in "…";
- A `weight` on a NavItem has no effect in a NavBar: the items get equal parts.
- `NavBar`, `NavigationRail` and `Drawer` mark the NavItem of their `route` as current (`aria-current`; #1474, after antd's Menu and Material 3's navigation bar, rail and drawer: in a bar or rail
  the icon and word in the primary colour in Ant, a pill around the icon and the word in the text colour in Material and `work`, and in a bar the word semibold in every theme; in a Drawer a rounded ground) and report the
  navigation role (while an open modal `Drawer` reports the dialog role, named "Navigation" when it has no `accessibility.label`, and a closed one leaves its items out);
- `NavItem` draws hover, pressed and keyboard focus; activated, it navigates to its route the way `navigate` does and sends its `action`.
  It writes the path its NavBar, NavigationRail or Drawer reads: bound to another path than `/nav/route`, that path alone changes, without a
  back stack (#1197; `scenarios/packages/nav_own_path.jsonl`). The functions `navigate` and `back` always work on `/nav/route` and `/nav/stack`;
- `navigate` and `back` are the package's functions (#188): a Basic Button whose action is `{"functionCall": {"@call": "back",
  "catalogId": "io.github.simplesoftwareorg.jui.nav.v1"}}` pops the stack with no round trip (`scenarios/packages/nav_host.jsonl`);
- system back: the platform's back button arrives as Escape; an Escape that bubbles out of the shown page reaches the `NavHost`, which
  does what `back` does and keeps the key only when the stack had a route (`scenarios/packages/nav_deeplink.jsonl`, which also opens
  a deep link: the first data model's `/nav/route` and `/nav/stack`). With nothing focused and no overlay open the NavHost takes the
  Escape too: it names itself with `sdk_escape_target` in `paint` (core #310; `scenarios/packages/nav_back_unfocused.jsonl`);
- coming back to a page, the control that opened the other page has the focus again, before any Tab. Its row is gone: the row in its place, else
  the one before, else the list itself, where Enter does nothing. The last eight pages are kept, fewer while dialogs are open (#1562; `scenarios/packages/nav_focus_back.jsonl`);
- `Breadcrumb` (navigation role) and `Steps` are complete; Breadcrumb levels are the children's own Buttons, so they take keys.

SDK additions this catalog needs (core lane, `core/sdk`):

| Addition | For |
|---|---|
| events outside a component (a press beside an open modal Drawer, Escape) | Drawer dismissal |
| browser history as `back` (platform lane) | system back (#40) on the web |

## Keyboard reach (#44)

`scenarios/packages/nav_reach.jsonl` covers these components:

- NavItems in a NavigationRail, a permanent Drawer and a NavBar;
- a Breadcrumb level and a Button whose action is `back`.

Each is reached by Tab in reading order, top to bottom and then start to end, and Shift+Tab goes back. Enter or Space navigates and keeps the back stack.
