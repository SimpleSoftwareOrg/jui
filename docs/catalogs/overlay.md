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
| `Dialog` | `title`, `open`, `persistent` | the body, then the action Buttons | modal card, at most 480 px wide, actions right-aligned in a row, stacked one per row (each right-aligned) when the row does not fit the card (#330, 200 % text); Escape and a press on the scrim close it unless `persistent` |
| `Sheet` | `title`, `open`, `side` | the content | modal panel from the bottom edge (touch) or the end edge (at most 360 px); at least 44 px of the window stay free on its open side, so that a finger can close it there (#1482); Escape closes it |
| `Popover` | `open`, `placement` | the anchor, then the content | non-modal panel next to the anchor, named by the anchor's text (#742); a press on the anchor toggles it, Escape and a press outside close it |
| `Tooltip` | `text`, `placement` | `child`: the anchor | a short tip on hover, keyboard focus and long press (the tip of a finger's hold stays until the next touch, Escape, Tab or `dismiss`, and the anchor does not act at that lift); around an anchor without a control of its own (an `Icon`, a `Text` or a disabled control), the Tooltip itself is the one Tab stop and target (expanded by the theme's gap on each side on touch themes), and inside a control or around one it yields so there is never a second stop; it takes `placement` only when there is room there (else below) and stays inside the window's width; it is also the anchor's accessible description |
| `Toast` | `message`, `variant`, `open`, `duration`, `actionLabel`, `action` | none | a passing notice with a variant icon (info, success, warning, error) and one optional action; closes after `duration` ms (0 keeps it and draws a close icon that closes it on release), paused while hovered or focused; only the action and the close icon act on a press, the rest of the card does nothing (#890); a finger that wipes it 48 px or more to either side closes it on release without running its action (#2311); the action label is the node's description. Where the action would leave the message less than half of the card inside its padding, and the message does not fit there in one line, the action stands under the message (#1987) |
| `Menu` | `open`, `placement` | the anchor, then MenuItems and Dividers | a list of actions next to the anchor, named by the anchor's text (#742); a choice, Escape or a press outside closes it; typing a letter moves the focus to the next MenuItem whose label starts with it (case-insensitive, wrapping round, skipping Dividers, sending nothing) |
| `MenuItem` | `label`, `icon`, `shortcut`, `destructive`, `action` | none | icon (one of the 59 Basic catalog icon names or `localBar`, #1728), label and a shortcut hint at the end; a typed letter moves focus to the next item starting with it without choosing; choosing it runs `action` and closes the menu |
| `ContextMenu` (#133) | none | the target, then MenuItems and Dividers | right click, the context-menu key, Shift+F10 or a long press on the target opens the menu at the pointer (at the target for the keyboard); the ContextMenu is no Tab stop of its own, so the target must take focus (a Button, a Card with an action) for the keyboard to reach it, and the menu keys bubble up from it |

In `Dialog` and `Sheet` the unbroken run of `Button` children at the end of `children` are the actions, and everything before it is the body, in order. A
`Sheet` that holds nothing but `Button` children is a list of choices: each one takes the whole width.

Every component also takes `weight` (slot 7), as Basic's do. Anchors and items are ordinary children (`children` lists, `child` for
Tooltip), so the protocol needs nothing new to carry them. The catalog has no functions.

## Stacking, focus and dismissal

Overlays stack in the order they open, on three layers above the page: modal (Dialog, Sheet), toast, and on top anchored (Popover,
Menu, ContextMenu, Tooltip). What the user has opened comes before a notice (#889): a toast lies under an open menu or popover, and it
never lies on the content of the top modal overlay. It takes the bottom of the viewport if that is free, else the space beside or above
the modal panel; where there is none it waits, with its time stopped, until there is. The top modal overlay traps focus (Tab and Shift+Tab cycle inside it) and dims the page with a scrim; closing an
overlay returns focus to the control that opened it. Anchored overlays flip to the other side of the anchor when there is no room.
The number of open overlays is capped (a fixed stack in the core, like every other pool); opening one more closes the oldest
non-modal overlay.

## Keyboard and accessibility

Dialog and Sheet report the dialog role with their title as name (one without a title needs `accessibility.label`); Menu and ContextMenu the menu role, MenuItems the menuitem role;
Toast is a polite live region (assertive for `error`) with its action and `Close` as buttons: Tab reaches it, Left and Right move
between the two, Enter and Space run the one with the focus ring, Escape closes the Toast that has the focus, and when it closes the
focus goes back to where it was. In a menu, Up and Down move between items, Home and End go to the ends, typing a letter moves to the next item whose label starts with it (case-insensitive, wrapping round, skipping Dividers), Enter
and Space choose, Escape closes and returns focus.

## Status

The package uses the overlay SDK of core #196; nothing is stubbed (`sdk_next.c` is gone).

| Component | How it runs now |
|---|---|
| `Dialog`, `Sheet` | in `constrain` an open one lifts itself to the modal layer (`sdk_overlay(node, sdk_overlay_modal)`) and makes itself a trapping focus scope (`sdk_focus_scope(node, 1)`); a closed one hides its children. It is out of the page flow, gets the viewport, centres its card (Dialog, at most 480 px and a card padding from each edge) or docks its panel to the bottom or end edge (Sheet). Once open, a Dialog keeps its upper edge when its content grows or shrinks, moving up only as far as needed to stay inside the window, and re-centres when opened again, when it comes back to the page, or when the window changes size (#1860). Higher than the window (a phone held sideways, the on-screen keyboard, text at 200 %), the title stays and what is under it scrolls by wheel, finger, keys and bar, and to a control that gets the focus; a Dialog's buttons stay too, and scroll with its first child only where less than one control's height would be left for that (#930, `overlay_high_dialog.jsonl`, `overlay_high_sheet.jsonl`). Opened again it starts at the top. Escape (`sdk_key_escape`, also the back button) and `sdk_event_dismiss` (a press on the scrim) write `open` false; a `persistent` Dialog takes both and stays. When it closes the core gives the focus back to the target that had it |
| `Popover` | its own target over the anchor's box: a press, Enter or Space on it (or on an anchor that does not use them: they bubble) toggles `open`; open, it lifts its content (child 1) to the anchored layer (`sdk_overlay(sdk_child(node, 1), sdk_overlay_anchored)`), places it next to the anchor and makes it a focus scope. Escape and `dismiss` (a press outside) close it; it stays open when its anchor is scrolled out of sight (`sdk_event_dismiss` 3). The content brings its own surface (a Basic `Card`); a press on it stays in the Popover. Content as high as the window or higher gets the window's height less 8 px above and below, over its anchor if need be, and scrolls (#930, `overlay_high_popover.jsonl`) |
| `Menu`, `ContextMenu` | open, the items (children 1…) are lifted to the anchored layer as one overlay (`sdk_overlay_children`) over their panel (`sdk_overlay_box`), so they float above later siblings and outside the page's clips; the trigger is the node's own target over the anchor: a press, Enter, Space or ArrowDown opens a Menu, `sdk_event_context` (right press, long press, the menu key, Shift+F10) opens a ContextMenu at the point; the first item becomes a focus scope (the focus moves to it and back to the opener when the menu closes); ArrowDown and ArrowUp move the focus between the MenuItems with `sdk_focus_move` (Dividers skipped, wrapping at both ends), Home and End to the first and last, and typing a letter moves to the next MenuItem whose `label` starts with it (case-insensitive via `sdk_text_fold`, wrapping round, Dividers skipped, sending nothing); a MenuItem's `shortcut` text is its `sdk_shortcut` while its menu is open; Escape bubbles from an item to its menu and closes it; a MenuItem that is chosen sends its action and closes its menu through `sdk_parent`; a press outside closes it, and scrolling the anchor out of sight closes it unless `open` is fixed (`sdk_event_dismiss`) |
| `Tooltip` | says `sdk_a11y(node, sdk_role_tooltip, text)` first, registers its own target for non-control anchors (expanded by `sdk_token_gap` on each side in touch themes, and without taking the 48 px control height), draws the focus ring on keyboard focus, and yields when a control is around it or inside it; hover, focus, press and Escape look at the node as well as the child; the tip shows above, below, at the start or the end where the window has room (else below, and moved in from the right edge when above or below); `sdk_a11y_description(node, text)` |
| `Toast` | lifts itself to the toast layer at the bottom centre of the viewport, above the controls that would lie under it there and do not scroll up or down from under it, such as a bar of buttons (#1561; when that would take it over the middle of the window it stays at the bottom, and rows of a list do not push it up; it finds this place when it opens and keeps the distance to the bottom edge until it closes, so a bar that comes later lies under it), or in the space the core finds beside or above the top modal panel (`overlays_toast_room`, #729, #889; a panel that reaches the bottom edge counts down to its last control or text), so it never covers the panel's actions; without that space it gets the size 0, draws nothing and starts its time again when it is shown. A control inside a vertical scroll container counts too when that container is scrolled to its end as the Toast opens, and such controls are left out when they would take the Toast over the middle (#1842). `duration` runs on the frame clock (`sdk_now_ms`, a wake-up with `sdk_wake_after`) and restarts while the toast is hovered, focused or covered by an anchored panel (`sdk_covered`); then it writes `open` false. `dismiss` (the stack is full) closes it. The action and the close icon are two parts of one focus target (#890): `sdk_anchor` holds the active one, a press or Enter acts on the part under the pointer or in the ring, each is a button of its own for assistive technology (`sdk_a11y_row`), and the message does nothing. Escape closes the Toast that has the focus; without it Escape is left to the overlays below. An error toast draws its icon in `sdk_style_error` and is an assertive live region, the others polite |
| `MenuItem` | a destructive item draws its label and icon in `sdk_style_error` |

**Menus and the overlay stack.** A menu's anchor is child 0 and its items are children 1 to n. An open Menu or ContextMenu lifts the
items as one overlay with `sdk_overlay_children(node, sdk_overlay_anchored)` in `constrain` (one stack entry and one slot of the
cap, however many items; the component table says with `sdk_value_scrolls_rest` which children these are), places them next to the anchor (at the pointer for a ContextMenu) and draws their panel with
`sdk_overlay_box`, so the panel and items paint above the page, unclipped, and a press on the panel between items reaches nothing
beneath. A panel higher than the room beside the anchor ends 8 px before the window's edge and scrolls its items by wheel, finger, bar
and arrow keys; the page behind it stays where it is, at the list's end too (#994, #1556). A press outside sends `sdk_event_dismiss` to the menu, which closes it. Once the focus is on neither the anchor (the target)
nor an item, as after a Tab past the last item, the menu closes in `paint`, as Ant and Material close theirs. Tab and Shift+Tab never
reach a package and overlays come after the page in Tab order, so Tab from an item steps to the next item first and leaves after the
last one to the page start; closing straight away and moving on from the anchor needs the core (#363).
A Popover is a small page: Tab and Shift+Tab walk through all its controls, and only Tab after the last or Shift+Tab before the first closes it (#1704,
`overlay_popover_tab.jsonl`, with a Menu inside `overlay_popover_tab_menu.jsonl`, with a long List `overlay_popover_tab_list.jsonl`).

Also missing, without a workaround in the package: flipping a panel that has no room (the viewport size in `constrain`/`paint` of a node that is not lifted), and the
anchor's own description (`sdk_a11y_description` describes the Tooltip node, not its anchor).
`duration` reads 0 when absent (the schema's default is 4000), so an absent duration keeps the toast.

The anchor is best a Basic `Button` (#1483). It is then the one control: it has the focus, tells a screen reader that it opens
something and whether that is open, and its press, Enter or `juiShortcut` opens the Menu or Popover, also when a Tooltip is around it.
The Basic catalog wants an `action` on every Button. This one is not sent, and the core does not report it: the report would come for
every page that is right. While one of its checks fails the Button opens nothing. A Button that opens a Menu draws an arrow after its
words, none beside a lone icon. An Icon or a Row with one works as the anchor too, and is then pressed through the Menu or Popover
itself. Bare words as the anchor work, but look like text: the scenarios refuse them (`anchor_looks_pressable`).

On a phone (or in any density whose control height is 44 px or more) a Popover's or Menu's anchor box is at least the control
height, with the anchor centred in it, so an Icon as the anchor is a 44 px target (#309; `scenarios/packages/overlay_phone.jsonl`).

Scenarios (`scenarios/packages/`): `overlay.jsonl` (gallery: an open Menu, an error Toast, a Tooltip on hover, a Popover opened from
its anchor and closed by Escape and by a press outside), `overlay_dialog.jsonl` (open, Tab trapped, Escape, the focus back on the
opener, a press on the scrim, a bottom Sheet), `overlay_menu.jsonl` (open from the anchor, choose, Enter, Escape, a press outside),
`overlay_context.jsonl` (long press, choose, Escape), `overlay_menu_tab.jsonl` (Tab away closes a Menu and a ContextMenu) and `overlay_toast.jsonl` (expires on frame ticks). The scenario format has no
right button and no F10 or menu key yet, so the right press and Shift+F10 are covered by the core's tests only.

`scenarios/packages/overlay_cap.jsonl` (the overlay cap, #43; turned on by core #310): nine toasts open at once; the oldest gets
`sdk_event_dismiss` 1 and closes, and eight stay.

## Keyboard reach (#44)

`scenarios/packages/overlay_reach.jsonl` covers:

- A Tooltip shows when its anchor gets keyboard focus.
- Popover and Menu open with Enter and close with Escape; the first menu item runs with Enter.
- The ContextMenu key opens a ContextMenu on a focused target.
- Tab stays inside an open Dialog.
- The Toast is a Tab stop, and Enter runs its action. `overlay_toast_keys.jsonl` has the rest: Close by keyboard, Escape, and the focus
  going back.

The ContextMenu gives the focus back to its target when it closes (`overlay_context_keys.jsonl`), and the Popover and Menu anchors
draw the focus ring under keyboard focus.
