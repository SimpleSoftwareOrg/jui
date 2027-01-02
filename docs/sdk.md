# Component SDK v1

*Ticket #110 · plan §3 "Component packages", decisions J18 and J19 · spike: [spikes/packages.md](spikes/packages.md)*

The component SDK is the one interface between the core of the render binary and every component package (Basic, linked into the
core; `nav`, `table`, `chart`, ... in their own windows on the web, linked statically on native). A package imports these functions
from the core instead of carrying its own tree, data, layout, text, drawing, theme or focus code.

- **Source:** [`core/sdk/sdk.tsv`](../core/sdk/sdk.tsv), one table. [`tools/sdk/short.sh`](../tools/sdk/short.sh) assigns each `fn`
  row a two-letter wasm32 release name in [`catalogs/sdk_short.tsv`](../catalogs/sdk_short.tsv) from a hash of its long name (taking the next free pair on collision). [`tools/sdk/gen.sh`](../tools/sdk/gen.sh) makes two headers
  from it, so that neither reaches the 500-line file limit (#657): [`core/sdk/sdk.h`](../core/sdk/sdk.h), the functions (`fn` rows,
  `tools/sdk/gen.sh core/sdk/sdk.tsv calls`, the default, with `__asm__` short names under `__wasm32__` and `__OPTIMIZE__`), which includes [`core/sdk/sdk_types.h`](../core/sdk/sdk_types.h), every
  other row (`tools/sdk/gen.sh core/sdk/sdk.tsv types`). Code includes `sdk.h`. `tools/sdk/check.sh` (CI, job `gate`) fails when a
  committed file differs.
- **ABI hash:** `sdk_abi_hash`, in [`core/sdk/sdk_abi.h`](../core/sdk/sdk_abi.h), which [`tools/sdk/abi.sh`](../tools/sdk/abi.sh) makes from the
  same table and `sdk_types.h` includes: one enumerator per row, the row's own hash (including its short name for `fn` rows) chained onto the row before it, so the compiler computes the
  hash and a change touches only its own line and the next. The rows before the first `callback` stand in
  [`core/sdk/sdk_abi_first.h`](../core/sdk/sdk_abi_first.h) (`tools/sdk/abi.sh core/sdk/sdk.tsv first`), which `sdk_abi.h` includes and continues. Two pull requests that add rows in different places of the table therefore
  merge (the merge queue composes them) and the header stays what the table makes. Add a row next to its family (an `sdk_a11y_*`
  function after the others), not at the end of the table. Any change of any row changes the hash: a signature, an
  enumerator, a field of the package descriptor. A package carries the hash it was built against (`SdkPackage.abi_hash`) and the core
  refuses one whose hash differs, so a stale package never runs against a newer core. Packages and core ship from one release.
- **Not exported on the web**, because no package calls them ([`catalogs/unexported.txt`](../catalogs/unexported.txt)); the link of a package that does names the two lines to change: `sdk_a11y_row_level`, `sdk_argument_path`, `sdk_await`, `sdk_awaiting`, `sdk_check_failed`, `sdk_data_count`, `sdk_data_value`, `sdk_disable`, `sdk_disabled`, `sdk_heading`, `sdk_history_step`, `sdk_list_toggle`, `sdk_opens`, `sdk_select`, `sdk_selected`, `sdk_selection`, `sdk_text_index`, `sdk_text_point`, `sdk_write_scaled`.

## Rules

1. **No pointer crosses the SDK.** Every argument and result is an integer, a node handle or a packed point or size. The exceptions
   are the package descriptor the core reads once at registration and the caller buffer of `sdk_text_copy`. Strings otherwise stay in the
   core; a package names them by node and property slot.
2. **Points and sizes are packed:** 16 bits each, `sdk_size(width, height)`, `sdk_point(left, top)` and their readers. Layout is in
   integer pixels.
3. **Packages keep scratch only.** Long-lived per-node state (pressed, caret, scroll offset) lives in the core's state word
   (`sdk_state`, `sdk_set_state`), so snapshots and replay cover it.
4. **No clock, random number, locale or font is read by a package.** Time and input arrive as events from logged input records.
5. **Additive evolution.** New functions and enumerators are appended; nothing is renumbered within a version.

## Node handles and property slots

A node (`SdkNode`) is a node of the current frame's layout tree: a component, or one instance of a List template. `sdk_node_none`
means no node. A component's properties sit in up to `sdk_slot_count` (16) slots, 0 to 6 and 8 to 15, whose meaning the component's catalog fixes (Basic's
in `core/components/basic`); `sdk_slot_weight` (7) is the A2UI `weight` of every component. A slot holds an expression (a literal, a
data binding or a function call); the core evaluates it against the node's data context when a package reads it.

## Functions

