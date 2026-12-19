# The `overlay` catalog

*Tickets #43 and #133 · catalog id `io.github.simplesoftwareorg.jui.overlay.v1` · schema
[`catalogs/overlay/catalog.json`](../../catalogs/overlay/catalog.json) · package [`packages/overlay`](../../packages/overlay) · plan §5,
milestone 0.3, J20*

A2UI v1.0 Basic has a `Modal` and nothing else above the page. The `overlay` catalog adds the usual overlays and context menus. Every
overlay that the user can dismiss keeps its `open` state in the surface data model, so the agent sets it to show the overlay and the
renderer writes `false` when the user closes it (the agent sees that with `sendDataModel` or an action).

## Components

| Component | Properties (slot order) | Children | Behaviour |
|---|---|---|---|
| `Dialog` | `title`, `open`, `persistent` | the body, then the action Buttons | modal card, at most 480 px wide, actions right-aligned; Escape and a press on the scrim close it unless `persistent` |
| `Sheet` | `title`, `open`, `side` | the content | modal panel from the bottom edge (touch) or the end edge (360 px); Escape closes it |
| `Popover` | `open`, `placement` | the anchor, then the content | non-modal panel next to the anchor; a press on the anchor toggles it, Escape and a press outside close it |
| `Tooltip` | `text`, `placement` | `child`: the anchor | a short tip on hover, keyboard focus and long press; it is also the anchor's accessible description |
| `Toast` | `message`, `variant`, `open`, `duration`, `actionLabel`, `action` | none | a passing notice with a variant icon (info, success, warning, error) and one optional action; closes after `duration` ms (0 keeps it), paused while hovered or focused |
| `Menu` | `open`, `placement` | the anchor, then MenuItems and Dividers | a list of actions next to the anchor; a choice, Escape or a press outside closes it |
| `MenuItem` | `label`, `icon`, `shortcut`, `destructive`, `action` | none | icon, label and a shortcut hint at the end; choosing it runs `action` and closes the menu |
| `ContextMenu` (#133) | none | the target, then MenuItems and Dividers | right click, the context-menu key, Shift+F10 or a long press on the target opens the menu at the pointer (at the target for the keyboard) |

Every component also takes `weight` (slot 7), as Basic's do. Anchors and items are ordinary children (`children` lists, `child` for
Tooltip), so the protocol needs nothing new to carry them. The catalog has no functions.

## Stacking, focus and dismissal

Overlays stack in the order they open, on three layers above the page: modal (Dialog, Sheet), anchored (Popover, Menu, ContextMenu,
Tooltip) and toast. The top modal overlay traps focus (Tab and Shift+Tab cycle inside it) and dims the page with a scrim; closing an
overlay returns focus to the control that opened it. Anchored overlays flip to the other side of the anchor when there is no room.
The number of open overlays is capped (a fixed stack in the core, like every other pool); opening one more closes the oldest
non-modal overlay.

## Keyboard and accessibility

Dialog and Sheet report the dialog role with their title as name; Menu and ContextMenu the menu role, MenuItems the menuitem role;
Toast is a polite live region (assertive for `error`). In a menu, Up and Down move between items, Home and End go to the ends, Enter
and Space choose, Escape closes and returns focus.

## Status

The package builds for the web and natively, registers with the core and draws with the SDK of today. Overlays are drawn where their
node is laid out (in the flow, open overlays take their size, closed ones take none and hide their children); anchored panels are drawn
next to the anchor outside the node's box. What waits for the SDK is stubbed in one file, `packages/overlay/src/sdk_next.c`, each stub
named after the call it becomes:

| Stub | SDK addition (core lane) | For |
|---|---|---|
| `overlay_layer(node, layer)` | `sdk_overlay(node, layer)`: lift the node's subtree to an overlay layer, placed against the viewport, drawn and hit-tested above the page, with a scrim for the modal layer; a fixed overlay stack with a cap | every overlay |
| `overlay_trap(node)` | `sdk_focus_scope(node, trap)` and focus return to the opener when the scope closes | Dialog, Sheet, menus |
| `overlay_escape(kind, argument)` | `sdk_key_escape` (and the platform's back button as Escape) | dismissal |
| `overlay_context(kind, argument)` | an `sdk_event_context` event at a point: right button, context-menu key, Shift+F10, long press (the core's gesture timing) | ContextMenu |
| `overlay_elapsed(node)` | a frame clock and a wake-up: `sdk_now_ms()` and `sdk_wake_after(node, ms)` | Toast `duration`, Tooltip delay |

Since #183 the package uses `sdk_hide` for closed overlays, `sdk_hovered`/`sdk_pressed`/`sdk_focus_visible` for MenuItem states and
the Tooltip (shown while its anchor is hovered or has keyboard focus), and the roles dialog (Dialog, Sheet), menu, menuitem, tooltip,
status and alert (an error Toast). `scenarios/packages/overlay.jsonl` runs in the scenario runner. Also needed, without a stub: events
of a child reaching its parent when the child does not take them (a press on a Popover's or Menu's anchor), `sdk_parent(node)` or a close
request from a MenuItem to its menu, an accessible description (`sdk_a11y_description(node, slot)`, Tooltip), and an error colour
(`sdk_style_error` or a token) for destructive items and error toasts. Until then a destructive item is drawn in the strong style and
warning and error toasts share the error icon.
