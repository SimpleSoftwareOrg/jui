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
| `ContextMenu` (#133) | none | the target, then MenuItems and Dividers | right click, the context-menu key, Shift+F10 or a long press on the target opens the menu at the pointer (at the target for the keyboard); the ContextMenu is no Tab stop of its own, so the target must take focus (a Button, a Card with an action) for the keyboard to reach it, and the menu keys bubble up from it |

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

The package uses the overlay SDK of core #196; nothing is stubbed (`sdk_next.c` is gone).

| Component | How it runs now |
|---|---|
| `Dialog`, `Sheet` | in `constrain` an open one lifts itself to the modal layer (`sdk_overlay(node, sdk_overlay_modal)`) and makes itself a trapping focus scope (`sdk_focus_scope(node, 1)`); a closed one hides its children. It is out of the page flow, gets the viewport, centres its card (Dialog, at most 480 px and a card padding from each edge) or docks its panel to the bottom or end edge (Sheet). Escape (`sdk_key_escape`, also the back button) and `sdk_event_dismiss` (a press on the scrim) write `open` false; a `persistent` Dialog takes both and stays. When it closes the core gives the focus back to the target that had it |
| `Popover` | its own target over the anchor's box: a press, Enter or Space on it (or on an anchor that does not use them: they bubble) toggles `open`; open, it lifts its content (child 1) to the anchored layer (`sdk_overlay(sdk_child(node, 1), sdk_overlay_anchored)`), places it next to the anchor and makes it a focus scope. Escape and `dismiss` (a press outside) close it. The content brings its own surface (a Basic `Card`) |
| `Menu`, `ContextMenu` | items stay in the page (below); the trigger is the node's own target over the anchor: a press, Enter, Space or ArrowDown opens a Menu, `sdk_event_context` (right press, long press, the menu key, Shift+F10) opens a ContextMenu at the point; the first item becomes a focus scope (the focus moves to it and back to the opener when the menu closes); ArrowDown and ArrowUp move the focus between the MenuItems with `sdk_focus_move` (Dividers skipped, wrapping at both ends), Home and End to the first and last; a MenuItem's `shortcut` text is its `sdk_shortcut` while its menu is open; Escape bubbles from an item to its menu and closes it; a MenuItem that is chosen sends its action and closes its menu through `sdk_parent`; the menu closes when the focus leaves it (a press outside, Tab away) |
| `Tooltip` | the tip shows while the anchor is hovered or has keyboard focus, above, below, at the start or the end; `sdk_a11y_description(node, text)` |
| `Toast` | lifts itself to the toast layer at the bottom centre of the viewport; `duration` runs on the frame clock (`sdk_now_ms`, a wake-up with `sdk_wake_after`) and restarts while the toast is hovered or focused; then it writes `open` false. `dismiss` (the stack is full) closes it; Escape is left to the overlays below. An error toast draws its icon in `sdk_style_error` and is an assertive live region, the others polite |
| `MenuItem` | a destructive item draws its label and icon in `sdk_style_error` |

**Menus and the overlay stack.** One `sdk_overlay` call lifts one node's subtree, and Menu and ContextMenu have no single node that
holds their items: the anchor is child 0 and the items are children 1 to n. Lifting the menu node would take the anchor out of the page
flow; lifting each item would spend one of the frame's 8 overlay slots per item (a ninth item is refused). So the items stay in the
page: their panel is drawn next to the anchor outside the node's box, under page content painted later and inside the page's clips,
and a press outside is noticed as the focus leaving the menu rather than as `sdk_event_dismiss`. The SDK addition that fixes this
(core lane):

| Addition | What |
|---|---|
| `sdk_overlay_children(node, first, layer)` | lift children `first`… of `node` as one overlay: one stack entry and one slot of the cap, ordered, hit-tested, dismissed (`sdk_event_dismiss` to `node`) and announced as one; `node` places them with `sdk_place` as today |
| a draw of the caller in that layer | the panel box behind the lifted children (Menu, ContextMenu, and a Popover whose content has no surface of its own) and a Tooltip's tip, e.g. `sdk_overlay_box(node, point, size, box)` drawn under the node's lifted overlay |

Also missing, without a workaround in the package: moving the focus from a package (`sdk_focus_move(node)`: ArrowUp/Down, Home and
End between items), flipping a panel that has no room (the viewport size in `constrain`/`paint` of a node that is not lifted), and the
anchor's own description (`sdk_a11y_description` describes the Tooltip node, not its anchor). A Basic `Button` anchor uses its presses
and Enter, so they do not reach a Popover or Menu around it: an anchor is a Text, an Icon or a Row; a Button anchor sends its own action.
`duration` reads 0 when absent (the schema's default is 4000), so an absent duration keeps the toast.

Scenarios (`scenarios/packages/`): `overlay.jsonl` (gallery: an open Menu, an error Toast, a Tooltip on hover, a Popover opened from
its anchor and closed by Escape and by a press outside), `overlay_dialog.jsonl` (open, Tab trapped, Escape, the focus back on the
opener, a press on the scrim, a bottom Sheet), `overlay_menu.jsonl` (open from the anchor, choose, Enter, Escape, a press outside),
`overlay_context.jsonl` (long press, choose, Escape) and `overlay_toast.jsonl` (expires on frame ticks). The scenario format has no
right button and no F10 or menu key yet, so the right press and Shift+F10 are covered by the core's tests only.

`catalogs/overlay/scenarios/overlay_cap.jsonl` (the overlay cap, #43) waits for the core: nine toasts open at once should close the
oldest (`sdk_event_dismiss` 1) and keep eight, but today the ninth `sdk_overlay` call of a frame is refused (`frame.refused`, which
fails every check) before the engine's eviction (`core/engine/src/overlay.c`) can see it.

## Keyboard reach (#44)

`scenarios/packages/overlay_reach.jsonl` covers:

- A Tooltip shows when its anchor gets keyboard focus.
- Popover and Menu open with Enter and close with Escape; the first menu item runs with Enter.
- The ContextMenu key opens a ContextMenu on a focused target.
- Tab stays inside an open Dialog.
- The Toast is a Tab stop, and Enter runs its action.

Gaps it shows:

- When a ContextMenu closes, the focus does not go back to its target.
- The Popover and Menu anchors draw no focus ring.
- Menus stay in the page (no `sdk_overlay_children`), so their items can sit under later siblings.