| Group | Function | What |
|---|---|---|
| tree | `sdk_child_count(node)`, `sdk_child(node, index)` | the node's children in this frame (template instances included) |
| | `sdk_kind(node)` | the component's index in the `components` of the calling package; `UINT32_MAX` for a node of another package, whose index would mean nothing here (#887) |
| data | `sdk_number(node, slot)` | the slot's value as an integer: numbers rounded half away from zero, booleans 0 or 1, enumerations their index plus one (0: absent, the default) |
| | `sdk_data_count(node)`, `sdk_data_value(node, index)` | the length and integer items of the list bound to the node (charts, Lists) |
| | `sdk_list_count(node, slot)`, `sdk_list_value(node, slot, index)` | the length and integer items (rounded as `sdk_number` rounds) of the list in a slot: a literal list or a binding to a data-model array, so one component reads several series (charts). `sdk_list_count` also counts the array at `sdk_model(text)` (NavHost's back stack); any other reference is 0 |
| | `sdk_list_known(node, slot)` | 1 when the slot holds a list, an empty one too; 2 when it holds something else, null too; 0 while the path has no value. For a row's field it tells a field that is null from one the row does not have (#1688) |
| | `sdk_write_number(node, slot, value)`, `sdk_write_flag(node, slot, value)` | write a number or a boolean back through the slot's binding (CheckBox); a relative binding (`{"path": "name"}` in a List template) writes the value of its own item (`/items/1/name`), as every write through a slot does; a flag to a slot the component leaves out (no binding, no literal) is kept by the core per instance and read back from that slot, so an unbound `open` or `expanded` works uncontrolled (#695) |
| | `sdk_number_scaled(node, slot, scale)`, `sdk_write_scaled(node, slot, value, scale)` | fixed point: the value times `scale`, rounded half away from zero, and the write of `value / scale` (a Slider over 0..1 with `scale` 1000) |
| | `sdk_text_hash(node, slot)` | FNV-1a hash of the slot's text, to compare texts without copying them (NavHost route, NavItem selected) |
| | `sdk_text_byte(node, slot, index)` | byte `index` of the slot's UTF-8 text, `sdk_byte_end` past its end: a package reads one byte (a date, a currency code, a QR payload) |
| | `sdk_text_fold(node, span)` | turns the capital letters in `span` (`buffer`, `capacity` bytes, in the package's own memory, as for `sdk_text_copy`) into small ones, in place, so that two texts compare byte by byte whatever their case: ASCII, Latin-1, Latin Extended-A, modern Greek and Cyrillic. The length stays (`ß` is not `ss`) and accents count. The filter of a ChoicePicker and the filter and sort of a DataGrid |
| | `sdk_text_copy(node, slot, span)` | copy up to `span.capacity` bytes starting at `span.offset` of the slot's UTF-8 text into `span.buffer` (`SdkTextSpan`) in one evaluation and return the full length (even when it does not fit); on the web a refusal returns 0 and `SdkTextSpan` is a second pointer the core reads |
| | `sdk_scratch_clear()`, `sdk_scratch_put(byte)` | package-made text (a formatted amount, day numbers, a date range, `price:desc`): the core keeps `jui_scratch_bytes` (256) of it; `put` returns the new length, 0 when full (refused). The slot `sdk_ref_scratch`, on any node, reads it in every call that takes a text slot, and `sdk_write_text(node, target, sdk_ref_scratch)` writes it into a binding |
| | `sdk_row_key(key_node, key_slot)`, `sdk_row_field(node, slot, row)` | a reference to field *key* (the text of `key_slot` of `key_node`, a DataColumn's `field`) of item `row` of the array in `slot` of `node` (a DataGrid's `rows`), for any call that takes a text slot and for `sdk_number`. The core keeps the last `jui_row_field_cap` (4) references, enough to draw a cell or compare two rows |
| options | `sdk_option(slot, index, field)` | a reference to one field (`sdk_option_label`, `value`, `message`, `condition`, `title`) of item `index` of the list in `slot`, a literal list of objects or a bound array. Every call that takes a text slot takes it: `sdk_text_size`, `sdk_text_draw`, `sdk_text_length`, `sdk_a11y`, `sdk_text_hash`. An item that is not an object is its own field |
| | `sdk_option_count(node, slot)` | the length of the list in the slot (literal or bound) |
| | `sdk_list_contains(node, slot, option)`, `sdk_list_toggle(node, slot, option, exclusive)` | whether the bound string list in `slot` holds the option's text, and add or remove it (`exclusive`: the list becomes just that text). Taking one out is one local `data_delete` record with `flags` 1 ([records.md](records.md)): the items behind it move up and no text is copied, so it works for each length of the list, as a whole or not at all; a list with a declared length refuses it. A refused write counts in `frame.refused` (ChoicePicker) |
| | `sdk_list_has(item, owner, target, source)`, `sdk_list_flip(item, owner, target, source)`, `sdk_list_pick(item, owner, target, source)` | the same for a value that lives on another node: whether `owner`'s bound list `target` holds the text of `item`'s `source`, add or remove it, or make the list just that text (a SelectOption choosing in its Select's `value`). A non-empty string at the bound path is read as a one-entry list (an empty string as none); `sdk_list_flip` replaces a string, number or boolean with a list in one batch, keeping an existing non-empty string unless it is the one toggled off |
| | `sdk_visible_range(node, slot, first, count)` | in `paint`: the rows `first`… `first + count - 1` of the windowed array bound to `slot` are on screen; when one of them is not loaded the core sends the `jui.visibleRange` action ([windowing.md](windowing.md)) once per change, as a List does (a package that draws its own rows: DataGrid) |
| | `sdk_check_failed(node, slot)` | A2UI `checks`: the list of rules in the slot, each `{condition, message}`; 0 when no condition fails with severity `error`, else the 1-based index of the first that does, whose message is `sdk_option(slot, index - 1, sdk_option_message)`. A condition fails when it is false or a ValidationResult with `valid` not true; its `severity` (`error` when absent) decides: `warning` and `info` keep the control valid and enabled. The first call for a node in a frame also notes every failing check in `frame.marks.checks` (`JuiCheckNote`: node, `jui_severity_error`/`_warning`/`_info`, and the message as an offset and length in the frame text; at most `jui_check_note_cap` 32 a frame, overflow counted in `refused`). The message is the check's `message`, or the result's own `message` when the check has none or the condition is a `@path` binding whose result carries one (A2UI v1.0 CheckRule). A component with a failing error check is disabled |
| | `sdk_quiet(node, slot)` | 1 while a field keeps what is wrong with it to itself, else 0; `slot` is the value the person sets (#1559). A field asks it before `sdk_check_failed` and before a fault it finds itself, and draws and announces nothing while it is 1. It is 1 while the field has the focus or a press is held, unless the field was announced as `sdk_a11y_invalid` before; and while the value holds nothing (no text, 0, false, an empty list) that the person did not leave there. The core keeps both for each component and list item (they are in the snapshot): what the person wrote last through the component was nothing, and the `sdk_a11y_invalid` that `sdk_a11y_state` was last given without focus and press. What holds a Button back is judged at once, without it |
| | `sdk_changed(node)` | 1 on a component that gave a part of itself an error with `sdk_a11y_hint` and `sdk_a11y_invalid`, once the person has written a value through that part or anything in it; 0 again when a message of the agent writes data at a path the component reads, with the same words too, or sends the component itself (#1559). A boolean that is written by a node which is no check box (the `open` of a list) is no change. A FormItem draws the agent's `error` while it is 0. In a List the rows are not told apart by a relative path: a message for one row's `error` brings back the old error of another row as well |
| | `sdk_missing(node, item, required)` | 1 when the slot `required` of `item` is not 0 and the input `node` holds no value and may say so now: no text, an empty list, nothing at all, or `false`; a number is a value, 0 too (#1583). 0 while the field keeps it to itself (as `sdk_quiet`) and for a component without a value or without a path for it. Both are read once a frame. It also notes the empty value for `jui_frame_try`, so a component asks it in every frame for each field that has to be filled in. FormItem asks it for the field of a `required` item and draws `sdk_ref_required`, a text reference to the core's words "This field is required" |
| | `sdk_check_notes(node)`, `sdk_check_note(node, index)` | the failing `error` checks noted for `node` this frame (see `sdk_check_failed`; none until the node has called it, as a TextField does when measured): their number, and the message of the `index`-th appended to the scratch text (`sdk_scratch_put`), 1 when it exists, else 0. A Form's summary lists a field's failed checks with them |
| package texts | `sdk_model(text)`, `sdk_argument(text)` | references, taken by every call that takes a slot: the data-model value at the absolute path `texts[text]` of the package (in the node's surface), and the argument named `texts[text]` of the package function that is running |
| | `sdk_argument_path(text)` | a reference, read and written like `sdk_model`, to the data-model value at the absolute path that the argument named `texts[text]` of the running package function holds as text (`incrementCounter`'s `path: "/counter"`); outside a call, or when the argument is not a text starting with `/`, it reads nothing and writes nothing |
| | `sdk_write_text(node, target, source)` | write the text of `source` (a slot, option or reference) to `target`: a slot bound to a path, or `sdk_model` |
| | `sdk_ref_local` | a slot, on any node, for text the node keeps for itself and binds to nothing: a filter query, a cell being edited. `sdk_write_text(node, sdk_ref_local, source)` sets it (empty text frees it), every text call reads it, and `sdk_text_editor(node, sdk_ref_local, flags)` makes the core edit it like a bound field (caret, selection, IME, clipboard, `sdk_event_change`) without writing the data model or the undo history. The core keeps `jui_local_text_cap` (2) of them, `jui_local_text_bytes` (256) each; a write past either is refused and counted in `frame.refused` (an editor just stops taking text). A text that may go when another node wants the room says so: call `sdk_text_editor` with `sdk_editor_yields` in each `paint` without the focus. Deleting the surface clears them |
| | `sdk_heading(node, slot)` | the number of `#` signs, 1 to 6, when the text of `slot` is one line that begins with them and a space, else 0. `sdk_option(slot, 0, sdk_option_heading)` is the same text without them (#1364) |
| | `sdk_heading_space(node)` | in `measure` and `paint`: the space a heading leaves above itself, two gaps, so that it stands nearer to what follows. 0 when nothing stands above it: it is the first part of the page, or of anything that gives it less than its own width, as a Card does (#1364) |
| | `sdk_log_count(node)`, `sdk_log_dropped(node)`, `sdk_log_line(node, index)` | the log of the node's component ([log-view.md](log-view.md), `core/log`): the lines kept, the lines evicted so far (saturating), and a reference (`sdk_ref_log`, the index in the upper bits as in `sdk_option`) to kept line `index`, 0 the oldest, for every call that takes a text slot; past the kept lines it reads as empty text. A node with no log reads 0, 0 and empty text. Role `sdk_role_log` announces the view |
| | `sdk_write_text(node, sdk_row_field(rows_node, rows_slot, row), source)` | a row-field reference as the target writes field *key* of item `row` (`/rows/3/price`): a DataGrid cell editor commits `sdk_ref_local` into its row this way |
| | `sdk_write_to(node, owner, target, source)` | write the value of the node's `source` (kept a boolean, number or text) into `target` of another node, `owner`: a TreeItem or SelectOption setting its Tree's or Select's bound `selected`/`value`; recorded in the undo history like other writes |
| | `sdk_list_push(node, target, source)`, `sdk_list_pop(node, target, into)` | append the text of `source` to the string list at `target` (an absent list becomes one), and move its last item to `into` (1 when there was one). Each is one batch of local writes; a push is one undo step, and a pop forgets the undo history |
| state | `sdk_state(node)`, `sdk_set_state(node, value)` | the core-owned state word of the node; each instance of a List template has its own (up to `jui_item_state_cap`, 256, non-zero words at once; a pressed Button in a list is that one item, not every item; when all are in use the oldest whose node is not on the page goes, and only when every one is on the page the new word is dropped and counted in `frame.refused` of every later frame, so the scenario harness fails). Outside a List the word belongs to the component, so a component that stands twice on a page has one state in both places. For the first arrow key of a person who saw no ring yet the core keeps neither this word nor the mark below (#1752) |
| | `sdk_anchor(node)`, `sdk_set_anchor(node, value)` | a second core-owned word per node (per List item too), kept beside the state word in the same table and cap: where a range starts, such as the row a Shift+Space or Shift-click selection extends from in a grid that draws its own rows; 0 means none. Keep what names the place (a hash of its key), not its number: the agent can put rows in front of it |
| | `sdk_mark(node)`, `sdk_set_mark(node, value)` | a third core-owned word per node, in the same table and cap: what names the part the keyboard is on (a DataGrid keeps its row's key), so that the part is found again when others come in front of it (#1317); 0 means none |
| | `sdk_word(node, index)`, `sdk_set_word(node, index, value)` | up to `jui_kept_words` (18) words that a component keeps for itself when one is not enough, such as the names of the tabs a person opened: what they mean is the package's own matter. `sdk_set_word` returns 1 when the word is kept, else 0. They belong to the component and, in a List, to its item (by its place in the List, as the state word does). Four have them at a time (`jui_kept_cap`), each item counts as one; the first write takes a place, reading takes none; one that left the page gives its place away when another needs it, and a fifth on the page is refused: it works on without kept words and takes none from the others. The agent is told of a refusal in `constrain`, `measure` or `paint`, once per surface, not of one in `event`: ask again in the next frame. Forgotten when the surface goes, or when the component's id moves to another surface or gets another type; snapshots and replay hold them |
| | `sdk_identity(node)` | which component this node is (its slot, in the upper 32 bits), and in which item of a List: exact, not a hash. A node is a number of one frame and passes to another component when the page scrolls, so a package that keeps something between frames keeps it by identity (#1024). It holds as long as the component does |
| | `sdk_content_revision()` | a number that stands for this engine's content as read through the SDK: it changes with every init, data-model write and applied record that may change content (input, viewport and frame records do not), it never repeats in the process, across engines and starts, and it stays while only the frame is drawn, so a package can keep content-derived sorting or layout between frames and recompute it when this value changes |
| layout | `sdk_constrain(child, max)` | pass 1, top-down: the largest size a child may take |
| | `sdk_child_size(child)` | after pass 2: the child's measured size |
| | `sdk_label_space(child)` | after pass 2: the height above `child`'s box (the caption line and a gap) for Basic `TextField`, `DateTimeInput`, `Slider` and `ChoicePicker` with a label, 0 for everything else (`CheckBox`, `Button`, `Text`, containers, and parts without a label) |
| | `sdk_room(node)` | in `measure` and `paint`: the width its parent let the node have, which can be more than the node took. For a choice that must be the same in both, such as the size of a figure (#1364) |
| | `sdk_edge(node)` | in `constrain`: the node reaches the sides of the window, with everything in it: it and its parts get no space beside the page (#1376), as bars, overlays and a narrow DataGrid or LogView |
| | `sdk_place(child, point, size)` | pass 3, top-down: the child's place and final size |
| | `sdk_stack_measure(node, max, layout)`, `sdk_stack_place(node, point, size, layout)` | the core's row/column algorithm (justify, align, gap, weights), so packages need no flex code of their own. A child that measures 0×0 without a weight (hidden, a closed Dialog or modal Drawer, an empty List) takes no gap and no share of the free space, like `display: none`. The core breaks a basic `Row` into lines before its place (#1128); a package's own stack stays one line |
| text | `sdk_text_size(node, slot, style, max_width)` | the size of the slot's text, wrapped at `max_width` |
| | `sdk_text_draw(node, slot, point, style)` | draw it; multi-line text wraps at the node's width less the inset on both sides (the inset is how far `point` is from the node's left edge, so text drawn inside a padding keeps the right padding too); `style \| sdk_text_masked` draws a bullet per code point (obscured fields), and the offset and index calls measure the bullets; `style \| sdk_text_one_line` never wraps: the text is cut at the node's width (less the inset on both sides), and in the focused editor it scrolls by whole code points so the caret stays inside, with `sdk_text_offset` and `sdk_text_index` (and the core's pointer picks and IME underline) measured in the scrolled view |
| | `sdk_text_draw_width(node, slot, point, style_width)` | draw it into the width in the upper 16 bits of `style_width` (shifted by `sdk_text_width_shift`) with the style and flags in the lower 16 bits: text that fits is drawn unchanged and may use the full node height in multi-line mode, otherwise it ends with "…" (U+2026) on its last visible line, is clipped to that width, and is not drawn when the width is smaller than the ellipsis; `style \| sdk_text_uncut` draws all of the text whatever its room: for a figure, a day or a badge (with `sdk_text_one_line`), which must never end in "…", and for text drawn outside its node, as a tooltip; with `sdk_text_one_line \| sdk_text_uncut \| sdk_text_slid` the upper 16 bits are no width but how many px the whole line is moved left, and it is cut at the rectangle the node gave `sdk_clip` before, with no "…": for lines that the component moves sideways itself until their end is seen (LogView, #1470). Draw a text with the width it was measured with: a component reserves the height of the lines it draws (the scenario rule `lines_inside`). `sdk_tone_*` shifted by `sdk_text_tone_shift` colours the words (also of `sdk_icon` and `sdk_ink`) unless a node above sets an ink or stands in a chosen List row; `sdk_text_strong` takes the heavier face, so measure with the same style |
| | `sdk_ink(node, style)` | body text in the subtree of `node` is drawn in `style` (a primary Button inks its label inverse) |
| | `sdk_text_length(node, slot)`, `sdk_text_offset(node, slot, style, index)`, `sdk_text_index(node, slot, style, offset)` | code points, caret x of an index, index at an x |
| | `sdk_text_point(node, slot, style, index)`, `sdk_text_hit(node, slot, style, point)` | multi-line text (no `sdk_text_one_line`), wrapped at the width `sdk_text_draw` wrapped it at this frame (the node's width less the inset on both sides, taken from the last text the node drew, so an editor draws its value after its label): the caret point of an index (x, and the top of its line, from the text's origin), and the index at a point. With `sdk_text_one_line` they are `sdk_text_offset` and `sdk_text_index` on line 0. The focused multi-line editor's pointer picks use the same wrap, and Up and Down move the caret a line (to the start from the first line, to the end from the last); in a one-line editor Up and Down are not the editor's |
| | `sdk_value_size(value, format, style)`, `sdk_value_draw(value, format, point, style)` | an integer of up to 64 bits as text (axis ticks, a pie's total): `format` holds the decimals (`sdk_format_decimals_mask`: 1234 with 2 is "12.34"), `sdk_format_compact` ("12.3k", "4.5M") and `sdk_format_percent`; locale-neutral digits for now |
| | `sdk_figure(node, slot, item, format)`, `sdk_unshown(node)`, `sdk_list_wide(node, slot, index)` | writes a number the agent sent as text and returns the reference every text call takes, good until the next `sdk_figure`: item 0 is the value of `slot` (a row's field too), `n` the item `n - 1` of its list. The core reads 64 bits and draws up to 2^53 - 1 either side of 0; anything else is "–", and for a text, a list, a boolean or a larger number the agent is told once per component (#1543). `format` as in `sdk_value_draw`, and `sdk_format_unsigned` leaves the minus out. Use it for every number of the data; `sdk_value_draw` is for what the component counts itself. `sdk_unshown` tells the agent the same of a value the package reads itself (a date). `sdk_list_wide` compares items beyond 32 bits |
| | `sdk_item_size(node, item, style)`, `sdk_item_draw(node, item, point, style)` | one item of a slot's list as text (category labels); `item` = `sdk_point(slot, index)` |
| | `sdk_text_edit(node, slot, edit, argument)` | edit the bound text (`sdk_edit_*`: insert a code point, erase, move caret, select); the core writes the data model. A line break is not inserted into a slot drawn with `sdk_text_one_line`, or into one that the last frame did not draw: draw the slot of the focused editor with its own style also while it is empty. `sdk_edit_loss` asks, of any node, what the editor could not take (#611): `sdk_loss_cut` when the last insert into this text did not fit (`jui_edit_bytes`, or no room in the data model), until the text changes, `sdk_loss_closed` when the text is longer than the editor holds, so that no key changes it, `sdk_loss_unread` when an editor with `sdk_editor_decimal` refused a sign or a paste (#1799), until something is deleted or replaced, or the focus goes, else `sdk_loss_none`. A focused node that calls it is the frame's **text editor** for that slot (below) |
| | `sdk_text_editor(node, slot, flags)` | in `paint`, before the node draws the text of `slot` (a field that Tab just focused takes its caret and selection here, and a one-line field scrolls its text to that caret only when it is drawn after): the node edits the text of `slot`, with `flags` (`sdk_editor_masked`, `read_only`, `disabled`, and a maximum length in code points shifted by `sdk_editor_limit_shift`, 0: none). Without it a focused node that calls `sdk_text_edit` is an editor with no flags; one whose slot is drawn `sdk_text_masked` is masked. Flags that change hold from the next frame on: a key that arrives with the change, before a frame is drawn, is still judged by the flags of the last one |
| | `sdk_key_editor(node, flags)` | in `paint`, while the node is focused: a node that is not a text field asks for the platform keyboard and takes typing as keys (a Keypad). The page is told the part of the node that is in the window. `flags` as for `sdk_text_editor` (`sdk_editor_number` brings the number keyboard on phones; `sdk_editor_own_keys`, for a component that draws its own keys, keeps the platform keyboard closed while hardware keys, a scanner and paste still arrive). A read-only or disabled editor asks for no keyboard. The edit state then reports empty text with those flags and the node's rectangle as the caret; committed or IME text reaches the node as one `text` event per code point, and editing keys (Backspace, arrows, Enter) as `key` events. Composition (preedit) is not shown |
| draw | `sdk_rect(point, size, box)` | a themed box: `sdk_box_*`, with `sdk_variant_*` state bits shifted by `sdk_variant_shift` |
| draw | `sdk_rect(point, size, box)` | a themed box: `sdk_box_*`, with `sdk_variant_*` state bits shifted by `sdk_variant_shift` (hover, pressed, focused, disabled, error: a field or control whose value fails a check, drawn with the error colour as its border; the core adds disabled to every box a disabled node draws, and error to every field box of a node a parent hinted invalid). With `sdk_rect_eases` the box goes from its old look to its new one over the theme's `motion_duration`, turns round from where it is, and asks for the frames itself; the component keeps nothing. Pressed, disabled, focused and error stand at once, and pressed leaves with the ease. A box keeps its way only while it is the same draw of the same component and item in the same place, else it jumps |
| | `sdk_icon(point, size, icon, style)` | an icon by id, coloured as the text style |
| | `sdk_image(node, slot, point, size)` | the image at the URL in the slot, decoded at the drawn size (device pixels) into a texture of its own; a placeholder box until its pixels are in, or when it fails or finds no room ([images.md](images.md)) |
| | `sdk_clip(node, point, size)` | clip the draws of the node's descendants to this rectangle (intersected with the clips above it) |
| | `sdk_disable(node)`, `sdk_disabled(node)` | in `constrain` or `paint`, before `sdk_focus`: the node and its subtree are disabled in this frame (a JUI `disabled` property, a fieldset). The core then registers no focus target for them (no Tab stop, no press; one that has the focus keeps it, and `sdk_focused` stays 1), delivers them no press, release, key, text, context or change event, adds `sdk_a11y_disabled` to their entries and the disabled variant to their boxes. `sdk_disabled` is 1 when the node or an ancestor is disabled |
| | `sdk_writes(node, slot)` | 1 when the slot is given a path, so that a write through it lands; 0 for a fixed, a computed or a missing value. For the look of an input that cannot write ([Package entry](#package-entry)) |
| | `sdk_opener(node, opens)` | in `constrain` of a component whose first child opens something (`sdk_opens_menu`, `sdk_opens_panel`), and again wherever the answer is needed: the node inside that child which is the control itself, or `sdk_node_none`. It looks through components with one child, such as a Tooltip. With an opener the component takes no focus of its own; a release or key that the opener leaves unused reaches it as an event (#1483) |
| | `sdk_opens(node)` | what the control `node` opens for a component around it: `sdk_opens_nothing`, `sdk_opens_panel` or `sdk_opens_menu`. Asking makes it the opener, so only a control that then leaves its activation unused asks, in its `constrain` first |
| | `sdk_hide(child)` | leave the child's subtree out of this round of constraints (not constrained, measured as size 0, painted, hit or announced); a later round in the same build clears marks set by `sdk_hide` before `constrain` runs again, so the component calls it for every child it does not want in that round. Call it in `constrain` (or `paint`, which skips the paint only); NavHost pages, a closed Drawer, Tabs, Modal |
| | `sdk_scroll(node, point, size, axis)` | clip like `sdk_clip` and make the node a scroll container along `axis`: the engine measures the content (how far the children that are placed reach, so place them first; a List reckons with its items out of view, [windowing.md](windowing.md)), clamps the offset kept in the node's state, does nothing more while the content fits, routes wheel, drag with inertia, paging keys and focus reveal to it (a wheel goes on in the container around it at its end; a finger that begins there at the end takes the next container outside that can still move, and keeps it until it lifts, #1329; touch physics by the host's `scroll` preference: `android` glides and stops at the ends; `ios` decays 0.998 per ms, adds the momentum a press catches to the next flick in the same direction (up to 24,000 px/s), rubber-bands a pull past an end (0.55, at most 30% of the view, shown as a content shift) and springs back critically damped (12/s), also after a fling that reaches an end; `desktop` (mouse and trackpad) clamps at the ends with no rubber band and never glides after a drag, and the wheel moves at once (the OS or browser supplies trackpad momentum); reduced motion has neither glide nor overscroll; integer steps of 1 ms, so replay is exact), and the draw path paints its scrollbar (#298: `jui_scroll_thumb` gives the thumb in layout pixels; theme tokens `scrollbar_size`, `scrollbar_hover_size` and `color_scrollbar_track`). The scrollbar takes the pointer by the same profile: on `desktop` it widens on hover (and shows its track where the theme has one) without hovering what is under it, a press on the thumb drags it 1:1 (the content by its full length, no click, no glide) and a press on the track pages toward the press; on `ios` and `android` the indicator is hidden at rest, fades in while the container scrolls (100 ms), stays 1,500 ms after it stops and fades out (300 ms; at once under reduced motion), with a shortest thumb of 44 px (24 px on `desktop`), so it lies over nothing at rest (#1093); while it shows, including while it fades, a finger that comes down within 44 px of the edge and at least 48 px round the thumb's middle (else the thumb and 12 px beyond each end) catches it at once at rest; during a glide or spring the touch stops the page and the first move past 4 px decides by direction (during a glide, against the flick's direction catches it and in the flick's direction scrolls; during a spring, away from the bounced end catches it and toward it unwinds; on a different bar catches it) or a 100 ms rest catches it in either direction (#1887, #2213): the thumb grows thicker and the same 1:1 fast drag begins; a tap there goes to what lies under it, and a swipe across gives it back. A mouse on these profiles catches the thumb itself, at once. The strip that takes the pointer is 8 px from the edge with a mouse (the bar's wide size, `scrollbar_hover_size`, and 2 px while it is hovered or held) or 44 px with a finger, never more than a third of the container (plus the 2 px inset), and a scrollbar under a modal takes nothing. A Basic List that does not call it is registered by the engine after its paint until the package switches. The engine also makes a Basic Column, Row or Card root that is taller than the viewport a vertical container over the viewport (#388), and a Basic Row whose children reach past its right edge a horizontal container over its own box (#328); both keep the offset in their own state |
| shapes | `sdk_path_point(point)` | append a point to the frame's point pool and return its index (`sdk_path_none` when the pool is full); path points are in quarter pixels (`sdk_path_unit`), packed as `sdk_point`. A path is a run `first, count` of points added in this frame |
| | `sdk_stroke(first, count, colour, pen)` | an anti-aliased polyline in `colour` (0xRRGGBBAA). `pen`: width in quarter pixels (`sdk_pen_width_mask`), cap (`sdk_cap_*` at `sdk_pen_cap_shift`), join (`sdk_join_*` at `sdk_pen_join_shift`), `sdk_pen_closed`, and dash and gap lengths in pixels at `sdk_pen_dash_shift` and `sdk_pen_gap_shift` (0: solid) |
| | `sdk_fill(first, count, colour)` | a closed polygon, even-odd, up to 32 points; two points fill the axis-aligned rectangle they span (a bar, a heat-map cell) |
| | `sdk_area(first, count, baseline, colour)` | the area between a left-to-right line and the horizontal `baseline` (quarter pixels), in `colour` at the line's top fading to the alpha at `sdk_area_fade_shift` at the baseline (the colour's own alpha there: solid) |
| | `sdk_arc(centre, radii, turns, colour)` | a sector or ring: `centre` in quarter pixels; `radii` = `sdk_point(outer, inner)` in quarter pixels (inner 0: a sector); `turns` = `sdk_point(start, sweep)` in `sdk_turn_whole` (4,096) per turn, clockwise from 3 o'clock; a sweep of a whole turn is a disc or ring |
| | `sdk_layer(node)` | the rest of the node's paint and all of its subtree go on the overlay layer: drawn after every other draw of the frame and unclipped. No package uses it today: Tooltip and Popover are `sdk_overlay` layers, and the chart tooltip draws with its chart so a modal's scrim covers it |
| theme | `sdk_token(token)` | a theme token (`sdk_token_*`): sizes in pixels, colours as 0xRRGGBBAA |
| focus | `sdk_focus(node, point, size)` | the node is a hit and focus target at this rectangle in this frame; for a node whose role is `tooltip` (set with `sdk_a11y` first), two rules keep one Tab stop: if an ancestor already has a target the tooltip gets none, and when a descendant registers a target the tooltip's target is removed |
| | `sdk_scroll_rows(node, point, size, rows)` | in `paint`: the component draws only the rows in view and keeps the first one itself (DataGrid, LogView). `rows` is a record `SdkRows` of the first row in view, how many rows show and how many there are, each 32 bits, so 100,000 rows fit; the rectangle holds exactly the rows that show. A finger on the component then scrolls it: the core sends `sdk_event_rows` with the first row to show. It follows the finger by whole rows and keeps what is left over, a flick glides on, and there is no pull past an end. A swipe that starts at the first or last row and goes on past it moves the container around the component. The rectangle also has the bar of a scroll container, in its last pixels: on `desktop` at rest, with the thumb dragged 1:1 over all the rows and a press on the track turning a page, on `ios` and `android` while the rows move. A drag sends the row that belongs to the place of the pointer, not a sum of steps, so both ends are reached exactly. The bar says nothing to a screen reader; the rows' own positions do. A call whose rows all show does nothing |
| | `sdk_scroll_across(node, point, size, places)` | in `paint`: the same bar at the bottom of the rectangle, for a component that moves its content sideways itself (LogView, DataGrid; #1470). `places` is an `SdkRows` in px: how far the content is moved, how wide the view is and how wide the content is. A drag of the thumb and a press on the track send `sdk_event_across` with the px to move to; the component takes the nearest place it can show. A finger on the content does not come this way: it sends `sdk_event_scroll` with `sdk_scroll_sideways`. The rectangle ends beside a vertical bar, and on `desktop` the component keeps `sdk_scroll_room()` free at the bottom |
| | `sdk_scroll_room()` | the width in pixels that the bar at rest takes from the content: 8 on `desktop`, 0 on `ios` and `android`. A component that calls `sdk_scroll_rows` with rows out of view keeps this strip free |
| | `sdk_scroller(node, axis)` | in `constrain`: the node scrolls its own content along `axis` (call it once per axis), so the core caps the node's own largest size in that axis at the viewport's, or for a vertical one at the height of the nearest parent that has a bounded one. A parent that leaves the axis unbounded (a List gives its children an unbounded main axis) thus still gets a scroll container no taller (wider) than the screen instead of one as long as its content; the `max` the node's `constrain` got, which it passes to its children, stays unbounded. Basic List and the DataGrid call it (#840) |
| | `sdk_drag_area(node, point, size)` | a press on the node's target inside this rectangle captures the pointer: until release every move sends `sdk_event_drag` to the node, with the pointer from the node's origin (clamped at 0), and no scroll container takes the drag (a Slider's track, a column's resize edge); 32 areas a frame, past that refused |
| | `sdk_focused(node)` | 1 when the node has the keyboard focus |
| | `sdk_composing(node)` | 1 while `node` is the focused editor and an IME composition is open: a change notice in between (`""`, `"I"`) is a composing one; the committed text comes after the composition ends |
| | `sdk_focus_visible(node)` | 1 when the node has the focus and the last input was a key (draw the focus ring only then) |
| | `sdk_hovered(node)`, `sdk_pressed(node)` | 1 when the pointer is over the node's target, or the node's target took the press that is still down. A finger that slides off the part that was pressed ends the press (`sdk_pressed` becomes 0), unless the component captured it or it edits text (#2330). A press released before any frame drew it stays pressed for one drawn frame (#371). An input that writes to a property without a path is never hovered (#1500) |
| | `sdk_held(node)` | 1 while a press on the node is down, a drag of its rows (`sdk_scroll_rows`) goes on or they still glide. A component that would move its content by itself (new rows in front, the end of a log) leaves it where it is until then. A drag of the scroll bar does not count. It is not for the look of a press (`sdk_pressed`) and not for hiding or showing anything while a finger is down |
| | `sdk_pressed_part()` | what the component answered to `sdk_event_part` for the press in hand, 0 for nothing. A component that draws many parts itself (the options of a ChoicePicker, the rows of a DataGrid) finds a part by the point. Data that arrive during the press can put another part there, so at `sdk_event_press` and `sdk_event_release` it looks for the part with this answer and not for the point or a number it kept. No such part any more: do nothing (#1283) |
| | `sdk_hover_point(node)` | where the pointer is on the hovered node: relative to its `sdk_focus` rectangle, packed as the argument of `sdk_event_press`, so a component that is one target reads the part under the pointer in `paint` with the mapping of its press (a chart's category, #867). `sdk_hover_none` when the node is not hovered, and from any key until the next pointer move: the last input wins, and Escape dismisses a hint under a resting pointer. Derived, never an event: draw from it, store nothing |
| | `sdk_hover_takes(node, press)` | for a node that is one target with several parts: call it in `paint` with 1 when a press at `sdk_hover_point(node)` would act, so the mouse cursor is the pointer, with `sdk_hover_text` over a part that takes text (the text cursor; give it the hover state of a field), and with 0 when it would not (a gap, a label, a disabled part), so the cursor stays the default. It does nothing unless the node is hovered. Without the call the cursor follows the node's role. Draw the hover look of that part from the same mapping as the press (`sdk_variant_hover` on its box, or a `sdk_box_button_borderless` box behind it) |
| overlay | `sdk_overlay(node, layer)` | in `constrain`: lift the node's subtree to an overlay layer (`sdk_overlay_modal`, `anchored`, `toast`). It is constrained by the viewport, left out of the stack helpers' flow, painted, hit-tested and announced after the page and the overlays below it, and not clipped by the page. The layers lie in the order page, `modal`, `toast`, `anchored` (#889). A parent may place it with `sdk_place` (an anchored panel next to its anchor); if none does, or a modal one would reach past the bottom of the window there, it gets the whole viewport. A child of a lifted node, and a lifted anchored node itself, scrolls its own content when it is placed lower than that content is, as a part with a `weight` does; the scroll places of a lifted node and its children start at the top each time the overlay opens (#930). The top modal overlay draws a `jui_draw_scrim` under itself and nothing beneath it takes a press. A ninth overlay (or `sdk_overlay` past the cap) in one frame is not refused: it stays hidden for that frame and the core tells the oldest non-modal overlay to close (`sdk_event_dismiss` 1), so it shows on the next frame |
| | `sdk_covered(point, size)` | in `paint` on the toast layer: 1 while an open anchored panel lies over part of this rectangle, else 0. A Toast stops its time while it is covered |
| | `sdk_overlay_children(node, layer)` | in `constrain`: lift the children that scroll (`sdk_value_scrolls_*` in the component table, [Package entry](#package-entry)) as one overlay, a Menu's items without its anchor: one stack entry and one slot of the cap, ordered, hit-tested, dismissed (`sdk_event_dismiss` to `node`) as one. The node stays in the page, places them with `sdk_place` one under the other as if there were room for all, and gives their panel with `sdk_overlay_box`. The core ends an anchored panel that is too high at the window's edge, on the side of the anchor with more room, and scrolls the children in it (#994, #1556); with less than three rows on either side it covers the anchor |
| | `sdk_overlay_shows(child)` | in `paint`, before `sdk_overlay_box`: when the panel opens it starts with this child in the middle, not at the top (the chosen option of a Select). After that the person's scrolling counts |
| | `sdk_overlay_box(node, point, size, box)` | in `paint` of a node that lifted an overlay for its children or a child: a panel `box` drawn under that overlay, above the page and unclipped. A press on the panel between the lifted nodes stays there: it reaches nothing beneath and dismisses nothing. A node that lifts itself draws its own panel; it still calls this in its own `paint` to tell the core where the panel is (not drawn again): a press on it then dismisses nothing, and the toast layer keeps clear of a modal panel (#729, #889). On the anchored layer the core keeps the panel inside the viewport after `paint` (#682): a box (or a lifted node placed with `sdk_place`) that does not fit flips to the other side of the caller's rect (a box starting inside that rect, a context menu, flips around its start), else moves inside with an 8 px margin, and the lifted nodes move with it |
| | `sdk_focus_scope(node, trap)` | the node's subtree is a focus scope this frame: when it appears, the focus moves to its first target in reading order (opened without a key, that target is not chosen yet, see Focus below); with `trap`, Tab and Shift+Tab stay inside; without it they walk through the targets inside `node` first and leave after the last one or before the first (#1704), and the overlay the scope is in gets `dismiss` 2. Tab goes on in the page behind the overlay's caller, Shift+Tab goes back to the caller. A Menu gives only its first item as the scope, so there the first Tab leaves, and Shift+Tab goes past the anchor; when the scope goes, the focus returns to the target that had it before |
| | `sdk_focus_move(node)` | give the keyboard focus to the node (a target of this frame or the next): Up and Down between MenuItems, a roving focus in a toolbar |
| | `sdk_parent(node)` | the node's parent (`sdk_node_none` at the root): a MenuItem closing its Menu |
| | `sdk_node_named(node, slot)` | the node of the component in `node`'s surface whose id is the text of `slot` (a slot, `sdk_argument(text)` or `sdk_model(text)`), the first instance drawn in this frame; `sdk_node_none` when there is none: `exportCsv` finds its DataGrid from its `grid` argument. Ids are matched by a 32-bit hash kept per row (2 KiB) |
| time | `sdk_now_ms()`, `sdk_today()`, `sdk_wake_after(node, delay)` | the clock of the last frame record in milliseconds (never a system clock), whole days since 1970-01-01, UTC, from the last frame record's `wall` (0 before the first frame record or when no engine context is active; the form then shows 1970-01-01), and a request for a frame record once `delay` ms have passed: `jui_engine_animating` stays true until then |
| busy | `sdk_await(node, slot)`, `sdk_awaiting(node)` | a component that stays busy from its own press until the agent answers (#1336): `await` after `sdk_action` (it does nothing unless the preceding `sdk_action` on that node sent an action), with the slot whose bound path is the answer (a slot not bound to a path: any write of the agent for the surface, but not before 1 s); `awaiting` is 1 until then, 10 s at most, and asks for its own wake-up |
| | `sdk_elapsed_ms(node, slot)` | the milliseconds from the Unix-ms time in `slot` (a number; a fraction of a millisecond is dropped) to the last frame record's `wall`, at most `UINT32_MAX` (about 49.7 days); 0 when the slot is not a number, the start is 0 or less or later than `wall` (so also before the first frame record), or the node is not in the frame. It reads no system clock, so a replay with the recorded frame times gives the same value: a Statistic's `since` |
| a11y | `sdk_a11y(node, role, slot)` | the node's accessibility role (`sdk_role_*`) and the slot of its name |
| | `sdk_a11y_state(node, flags, value_slot)` | after `sdk_a11y`: state flags (`sdk_a11y_*`: checked, disabled, expanded, live region...) and the slot of its value text (`sdk_slot_count`: none). With `sdk_a11y_invalid` or `sdk_a11y_disabled` the message of the node's first failing error check (`sdk_check_failed`) becomes its accessible description, unless the component gives one of its own later (`sdk_a11y_hint` with the scratch text). The core adds `focusable`, `focused`, the rectangle, the parent and the order, and `sdk_a11y_shortened` when its name, value or description did not fit the frame's text store (dropped or cut). The order of a node's a11y children is their tree order; `sdk_a11y_drawn_order` on the node makes it their drawn order instead (top to bottom, then left to right), for a container that places its children in another order than its data (a reversed Timeline). `sdk_a11y_positioned` on a list numbers its items: each child that is a text is told as a list item with its place and their count ("2 of 4"), as in Steps, and its description is told as the end of its name ("Cart, Done"), which every platform reads |
| | `sdk_a11y_name_from(node, source, slot)` | before `node` paints (a container calls it for its child in its own `paint`): when `node`'s entry has no name of its own, it takes the text of `source`'s `slot` (a FormItem's label names its field, like `<label for>`). At most 16 per frame; more are refused. `sdk_a11y` and `sdk_a11y_state` take any slot but `sdk_slot_count` (slots of 8 and more, option fields, the scratch) |
| | `sdk_a11y_hint(node, flags, source, slot)` | before `node` paints, as `sdk_a11y_name_from` (it shares its mark: one of the 16 per frame covers both): after `node`'s own paint, its entry gets the state `flags` (`sdk_a11y_required`, `sdk_a11y_invalid`...) and the text of `source`'s `slot` as its description (`sdk_slot_count`: none); an `@accessibility` description still wins. A FormItem passes its `required` and `error` state and its error, else help, text to its field. With `sdk_a11y_invalid`, every `sdk_box_field` the node draws gets `sdk_variant_error` (#789), so the field's border shows the error |
| | `sdk_a11y_child_state(child, flags)` | before `child` paints (a container calls it in its own `paint`): the flags (`sdk_a11y_*`: `current`, `invalid`, ...) are added to `child`'s entry when it is made, so a Breadcrumb marks its current level and Steps its current and failed step. At most 32 per frame; more are refused |
| | `sdk_a11y_row(node, row, column, role)`, `sdk_a11y_row_box(entry, point, size)` | in `paint`, for a row or cell the package draws itself (a DataGrid body): an a11y entry under `node` keyed by `row` and `column` (0 = the row itself, 1 and on = its cells), role `sdk_role_row`, `cell`, `columnheader` or any other; returns the entry for `sdk_a11y_row_box` (its rect; give it right after, a part out of view may lose its entry there) and the entry for the calls below, `sdk_node_none` when the frame's table is full (192 entries a frame, counted as refused; [limits.md](limits.md) says which stay). Give the visible rows only: a windowed list announces its full count through the position |
| | `sdk_a11y_row_text(entry, slot)` | the entry's name: the text of `slot` of its node (a slot, a row field from `sdk_row_field`, `sdk_ref_scratch`) |
| | `sdk_a11y_row_position(entry, axis, index, count)` | the 1-based row (`sdk_axis_vertical`) or column (`sdk_axis_horizontal`) index and count (0 = not given): `aria-rowindex`/`rowcount`/`colindex`/`colcount` on the web, `CollectionItemInfo`/`CollectionInfo` on Android, AT-SPI Table/TableCell on Linux |
| | `sdk_a11y_row_from(node)` | in `paint`, for a component that cannot tell all rows in view (a DataGrid, `sdk_a11y_row_cap`): the 1-based index, as given to `sdk_a11y_row_position`, of the first row to tell because a screen reader read on or back, 0 when nobody did. Tell whole rows from there on and mark the others `sdk_a11y_hidden`; the next key, press or scroll makes it 0 again (#1677) |
| | `sdk_a11y_row_level(entry, level)` | a tree item's depth (1 = top level; aria-level, Android `CollectionItemInfo` heading-free depth via the tree's nesting, AT-SPI level) |
| | `sdk_a11y_row_state(entry, flags)` | state flags of the entry: `sdk_a11y_selected`, `checked`, ..., and `sdk_a11y_active`: the entry is the active descendant (the cursor row or cell) while the focus target stays the node |
| | `sdk_a11y_description(node, slot)` | the node's accessible description (a Tooltip's text for its anchor); before or after `sdk_a11y`, and a description that does not fit still marks the node `sdk_a11y_shortened` when its entry is made |
| selection | `sdk_selection(node, slot, flags)` | in `paint`: the node's template items are selectable; the selection is the string list of item keys bound in `slot`; `flags`: `sdk_selection_multiple` (else one item at most). The core then makes every item a focus target, paints `sdk_box_selection` under a selected item and the focus ring on the focused one, announces items as list items with their selected state, and handles the gestures (below) |
| | `sdk_open_item(node, slot)` | in `paint`: the text in `slot` is the `id` of the item that is open; its row, a borderless Button row of a template, is drawn chosen (`sdk_box_mark`) and marked `sdk_a11y_current`; the last caller wins |
| | `sdk_selected(node, item)`, `sdk_select(node, item, how)` | whether item `item` (its index in the template's array) of a selection container is selected; apply a gesture to it (`sdk_select_only`, `toggle`, `range` from the anchor, `all`, `none`); 1 when the selection was written. For a package that draws its own rows (DataGrid) |
| shortcut | `sdk_shortcut(node, slot)` | in `paint`: the text in `slot` (`"Mod+S"`, `"Ctrl+Shift+P"`, `"Delete"`, `"F2"`) is a keyboard shortcut of the node; pressing it sends the node `key` with `sdk_key_enter` (its activation), without moving the focus (below) |
| keys | `sdk_modifiers()`, `sdk_escape_target(node)` | the modifiers held with the key or pointer being handled (`sdk_modifier_shift`, `control`, `alt`, `meta`, and `primary` for the platform's command key: Ctrl, or Cmd on Apple); in `paint`, the node that takes an Escape when nothing is focused and no overlay is open (the last one painted wins: a NavHost's system back) |
| host | `sdk_save_begin(node, slot, mime)`, `sdk_save_write(node, slot)`, `sdk_save_end()` | save bytes to a file of the user's (CSV export): `begin` names the file with the slot's text (≤ `jui_save_name_bytes`, 128) and its kind (`sdk_mime_csv`, `text`, `json`, `binary`), 1 when begun, 0 while another save is open or undrained; `write` appends the slot's text (a prop or `sdk_ref_scratch`) and returns the bytes taken, 0 when they do not fit the `jui_save_bytes` (8 KiB) stage, which the host drains once a frame (`jui_request_save`): write the rest on a later frame (`sdk_wake_after`); `end` closes it. Web: a Blob download (docs/web-driver.md, Host calls); the Android and Linux hosts follow |
| | `sdk_route_changed(node, slot, how)` | the app's route is now the slot's text (≤ `jui_route_bytes`, 256): `sdk_route_push` a new step, `sdk_route_replace` the same step, `sdk_route_back` one step back (a pop; the text is not used). The host records it (`jui_request_route`; web: `history.pushState` / `replaceState`); the way back (web `popstate`, Android back) comes as a `route` record, which the core gives this node as `sdk_event_route` with the route in the scratch (`sdk_write_text(node, target, sdk_ref_scratch)` writes it to the bound route) |
| action | `sdk_action(node, slot)` | send the action in the slot (A2UI `event` or `functionCall`) with the digest of the frame the user saw. A second action is a property whose name ends in `Action`, such as `queryAction`. 0: held back, because the page has just changed under the press, or because it was the first arrow key of a person who saw no ring yet (#1521); nothing was sent, and the same press may come again. So after a 0 a package changes nothing of its own. One that writes a value for the action asks first, with `sdk_slot_count` as the slot: that sends nothing and gives the answer the action would get. After a 1 it writes and sends; after a 0 it has written nothing, and undo and redo are as they were (CartLine, DataPager). 1: everything else, also when there is no action or the core answered it itself; a 1 does not say that something was sent |
| | `sdk_acts(node, slot, rows)` | 1 when the slot holds an action. When it holds none and `rows` is above 0, the agent is told once that at most so many rows are sorted or filtered without one (#1148); nothing is drawn |

## Package entry

```c
typedef struct { SdkConstrain constrain; SdkMeasure measure; SdkPaint paint; SdkEvent event; uint32_t value; } SdkComponent;
typedef struct { uint32_t name; SdkCall call; } SdkFunction;
typedef struct {
    uint32_t abi_hash; uint32_t catalog_hash; uint32_t component_count; const SdkComponent *components;
    uint32_t function_count; const SdkFunction *functions; uint32_t text_count; const char *const *texts;
} SdkPackage;
```

`value` of a component says which of its properties it writes: `sdk_value_slot` plus the slot, 0 for a component that writes none. The compiler
asks for it in every row (`-Wmissing-field-initializers`). When that property has no path (a value written in the page, a computed one, none), what a person does
would be kept nowhere, so the core keeps it away (#1500): the node gets no press, release, key, text, context or change event, only a text
editor still gets the press, for its caret. The first press, letter, Enter or Space that is kept away tells the agent, once for each component;
a press into a text editor does not, it only sets the caret. `sdk_drag_area` marks nothing, the tree says read-only and no platform keyboard comes; the focus and copying stay. The component
draws the rest: no caret, no list that opens (`sdk_writes`). A component that writes two properties names the one it cannot do without (DateRangePicker: `end`).
0 is for components whose work goes on without a path: a Tree with a fixed selection still opens its branches. `tools/scenario/explore/fixed.mjs` goes through all of them
([scenarios.md](scenarios.md#an-input-without-a-path)).

An input whose property is a number adds how large a number it can hold: `sdk_value_number` for 32 bits (it reads with `sdk_number`), `sdk_value_wide` for 2^53 - 1
(`sdk_number_wide`, `sdk_write_wide`). When the data holds anything else there, a text, a list or a larger number, the input is read-only just as without a path, and the
agent is told once, when the component is drawn: otherwise the next key would write a cut number back (#1543). No value and null are an empty input, which a person fills. A right
number frees it in the same frame. `sdk_holds(node)` is 0 meanwhile, for an input that keeps what a person has typed (MoneyInput).

Only the low 8 bits of `value` (`sdk_value_slots`) name the property. The bits above are other facts about a component, one bit each; `sdk_value_number` and `sdk_value_wide` are two of them. `sdk_value_lifted`: the component
lifts itself out of its place and stands over the page (`sdk_overlay`: Dialog, Sheet, Drawer, Toast); its `constrain` gets the height of the window, wherever it stands. A List builds only the rows from the first one in view on; such a
row it builds always, so that it opens however far the List is scrolled (#1539). `sdk_value_passes`: the component gives its whole place to the one child
it shows and draws nothing beside it (NavHost), or its whole height to each of the children side by side (ListDetail). Where it holds the page, such a child scrolls and not the component, so each page or pane keeps its own place (#1611).
`sdk_value_scrolls`: the component scrolls its own content and never measures higher than the place it gets (DataGrid), so the core does not ask for its
whole height again in every frame to see whether it has to move as a whole.
`sdk_value_open`: an input that goes on working without a path (Calendar turns its months): nothing is kept away from it, and the core still knows which value a required field asks for (`sdk_missing`).
`sdk_value_form`: the component is a Form container whose subtree bounds `jui_frame_try` for required fields (#1583).
`sdk_value_pair`: the component's value spans two consecutive slots, `slot - 1` and `slot` (DateRangePicker's `start` and `end`); when `slot` is bound, `sdk_missing` requires both bound slots to hold a value.

Bits 15 and 16 of `value` say which
children scroll in the component's own panel: `sdk_value_scrolls_all` (Select, AutoComplete) or `sdk_value_scrolls_rest`, all after the first (Menu, ContextMenu). The core
puts one node of its own around these children, always, with the component's row and item. `sdk_child`, `sdk_child_count` and `sdk_parent` look through it, so a package
never sees it. It counts as one more node of the page. Its scroll place is kept as state of the component, also in a snapshot, and is forgotten when the panel closes.

Both bits together (WhenInput) say that the component draws its panel itself and has no children. The node around holds one child, the face,
with the component's own row and item: `paint` and `event` are called for it as well as for the field, `constrain` and `measure` are not. The face is the
component's `sdk_child(node, 0)` and its `sdk_parent` is the field. The package places it with `sdk_place` at the panel's point and full size, or hides it while
closed. The node around clips and scrolls it.

A component without `measure` or `paint` makes the whole package refused (`jui_package_shape`), at the start and when it is loaded later.

Write descriptors with designated initializers (`{.abi_hash = sdk_abi_hash, .components = ...}`): fields appended later then stay zero
instead of failing `-Wmissing-field-initializers`.

A package brings components, functions or both: one with no components (`component_count` 0) is accepted when it has functions
(a functions-only catalog such as `edit`); one with neither is refused (`jui_package_shape`).

A frame runs three passes over the layout tree, level by level, with no recursion:

1. `constrain(node, max)`, parents first: give each child its largest size with `sdk_constrain`. A null `constrain` passes `max`
   to every child. `sdk_pack_mask` (65,535) in an axis means unbounded there: a List leaves its main axis unbounded, a Card keeps it
   so, a Column, Row or Card that is the root of a surface has an unbounded height because the page scrolls, and a component that
   measures to its content then takes its full size; a scroll container caps itself with `sdk_scroller`.
2. `measure(node, max)`, children first: return the node's size, reading the children's with `sdk_child_size`.
   A part of a Row that gets less width than it was offered is constrained and measured a second time with all that is in it, once in a
   layout however many Rows are around it (#1152): neither call may count on being the only one.
   With the `scroll` preference `desktop`, where a scroll bar stands at rest, a page or List whose content is longer than its box gives
   that content 8 px less width (`sdk_token_scrollbar_size` and an inset of 2 px); a Card has the room in its padding, and a Row or List that
   scrolls sideways is 8 px higher. That is known when the container is painted, so what is in it is constrained and measured once more
   then, before it is placed; a List with more items than are built is narrower from the start. A container that was narrower in the last
   frame is so from the start too, as long as its box is the same and its content no lower than when full width was shown not to be
   enough; otherwise it is measured at full width again. `size` in the container's own `paint` is the room for the content,
   `sdk_child_size(node)` its box.
3. `paint(node, point, size)`, parents first: place the children with `sdk_place` and draw.

`event(node, kind, argument)` takes input that the hit test or the focus routed to the node (`sdk_event_*`; keys are `sdk_key_*`,
text events carry one code point) and returns 1 when it used it. The arguments:

| event | argument |
|---|---|
| `press` | the pointer, packed as a point relative to the target rectangle of `sdk_focus` |
| `release` | not 0 when the pointer went up inside the target that took the press: the point of the lift, packed as for `press`, with its lowest bit set; 0 outside (cancel). A component with several zones in one target, as the check boxes of a DataGrid, sees here where the lift was (#1656) |
| `key` | an `sdk_key_*` |
| `text` | one Unicode code point |
| `scroll` | the distance in pixels in the low 16 bits (`sdk_pack_mask`); `sdk_scroll_back` scrolls back (up or left) and `sdk_scroll_sideways` marks the horizontal wheel or trackpad axis (a record with both deltas gives a vertical event and then a sideways one; a sideways wheel moves only horizontal scroll containers and a vertical one only vertical containers; a wheel record with only a vertical delta and Shift held is sideways, as browsers do, #684). `sdk_scroll_pan` marks a sideways touch or mouse drag: the core offers the travel not yet used, from the node under the press up its parents, and the handler returns the distance it used (0 for none, so the travel adds up); the first use cancels the press. Unused scrolls go to the parent |
| `context` | the point, relative to the target: a right press, a long press (`jui_long_press_us`, 500 ms held within `jui_scroll_slop`, timed by the pointer records alone (#1125): a move with a time 500 ms after the press fires it, a release says by its own time how long the press was, and the clock never decides, as a release may still wait in a busy page. The host therefore sends a `move` at the same point when the time is up and it has handed over all input before it; without it the long press comes at the release), or the context-menu key or Shift+F10 on the focused target (its middle) |
| `change` | 0. Sent to the frame's text editor once after an input record (a key, typed or committed text, an IME phase, a paste, a press, undo or redo) in which the core changed the text of its slot, whoever caused it; never for an agent's update. An AutoComplete that leaves editing to the core (`sdk_text_editor`) sends its action on it |
| `dismiss` | 0: a press outside (outside the caller's subtree for an anchored overlay, on the scrim for the top modal one); 1: the overlay stack is full and this, the oldest non-modal overlay, should close. 2: Tab or Shift+Tab left the overlay's non-trapping focus scope (a Menu's items): the core puts the focus back on the scope's opener and moves on from it in the key's direction, past the overlay (Ant, Material). Sent to the node that called `sdk_overlay`, not passed on |
| `route` | 0: the way back (a platform `route` record) reached the node that last called `sdk_route_changed`; the route is in the scratch (`sdk_ref_scratch`). Not passed on |

**Opened with the pointer, nothing is chosen (#1473).** When a focus scope appears and the last input was not a key (a mouse, a finger, or
nothing yet), nobody sees where the focus stands. So Enter and Space do nothing, Tab or ArrowDown shows the ring on the first target,
Shift+Tab on the last, every other key works from the first (ArrowUp goes to the last item of a Menu), but its first press only shows the ring:
what the component writes to the data or sends meanwhile is dropped, so a Slider keeps its value (#1521). A screen reader is told the Menu, Dialog or Popover itself instead
of a control in it. A trapping scope with no target in
it, a Dialog with only a text, has the focus itself, however it was opened, so Enter does not act on the page behind it. A text field that comes first shows its caret and has the focus as always. Opened with a key, the first target has the
focus and its ring. A component does nothing for this: it calls `sdk_focus_scope`.

**Focus (#44).** Tab and Shift+Tab visit the focus targets in reading order (top to bottom, then left to right) and wrap; a target
keeps the focus across frames by its component row and its item key. The item key of a template instance mixes the list it stands in
(its component id and, for a list inside an item, that item's key) with the item's `id` field (a string or a number, #1177) or, without
one, its index, so the same position in two lists that name one template is two targets (`frame.item`, #999). With an `id` the focus, a
held press and the kept state follow the item when the list is sorted or gets items in front, and go with it when it is removed. Of two
items with the same `id` the first has it and the second falls back to its index. A key, a text or a release that comes in
the same batch after an agent's data write or delete gets a frame first, so that it meets the items where they are now
(`core/engine/src/settle.c`). `@index` and the list window use the plain index
(`frame.index`).

**A press belongs to the picture the person saw (#1280).** A press that comes in the same batch after an agent's data write or delete
is looked up in the last frame. Then the core builds a new frame and gives the press to the same control where it is now, with the
point at the same place inside the control. The action therefore reads the new data. Nothing is pressed when the control is gone or
switched off, or when something new covers it. When there was no control under the point, no new one is pressed either, and the press
still closes an overlay it is outside of and lets go of the focus. In every case it can start a scroll or stop a glide. This holds for
the left and the right mouse button and for a finger. A second press counts as a double press when the control has not moved since the
first one. The hover follows the new frame. A press on a scroll bar takes
the bar where it was. A component
that draws many parts itself (the options of a ChoicePicker, the rows of a DataGrid) is asked which part is under the point when the
pointer comes down: `sdk_event_part`, the point as argument. It answers with a number that stays with the part, a hash of its key, or 0
for no part, and does nothing else. `sdk_pressed_part()` gives the answer back at the press and the lift.
Data that came in but are not drawn yet when a mouse comes down are laid out first, so the part is the one that lies there then (#1283).

**A finger means what stood there 200 ms before it came down (#1284).** A person needs about that long to see a change and to stop a
finger that is on its way. So when the agent changes the page, the core first keeps where each control and each row of a DataGrid
stands in the picture that goes (`core/engine/src/shown.c`), and a finger is looked up in the oldest picture that was still on the
screen in the last 200 ms. The press goes to that control or row where it is now. When it is gone, nothing is pressed, never what took
its place, and the page shows no line for it.
- **A press is carried to the page that takes the place of another.** When a surface is deleted while another one stands, each kept control
  that has an action, and a press that is held, go over to the control of the new page with the same id, catalog and type. The press counts
  there only if its action is the same, as below. A press that was already on its way when the page was deleted comes back as `ACT_LOST`
  with the number of its `action` record; the core presses the same control of the new page again, as Enter does, if its action has the same
  bytes. That holds for a finger or a mouse that sent one action, from the control's own action, on a control without parts (a Button, not a
  DataGrid). A control whose checks fail, that is busy or that lies under a dialog sends nothing, and the focus stays where it is. A lost press is not sent again after a newer action,
  after a key or typing, or after 2 s. The second of two presses on one control within 500 ms is not carried: the first may have brought the
  page, and nobody has seen the new one yet.
  Same id, type and bytes mean the same action to the core. So an action must say what it is about: a "confirm" without a `context` on one
  page after another cannot be told apart, and a press for the first may count on the second.
- What the person did counts as seen at once: after a tap, a key, a scroll or a new window size only the new picture counts. A menu
  the person opened takes a tap right away.
- **A mouse shows what it points at, so it never acts on something elsewhere (#1440).** When another control, row or part stood under it
  200 ms before, because the page moved, nothing is pressed. The next click goes
  through. A control that moved a little and still lies under the mouse with the same part takes the click. Moving the mouse is no act of
  the person here: it does not make the new picture count.
- When the page takes the control away from under a mouse that is held, the lift does nothing.
- **A double click never acts on two things (#1557).** Within 500 ms after a press that did something, a second press at the same place (up
  to 24 px away) is refused, by mouse and by finger, when the control, row or part of the first one no longer lies there and another one
  does. So the row that moved into the place of a removed one is safe. A wheel, a key or typing in between ends this:
  then the person moved on. Where the second press lands on nothing, such as beside a Dialog that the first one opened, it does nothing and
  says nothing. Presses on one control count at any pace. Rows without an `id` or `key` are told apart by their place, so the core cannot
  see there that the next row moved up.
- **A component that turns its parts is held to a word for all of them (#1654).** The days of a Calendar and a DateRangePicker, the numbers
  of a DataPager and the titles of Tabs keep their places while another month, page or set of tabs comes under them. Such a component
  answers `sdk_event_parts` with one number for all it shows: the first day in view and where it stands, the page and the number of pages,
  the tabs in order. The core keeps the number with the picture and asks again when the pointer comes down, at the lift and at Enter. When it
  differs, nothing is chosen; at the lift and at Enter the agent is told. 0 means that nothing is to be
  compared: every other component answers that. While a pointer is down the argument is 1, else 0. Tabs answer 0 then, because they choose the
  tab that was pressed wherever it lies now, and so does a Calendar that holds a day: it takes that day whatever month comes meanwhile.
  What the person turned is no change here.
  The word is for all parts together, so some presses are refused that would have meant the same: on a tab when another tab comes at the
  end, on "next" of a DataPager when the agent changes the page or the number of pages, on "next" of a Calendar when it changes the month.
  Nothing is better than another day. The Keypad has no word: its places always mean the same digits.
- A component with several parts that does not answer `sdk_event_part` is pressed where the mouse stands, on whatever part came there.
  `press.mjs` finds such a component (`named_parts`).
- A picture is kept at most every 40 ms. In the worst case the agent changes the page 39 ms after the last kept picture: that picture
  is not kept, and the finger is judged by its neighbour, up to 40 ms off.
- The core keeps six pictures and 200 controls in all ([limits.md](limits.md)). A page with more than 33 controls in view has fewer
  pictures and so a shorter memory; what does not fit at all is judged as it stands now.

**An action whose data have just changed is not sent (#1334).** With each control the picture keeps a hash of its action, the context
evaluated. A finger, a mouse, Enter and a screen reader's activation are held to the hash of 200 ms before; at the lift or the key the
action is evaluated again. When the two differ, nothing is sent and the agent gets
an `INVALID_ACTION` error "Not sent: the page has just changed". For a ChoicePicker the hash is that of the option the keyboard stands on: when it is gone,
Enter chooses nothing.
- For 500 ms after a refusal the same control refuses again, whatever its data say now: the second click of a double click was decided
  before the change could be seen. Pressing on does not make the time longer, and the agent gets no second error. A held Enter or Space never
  sends after a refusal, only a new press of the key does.
- From then on, within 5 s, the next press on the same control goes through, whatever has changed meanwhile: the person has seen the page
  and decided again. So a page whose values never rest can still be used. After that press, after 5 s or on another control the check is
  fresh.
- Choosing a row of a DataGrid is never refused, only its action is.
- What the person did, another row's data and a value that is not in the context stop nothing.
- A finger on a control that was not there 200 ms before does nothing, without an error.
- The hash has 16 bits: one changed byte is always noticed, two actions that differ in more look the same once in 65,536.
- What is compared is what would be sent: a function in the context counts with its result. `@index` changes when a row comes in front,
  so an action that names its row by index is stopped, one that names it by id is not.
- Put the version of the thing into the context (of the row, of the post), not a counter of the whole page: with a counter every message
  stops every action.
- The time comes from the `frame` record alone: a host sends it before the messages of that frame, as the web and the native host do.
  Behind them, a message counts as old as the frame before, and a change that just came is not noticed.
- It is a help for the person, not a lock: what it does not see stands in [limits.md](limits.md#what-is-lost-is-said). An approval should
  still carry a version that the server checks.

**A page that is deleted (#1292)** takes its press, its focus and the open overlays with it, and with the focus goes the phone's
keyboard. To change a page while a person types into it, update its components; do not delete the surface and create it again.

Tab into a text editor selects its whole text, as browsers do; a press places the caret. A focused node that turns disabled keeps
the focus and its ring (#1179): Enter and Space do nothing on it and never reach another control, Tab goes on from its place, and
once enabled it works again at once. A focused node that is hidden or removed leaves nothing focused, except that a removed child lifted over the page (`sdk_overlay_children`) returns focus with its caret at the end to its parent when that parent is still shown, allowed by the scopes and a target; Tab goes on from the place a
removed one had, and from the start when the node is only hidden (another page or panel). After a finger's press, a field that is
enabled again opens the soft keyboard only at the next tap. A control counts as disabled here when `sdk_disable` covers it or its
accessibility entry says so.

**Key codes.** A key record's `code` is the logical key ([records.md](records.md)): a character's Unicode scalar (letters in either
case), or `records_key_named_base` plus the index of a named key (Enter 0, Backspace 1, Delete 2, Tab 3, Escape 4, arrows 5–8, Home 9,
End 10, Page Up 11, Page Down 12, Context Menu 19, F1–F12 20–31: the generated `records_named_*` table in `records/`). `core/engine/src/convert.c` turns code and modifiers into `sdk_key_*`.

**By finger (#1098).** A finger's press (`records_button_touch`) reaches nothing at the first contact. The control shows its pressed
look, and at the lift, when it is still a tap, the core does all of it at once: focus, `sdk_event_press` at the point of the first
contact, `sdk_event_release`, and closing what lies open beside it. It is a tap while nothing scrolled and the finger stayed on the
control, and lifts on the part of it that it pressed (see below); on a text field and on empty ground, while it moved no further than `jui_scroll_slop`. A finger that stops a glide is no tap.
A long press takes the focus after `jui_long_press_us`. What is pressed is the
control of the first contact, at the same spot of it, also when the page moved it meanwhile; when it is gone or
is covered by a dialog or a panel, nothing is, and never what slid under the finger. A press on an open panel keeps that panel too, wherever it moves before the lift, and a press beside it stays beside it; when that panel is gone before the lift, nothing is pressed and the same line is shown (#1328). A panel that opens after a press on empty ground stays open at the lift. A control that a text pushed out of the window,
downwards or to the side, still acts (#1296). Two cases do nothing: a row of a List that is so far out that the List no longer lays it
out, and a control that went out of the window at the top. Here a finger and a mouse
differ: a mouse button lifted beside the control it pressed is no click, as in a browser, also when a sorted List moved the control away. A
finger's tap goes to the item it began on, wherever that stands now: a tap is shorter than anybody can react to the change (`touch_sorted`,
`item_id`). A press held for `jui_long_press_us` or longer, by finger or by mouse, is taken away only by a long press that did something: it
opened a menu, toggled a row or selected a word. Else the lift presses, when the control is still under the finger (`held_press`, #1230).
A finger that moves on is decided by its first way past the slop, for the whole touch (#1082, #1099). Up or down goes to the innermost
part that scrolls that way. Across goes to the `sdk_drag_area` it began on (first the press at that point, then `sdk_event_drag`), else to
a component that takes `sdk_scroll_pan`, else to the innermost part that scrolls across. When nothing takes the first way, the other way
has the finger: a thumb that starts in an arc still scrolls the page. A finger held first on a drag area has it for
every way, and opens nothing there. The mouse has a drag area from the press on.

**Text editors (#126).** The core does the editing of the focused text editor itself, so every package gets the same behaviour:

- Keys, before any package sees them: arrows step by grapheme cluster (and collapse a selection), Ctrl or Alt with an arrow by word,
  Home and End to the ends (Meta with an arrow, Ctrl with Home or End too), Shift with any of them selects, Ctrl+A selects all,
  Backspace and Delete erase a cluster (Ctrl or Alt: a word) or the selection, Ctrl+C, Ctrl+X and Ctrl+V copy, cut and ask for a paste
  (Meta on macOS). Words come from `text/edit` (`jui_host_text_move`). Up, Down, Enter, Escape and Tab still go to the packages.
- Text: committed text reaches the package as `text` events, one per code point, so a package filters what it accepts (a number field);
  the core replaces the selection or the composing region with it.
- Composition (text phases of [records.md](records.md)): `preedit` writes the composing text into the field in place of the composing
  region (or the selection) and keeps it as the region, underlined under the text with the caret box style; an empty preedit removes it;
  `commit` replaces the region; `delete_surrounding`, `selection` and `compose_region` act on the field's UTF-8 bytes.
- Pointer: a press places the caret (the package's own `press`), a drag from it selects, Shift with a press extends the selection, a
  second press within `jui_click_us` and `jui_scroll_slop` selects a word (and a drag from it extends by whole words), a third all (and a
  drag from it keeps all selected), and a long press selects a word instead of a `context` event.
- By finger (`records_button_touch`, #677) the press itself does nothing to a text field: a drag that starts on it scrolls the page and
  leaves focus, caret and selection alone, also when it starts on the selection. The lift without a drag is the press: it focuses the
  field and sets the caret, the second selects the word, the third all. A long press focuses the field and selects the word, and
  dragging on from there extends the selection (`touch_field`). When the field gets the focus only then, the core builds a frame before it looks
  for the word: where a field's text begins is known once it was drawn as the editor (#1504, `touch_first_long_press`).
- After an input record that changed the editor's text, the core sends the editor node `sdk_event_change` (one per record), so a
  package that leaves the editing to the core still learns of every change (an AutoComplete asking the agent for suggestions).
- Read-only editors select and copy but never change, and draw no caret; disabled ones neither change nor select; a limit refuses what would make the text
  longer than it; masked ones never copy or cut, and their word steps go to the ends.
- A `sdk_box_selection` box paints under the text its node drew before it.
- Caret, selection and composing region live in the core's focus state (code points), so they survive new frames and data-model
  updates; a shorter text clamps them. `jui_frame_edit_state` gives a platform the field's text (empty when masked), selection and
  composing region in bytes, the caret box (the `sdk_box_caret` the editor drew) and the flags, for an IME's surrounding text and
  autocorrect; `jui_frame_selection` the selected text. Copy and cut leave the text in `engine.clip` and the request
  `jui_request_copy`, Ctrl+V `jui_request_paste` (`jui_engine_take_requests`): a native platform answers with the clipboard, a browser
  handles both itself (docs/web-driver.md).

**Selection (#130).** One selection model for collections, in `core/frame/src/selection.c`; gestures in `core/engine/src/collection.c`.

- **Keys, not positions.** The selection is the list of item keys in the data model at the container's binding, so it survives the
  List window (items out of view stay selected), scrolling and agent updates that move items. An item's key is its `id` field (text of
  a string or number), an item that is not an object is its own key, and an item without `id` is keyed by its index. Holes of a windowed
  array have no key and are never selected.
- **Pointer.** A click selects only the item, Ctrl (Meta) and a click toggles it, Shift and a click selects the range from the anchor;
  the selection is written on release inside the item, so a drag that scrolls does not click. A long press toggles the
  item in a multiple selection (touch), instead of a `context` event, and its lift does not click; in a single selection it stays the context gesture.
- **Keys** on a focused item, before any package: Up and Down (Left and Right in a horizontal List) move to the next item and select
  only it, with Shift extend the range from the anchor, with Ctrl (Meta) move the focus only; Home and End go to the ends, also past the
  built window (the List scrolls there); Space toggles (single: selects), Shift+Space selects the range; Ctrl+A (Meta+A) selects all
  (multiple only). Other keys (Enter, Escape, Tab) go on as usual. A text editor or a button inside an item keeps its own keys and
  presses: only a focus on the item itself selects.
- **Tab** enters a selection container once: at its focused item, else at its first built item; Tab from an item leaves the container.
- **Anchor**: the item last clicked, toggled or moved to without Shift; it lives in the focus state (`focus.anchor`), so snapshots keep it.
- **Writes** are local data-model writes of one input record, applied as quiet batches: selection is view state, so it never enters the
  undo history (and never clears it). A gesture writes at most `jui_selection_keys` (256) keys.
- **A2UI.** Basic `List` takes the JUI extension properties `"juiSelection": {"@path": "/selected"}` and `"juiSelectionMode": "single"
  | "multiple"` (default single); the engine registers such a List until Basic calls `sdk_selection` itself
  ([`scenarios/basic/selection.jsonl`](../scenarios/basic/selection.jsonl)).

**A2UI `@accessibility` (#45).** A component's `@accessibility` object (A2UI v1.0 common types) applies after the component's own
`paint`, in any catalog: `label` replaces the accessible name the component gave, except that Basic `Video` and `AudioPlayer` keep their
not-playable caption after the label and a comma (#649; the engine's `parts_keeps_name`) (a component that announced nothing gets a `group` node
with that name), `description` adds an accessible description, `hidden: true` sets `sdk_a11y_hidden` and `live` (`"polite"`,
`"assertive"`) the live-region flag. Each member may be bound (`{"@path": ...}`). The object is kept in its own component field, not in a
part's slots, so no package has to read it.

**A press counts where it lifts (#1622).** By finger and by mouse: when the pointer moved further than `jui_scroll_slop`, the part under the
lift must be the part under the press. From 7 to 9 on a Keypad, or from one day of a Calendar to another, does nothing; inside the same
part, and back on it, it presses. The part is what the component answers to `sdk_event_part`; one that names no parts is one part. A
pointer that stayed where it was presses what it began on, also when that has moved away under it (`item_id`).

**Shortcuts (#131).** A frame keeps the shortcuts its nodes declared (`sdk_shortcut`, at most `jui_shortcut_cap`, 32); the text is
modifiers and one key joined by `+`, case-insensitive: `Ctrl`/`Control`, `Shift`, `Alt`/`Option`, `Meta`/`Cmd`/`Command`/`Super`, and
`Mod`/`Primary`, the platform's command key (`engine.primary_modifier`: Control on Linux, the web and Android; a macOS driver sets it to
Meta); the key is a letter, digit or other ASCII character, `Space`, `Enter`, `Escape`, `Delete`, `Backspace`, `Insert`, `Home`, `End`,
`PageUp`, `PageDown`, the arrows (`ArrowUp` or `Up`, ...) or `F1`–`F12`. A text that does not parse declares nothing. A key record goes,
in this order, to:

| Scope | Gets the key when |
|---|---|
| the focused item of a selection container | it is one of the selection keys (above) |
| the focused text editor | it maps to an editing key (arrows, Home, End, Backspace, Delete, Enter, Ctrl+A/C/X/V/Z/Y, ...), or it has no Ctrl, Alt or Meta (typing) |
| the shortcut table | a shortcut of the same key and modifiers (Shift counts) whose node is shown and inside the active trapping focus scope (an open modal hides the page's shortcuts); of several, the one whose nearest common ancestor with the focused node is deepest, then the one declared last (overlays are painted after the page) |
| the focused node and its parents | as before (`key` events, then undo/redo and scrolling) |

So a text field keeps Delete and Ctrl+A while `Mod+S` still saves from it, and a shortcut without Ctrl, Alt or Meta (`Delete`, `F2`)
works everywhere but in a text editor. **A2UI:** Basic `Button` takes the JUI extension property `"juiShortcut": "Mod+S"`; the engine
declares it for the Button, so the shortcut runs the Button's action ([`scenarios/basic/shortcuts.jsonl`](../scenarios/basic/shortcuts.jsonl)).

**Undo and redo (#127).** Every local data-model write (a text editor, `sdk_write_*`, `sdk_list_*`, `sdk_option` choices) is an undo
step in one bounded history (`JuiHistory`, `jui_history_cap` changes in `jui_history_bytes`), except: local text (`sdk_ref_local`),
selection writes, masked editor writes (#909), and any write preceded by `sdk_history_quiet(node)`. A package that writes something the
person did not type or choose calls `sdk_history_quiet` first. Writing a panel's `open` flag leaves no step (`Popover`, `Menu`, `Select`,
`DateRangePicker` and `WhenInput` on open and close; `Dialog`, `Sheet`, `Drawer`, `Toast` and `Palette` on close, where the package writes it),
nor do `Palette` writing or restoring `chosen`, `ListDetail` clearing `chosen` on Escape, `Calendar` turning `month`, the `Dock`, the `DataGrid`
when its header box clears more than 256 rows, the `DataPager` for a page that a new size leaves as it was, or a held key of `CartLine` or `Keypad`.
Opening or closing an entry of a `Tree` is still a step. A change is a pair of record runs: the `data_write` / `data_delete` records that put back the values its paths had before, and
the `data_write` / `data_delete` records it applied, so undo and redo apply records and replay sees only the keys that caused them.

- Grouping: writes to one path caused by one input record form one change (a paste, an IME commit, a component's batch). Typing into the same text
  editor joins the previous change while the caret has not moved since, and a new change starts at each word (a non-space typed after a
  space); erasing joins erasing the same way; the preedits of one composition and its commit are one change. Taking an
  item out of a list never joins another change (#2124), except after `sdk_history_join`. Anything else is a change of its own, and a new change drops what was undone.
- Keys: Ctrl+Z (Meta+Z) undoes, Ctrl+Shift+Z (Meta+Shift+Z) and Ctrl+Y redo, on the focused node's surface (no focus: the surface of
  the history), when no package used the key. Undo in the focused text editor puts the caret at the end of what changed.
- When data from outside change the text being edited, the caret and the selection go with the text (#1222): the common beginning and the
  common end of the old and the new text stay, and a place in the replaced part, or exactly where text is put in, goes behind the new
  piece. The start of a selection stays before what is put in at it.
- `sdk_history_step(node)`: what is written next is an undo step of its own and does not join what the same input already wrote (a date field rewriting a dotted date, #1366).
- `sdk_history_quiet(node)`: the next write call is not recorded in the undo history and leaves the undo and redo stacks as they are (a write a package makes on its own, such as Dock's `change` line). It is cleared by that write call—even if the slot is unbound or `sdk_ref_local`—and at the end of the callback.
- `sdk_history_join(node)`: the next write call joins the previous undo step when it came from the same input record (different paths or list changes in one press, such as `DateRangePicker`'s two dates and `DataGrid`'s select-all). Its before-records run in reverse order so undo and redo keep list order. If the combined step does not fit, neither write is kept and further joined writes of that input are dropped. A write without the call after a joined step is a step of its own, also to a path the step holds. Cleared like `sdk_history_quiet`.
- `sdk_undo(node)`, `sdk_redo(node)` (1 when something changed) and `sdk_history(node)` (`sdk_history_can_undo`, `can_redo`) act on the
  node's surface, for a catalog's `undo` and `redo` functions and to enable their buttons.
- A write by a masked editor (`sdk_editor_masked`) is not recorded (#909) and drops what was undone. If the history has a change of the same
  path, or of one above or below it, the whole history is forgotten and its bytes are cleared, so undo never mixes the two. Undo and redo
  keys do nothing while a masked editor has the focus.
- Overflow: when a change does not fit, the oldest changes are forgotten until it does; one that does not fit an empty history clears it.
  A write whose path held an object or an array (one that cannot be put back by a scalar record) clears the history too, and so does
  an undo or redo of a list item that is refused, because a later step would go by a wrong place (#2124, #2137). Any
  other write that is refused leaves the history as it is.
- The rule for agent updates is **clear**: an agent's `data_write` or `data_delete` on the history's surface, or deleting the surface,
  forgets the whole history, so undo never puts back a value over one the agent set. The history follows one surface: a local change on
  another surface starts a new history.

**A late answer takes no letter away (#1610).** The core remembers what the person has typed over since the last action, in the last 8 fields
that were typed in. When the agent writes one of these older values to such a field, alone, with its list or with the whole model, the field
keeps the person's text, its caret and an open composition.

- The value from before the first letter holds until 30 s after the last key in that field, the values in between for 3 s. In a field that
  sends an action with every letter (AutoComplete) those hold 30 s as well, because the agent was told them.
- When the person chooses an option of an AutoComplete, the choice stays against the earlier letters for 30 s as well, but an empty text
  from the agent clears the field (#1788); fields typed in after that are safe as before.
- It ends when the agent sends the newest value, when any other component sends an action, and when a surface is deleted. So a chat that
  clears its field after a send is empty.
- **A value the field never held shows at once,** and what was typed since is gone with it ("sofia b", and the agent corrects "sofia" to
  "Sofia"). The caret stays behind the same letter. So do not correct a field while it is typed in; answer on the action.
- To set a field back to what stood there a moment ago, answer an action, or write another value first and then the old one. A limit belongs into the field's `@checks`, not into a late write.
- A row of a list is known by its `id`: put `id` before the row's other keys. A row that has moved to another index loses the letters
  typed since, as before.
- A late value alone leaves the undo history as it is; a list or a whole model clears it, as every update does.
- A `true` or `false` is never remembered: an overlay that Escape closes while the focus is in one of its fields opens again when the
  agent says so (#1992).
- A secret is remembered by its length only. A path of more than 80 bytes, a ninth field, and texts that together are longer than 4.6 KB
  are not protected.

Press, key and context events that a node does not use (its `event` returns 0) go to its parent, and so on up: a press on a plain
anchor reaches the Popover around it, Escape in a field reaches the Dialog. With nothing focused, Escape goes to the caller of the
top overlay that is no toast (#890). The platform's back button arrives as Escape. Overlays stack by layer (modal, toast, anchored) and then in the order they
opened, at most `jui_overlay_cap` (8); the engine keeps them across frames by the caller's row and item.
Hover follows pointer moves over `sdk_focus` targets; a pointer cancel (the pointer left the surface) clears hover and cancels a press. When a
wheel or a glide moves the content under a resting mouse, the engine tests the kept position again in the new layout (#868), so the row that
comes under the pointer is hovered; a touch keeps no position. The mouse cursor follows the hovered target's role: a role is all a component
gives for it unless it calls `sdk_hover_takes` for the part under the pointer, and a drag area (`sdk_drag_area`) on a `columnheader` gives the column resize cursor, on a `log` the pointer (the LogView's "Jump to end" bar).
Tab and back-tab move the focus between the `sdk_focus` targets in reading order (top, then left); they never reach a package.
From a target whose parent has lifted its children over the page (`sdk_overlay_children`) and is a target itself, Tab starts at that parent, so it leaves a Select or AutoComplete list in one press. When Tab itself brought the focus there, as into a list that always stays open, it goes on to the next child.
After a Tab the engine scrolls the focused target's nearest scroll container so the target is in view, in whole target steps.
Wheel input goes to the innermost scroll container under the pointer that can move, and what it cannot use goes to the containers
around it; only then does `sdk_event_scroll` reach the packages. A finger reaches a component with rows of its own by `sdk_scroll_rows` and `sdk_event_rows`. A pointer that moves more than `jui_scroll_slop` pixels after a press
(10 in the iOS feel, [gestures.md](gestures.md#how-an-ios-list-scrolls)) in a scroll container drags it and cancels the press (`release` with 0); on release the speed from the pointer records' times keeps
it gliding on later frame records, so replay gives the same offsets; with reduced motion (the `preferences` record, #132) it stops where
the finger lifts. Page up and down, arrow up and down, Home and End that the
focused package does not use scroll the focused target's container, or the first container when nothing has the focus.

**Package functions.** A catalog's client-side functions (A2UI `functionCall`, for example nav's `navigate` and `back`) are the
package's `functions`: each names its function by an index into `texts`, the package's table of constant strings (function names,
argument keys, data-model paths; at most 255 bytes each). When `sdk_action` finds that its slot is a call of a function of a package
catalog (the call op's catalog index) and the package has a function of that name, the core runs `call(node)` instead of sending an
action: inside it, `sdk_argument(text)` reads the call's arguments (evaluated in the node's data context) and `sdk_model(text)` names
data-model paths, so

```c
static uint32_t navigate(SdkNode node) {
    if (sdk_number(node, sdk_argument(text_replace)) == 0) {
        sdk_list_push(node, sdk_model(text_stack), sdk_model(text_route));
    }
    sdk_write_text(node, sdk_model(text_route), sdk_argument(text_key_route));
    return 1;
}
```

writes `/nav/route` and `/nav/stack` with no round trip. Outside a call, `sdk_model` reads the texts of the node's own package (a
NavItem navigating by itself). A function that computes a value writes it where an argument points, with `sdk_argument_path`:

```c
static uint32_t increment(SdkNode node) {
    uint32_t counter = sdk_argument_path(text_path);
    sdk_write_number(node, counter, sdk_number(node, counter) + sdk_number(node, sdk_argument(text_step)));
    return 1;
}
```

runs `{"functionCall": {"@call": "incrementCounter", "args": {"path": "/counter", "step": 5}}}` (A2UI conformance) as one local
write, recorded in the undo history like any other. Routing:

- One package per catalog. A call goes to the package bound to its catalog slot (the call op's `count`): the call's own
  `catalogId`, or the surface's default catalog when it has none. A package that brings only functions may bind to the Basic
  catalog (its `catalog_hash` equals the Basic slot's non-zero `catalog_hash`), so a host adds functions to Basic surfaces
  (`incrementCounter` in a Basic surface with no `catalogId`); a package with components never binds to Basic, whose components are
  the core's.
- A function is local in a slot when the slot's `catalog` record lists it (`functions`, [records.md](records.md#kinds)) or the
  bound package declares it. Every other call that is not a core function goes to the agent as an `agent_call`, whatever the slot
  (`JuiRoute.names`, `core/eval`). A listed function whose package is not registered yet sends nothing.
- The arguments are evaluated first, under the same rules: an argument that calls an agent function (`lookupAccount` of another
  catalog) sends its `agent_call`, and the package function does not run while that call is pending or after it failed (the
  failure is the usual `EXPRESSION_ERROR`); the user acts again once it is answered, and the cached answer feeds the call. The
  action is not queued.
- The engine keeps the local names as 64-bit hashes per slot, `jui_route_name_cap` (32) of them (`JuiEngine.route_names`; more are
  counted in `dropped` and go to the agent). On the web the descriptor's `functions`, `texts` and every
string must lie in the package's window.

**Packages other than Basic.** A `catalog` record whose id is not Basic gives its catalog slot its own catalog index, and the
core asks the driver for the package once (`jui_engine_wanted_catalog`; on the web the `host_catalog` command). Components of
that catalog arrive by type index (`type`) and set properties by key index (`key`, the property slot); until a package is
registered they lay out and draw as placeholders (#116): one control height across the parent's width, or the type's size hint, the placeholder box, an a11y
`group` with `sdk_a11y_busy`, no focus stop, their children hidden. The frame after the package binds lays out the real component. Binding counts as a change of the
content, so the line "Some content is not shown" goes by itself when the page fits then (#1664).
A type's size hint (its catalog component's `metadata.extensions.juiSizeHint`, `{width, height}` in dp, sent in the `catalog` record's `size_hints`) sets the placeholder's height and caps its width (0: that side keeps the default), so a package whose real size matches does not move the layout when it binds (`scenarios/packages/package_hint.jsonl`; the chart plots hint their 200 dp default height, NavigationRail and Drawer their width). The core keeps the non-zero hints of every catalog, at most `jui_size_hint_cap` (64; more are counted in `size_hints.dropped`). A child a component lists before its own definition arrives (A2UI progressive arrival) is mounted the same way: the core gives its id a pending row of the parent's catalog, drawn as that placeholder, and the definition, when it comes, fills that row in place, so the row, its state and its node stay the same. `jui_engine_register(engine, package)` checks the ABI hash, that every
component has `measure` and `paint`, and binds the package to every announced catalog whose hash (low 32 bits of the record's
`catalog_hash`) equals the package's; status `jui_package_*` (0 ok, 1 slot, 2 ABI, 3 catalog, 4 bounds, 5 shape). On the web,
`jui_web_package_register(slot, descriptor)` first checks that the descriptor and its component array lie inside the slot's
window (`jui_core_windows`, `core/src/windows.c`). No window is assigned yet: the package build (J18) fills that table, and
until it does every package is refused with 4.

**Images.** `core/draw` keeps a table of 64 pictures ([images.md](images.md)). An image draw in view whose key (a hash of the URL, the
size and the fit) is not there takes an entry and becomes a request (`jui_draw_image_request`: URL, number, size packed 16 + 16 bits,
fit). The web core sends it as `host_picture` and the render worker answers `jui_web_image_ready(number, loaded)`: 1 it is there, 0 it
failed, 2 a failed one may be asked for again. Until then, and after a failure, the placeholder box is drawn. Native drivers have no decoder yet, so images stay placeholders there.

**Accessibility updates.** `core/a11y` turns each frame's entries into the update the web driver's `host_a11y` takes
(docs/web-driver.md, "Accessibility"): ids stable across frames (from the component row and template item), parents, order,
device-pixel rectangles, name and value; only new and changed nodes, removed ones with the `removed` flag. An update is at most
4 KiB; what does not fit goes in the next frame (`jui_web_frame` answers bit 1, "again").

## Where it lives

`core/frame` defines every `sdk_*` function and owns the frame: layout tree, draws, text, clips, targets, accessibility entries,
focus and the outbox of actions. `core/engine` folds records into the tables and the data model, builds the layout tree (List
templates render only a window of `jui_list_window` items starting at the scroll offset; scrolling snaps to whole items) and
runs the passes. The Basic catalog is linked into the core: the engine calls its `jui_basic_components` table directly. Text
measurement goes through `core/host`; the core links only its header, and the final binary picks the implementation.
`//core/host:text` measures, wraps, places carets and hits with `text/layout` on the theme's faces (Noto Sans for Ant, Roboto for
Material, regular and strong, Latin, Cyrillic and Greek, plus the icon font; the `code` style draws in Noto Sans Mono, Latin and
Cyrillic, in both themes, files `jui_font_mono` and `jui_font_mono + 1`, then the theme's regular chunks); the binary hands it each font chunk
(`jui_fonts_add`; on the web the driver copies fetched chunks into the font window, docs/web-driver.md). While no chunk is there at all,
it measures with fixed advances and draws no text. A sign that no chunk has is drawn as U+FFFD, one for each grapheme cluster (a flag or a
family is one). When only a mark on a letter is missing, the letter is drawn alone. Signs without width (joiners, direction marks, variation selectors) draw nothing and take no room, and a space that no
chunk has, such as U+202F in a price, is as wide as the space (`text/layout/src/walk.c`, #1215). Each family has one fallback file (`jui_font_noto_fallback`,
`jui_font_roboto_fallback`): a face the platform found for a missing script (Android `AFontMatcher`, Linux fontconfig) joins
both weights of that family after its chunks, so the driver logs and adds it like a chunk (J17). Two more fallback files per family (`jui_font_noto_fallback_more`, `jui_font_roboto_fallback_more`) join after it; a font holds `text_face_capacity` (6) faces, so all three chunks and all three fallbacks join (a guard in `core/host/src/fonts.c` keeps it so). `//core/host:tokens` answers `sdk_token` from the theme
library (`theme/`: Ant or Material, light or dark, touch, comfortable or compact, contrast, motion and text scale from the
preferences record). `core/draw` turns a frame into the render lane's `render_list` through `render/paint`, the one path from frame
to display list (the web driver and the scenario runner both use it), and grows the glyph atlas until no glyph is missing. A
registered component package (J18) is called only through its descriptor's `constrain`, `measure`, `paint` and `event` (the
gate's policy declares exactly those four, `.github/ci/policy.toml`); `constrain` and `event` may be null. A
component marks the text style of its subtree with `sdk_ink` (a primary Button inks its label `sdk_style_inverse`, a borderless one `sdk_style_borderless`); body text below
it is drawn in that style.

## Enumerations

| Group | Values |
|---|---|
| `sdk_style_*` text styles | body, caption, strong, inverse, placeholder, link, error, borderless (the label of a borderless or text Button, `color_text_button`, #671), code (monospaced, at the body size, #604), added and removed (the success and error text colours in the monospaced face, for a LogView's `diff` lines: `color_success_text` and `color_error_text`, #1031), heading (a title without children, `font_size_heading`, #1364), note (the message under a control whose value fails a check: caption size in `color_error`, #835), title (`font_size_title`, #1364), heading_error (a failed figure in the size of a heading, `color_error`), figure (`font_size_figure` and `line_height_figure`, text colour, strong), chosen and chosen_caption (the words of the current destination, at body and caption size, `color_mark_text`, #1474), badge (the figure in a pill, caption size, #1474), quiet (body size in `color_text_secondary`: the earlier levels of a Breadcrumb, #1825), page (the number of the current page, bold, `color_mark_text`, #1777) |
| `sdk_box_*` boxes | surface, card, divider, button, button_primary, button_borderless, field, check_off, check_mark and check_mixed (a check box: square, corners of `check_radius`), check_on (a filled dot: a slider's thumb), radio_off and radio_on (the button of "one of several": round, `radio_size` across, with a dot when chosen, #1365), focus_ring, caret, selection, placeholder, popup (an anchored overlay panel: the theme's popup fill, no border, and the theme's `boxShadow` under it, #792), ink (black in every theme, square: what must stay dark whatever the theme, as the modules of a QR code on their white ground, #1363), mark (the ground of the current row of a Drawer), mark_sign (the pill around the icon of the current item of a bar or rail, nothing in Ant) and item (a row that is not current: nothing at rest, a ground under the pointer, in the shape of mark; #1474), page (the current page of a Pagination: in Ant the container colour with a border in the primary colour, in Material the colour of mark; #1777), day and day_warning (the frame of a day of a Calendar with `days: "boxes"`: no ground, a border of `focus_width` in the text or warning text colour, with a button's corners; `sdk_box_day` takes the error text colour with `sdk_variant_error`; #2193) |
| `sdk_token_*` | sizes: gap, padding, control_height, control_padding, radius, border_width, font sizes and line heights of body, caption, heading, title and figure, divider_thickness, check_size, check_radius (the corners of a check box: 4 in Ant, 2 in Material), radio_size (16 at comfortable density in Ant, 20 in Material), icon_size, card_radius (the corner of a Card and a Modal: 6 in Ant, 12 in Material, 16 in work touch and 12 in work otherwise), card_padding (on a phone the content padding, 16 or 12 at compact, #1367), focus_width, caret_width; colours: text, text_secondary, text_inverse, text_placeholder, primary (+ hover, active), border, background, container, fill_hover, divider, focus, selection, error, mask (the modal scrim), link (link text: its own slot, so a dark theme keeps white text on primary buttons while links stay legible), text_button (the label of a borderless or text button: the text colour in Ant, primary in Material, #671), success_text and error_text (`colorSuccessText` and `colorErrorText`, the added and removed line colours in a LogView, 4.5:1 on the container in every theme and mode, #1031), warning_text (`colorWarningText`, words in the `warning` tone), error_hover, error_active and text_on_error (the filled red Button under the mouse, pressed, and the words on it, #1484), popup (`colorBgPopup`: `colorBgElevated` in Ant, surfaceContainer in Material, the fill of `sdk_box_popup`, #792), mark, mark_sign and mark_text (the current destination: ground of a row, pill around an icon, words; `mark_radius` is the corner of all three boxes, #1474); chart colours: chart_1 to chart_8 (categorical, 3:1 against the container, 4.5:1 in high contrast), sequential_low and _high, diverging_low, _middle and _high (#61); motion (#135): motion_duration (the theme's mid duration in ms, 0 under reduced motion), motion_ease_x1, _y1, _x2, _y2 (its easing curve, thousandths); scrollbar (#298): scrollbar_size and scrollbar_hover_size (px), color_scrollbar_track (transparent where the theme shows no track) |
| `sdk_role_*` | none, text, button, group, image, checkbox, textbox, list, listitem, separator |
| `sdk_key_*` | enter, space, backspace, delete, left, right, home, end, select_left, select_right, select_all, tab, back_tab, page_up, page_down, up, down, escape, then (#126) word_left, word_right, select_word_left, select_word_right, select_home, select_end, text_start, text_end, select_text_start, select_text_end, erase_word_back, erase_word_forward, copy, cut, paste, undo, redo, select_up, select_down |
| `sdk_editor_*` | masked, read_only, disabled, number, own_keys, limit_shift, date, time, lines, decimal (the core reads what is typed or pasted and writes digits, one `.` and a `-` in front by itself: the node gets `change`, no `text` event; what is no number is refused; needs `number` too for the keyboard) |
| `sdk_selection_*`, `sdk_select_*` | multiple; only, toggle, range, all, none |
| `sdk_stack_*` | the `layout` word of the stack helpers: axis (bit 0), justify (`sdk_justify_*`, bits 1–3), align (`sdk_align_*`, bits 4–6), gap token (bits 7 and up) |

## Growth over spike #108

The spike had 13 functions. v1 keeps all 13: twelve unchanged (`sdk_child_count`, `sdk_child`, `sdk_child_size`, `sdk_place`, `sdk_number`,
`sdk_data_count`, `sdk_data_value`, `sdk_text_draw`, `sdk_rect`, `sdk_token`, `sdk_focus`, `sdk_a11y`; `sdk_text_size` gained
`max_width`) and adds what Basic needs: constraints and stack layout, per-node state, write-back, caret and edit for TextField, icons,
clips, focus query and actions. The descriptor's components gained `constrain` and `event`.
