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
| `NavItem` | `label`, `icon`, `route`, `badge`, `action` | — | a destination: icon over label; selected while the enclosing bar, rail or drawer has its route; a press runs `action`, or `navigate` with its route |
| `NavBar` | `route` | NavItems | bottom bar of touch layouts, items spread evenly |
| `NavigationRail` | `route` | NavItems | a narrow column of items (80 px) |
| `Drawer` | `route`, `variant`, `open` | NavItems, Text, Divider | a 256 px column; `modal` shows only while `open` and writes false when it closes |
| `Breadcrumb` | `separator` | the levels, root first | a row with a slash or chevron between levels; the last is the current page |
| `Steps` | `current`, `direction`, `status` | one Text per step | markers before the titles: done steps checked, the current one filled, later ones empty |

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
- `NavBar`, `NavigationRail` and `Drawer` mark the NavItem of their `route` as current (selection box, `aria-current`) and report the
  navigation role; a closed modal `Drawer` leaves its items out;
- `NavItem` draws hover, pressed and keyboard focus, and sends its `action` on a tap, Enter or Space;
- `Breadcrumb` (navigation role) and `Steps` are complete; Breadcrumb levels are the children's own Buttons, so they take keys.

SDK additions this catalog needs (core lane, `core/sdk`):

| Addition | For |
|---|---|
| events outside a component (a press beside an open modal Drawer, Escape) | Drawer dismissal |
| client-side functions from a package (`navigate`, `back`) with data-model writes (write a text, push and pop a list) | navigation without the agent |
| the accessibility state of a child set by its parent | the current Breadcrumb level and step |
