# Basic catalog in JUI

The Basic catalog is A2UI v1.0's own (`https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json`). JUI draws it with the
components in `core/components/basic/`; this page lists only where JUI goes past the schema.

## Text

A `Text` wraps at its bounded width. In a place that is lower than its lines it draws only the lines that fit and ends the last visible
line with "…" (U+2026); a line that is too wide is cut the same way. Text that fits is drawn unchanged, and the accessible name keeps the
full text.

A `Text` that holds the page is not such a place (#1611): as the whole surface, as the page of a `NavHost` or in a tab it keeps all its lines
and scrolls when they are higher than the window (`scenarios/basic/text_page.jsonl`, and `text_truncation.jsonl` in a window of 180 x 52).
Whoever wants "…" gives it a place of its own that is too small, as a component of a package does with `sdk_place`. The catalog has no
property for a number of lines.

**Headings (#1364).** A2UI lets a Text carry simple Markdown. A text of one line that begins with one to six `#` and a space is a heading:
`# ` is the title of a page, `## ` and deeper the heading of a part. The signs are left out where it is drawn, measured, named and copied,
its role is `heading`, and it leaves space above itself (`sdk_heading_space`). A paragraph that begins with `# ` by accident becomes a
heading too. These stay as they are: `#1 table` (no space), seven signs, a text of more than one line, and what a person types into a
TextField. The rest of Markdown is not read yet (#1374). `scenarios/basic/text_heading.jsonl`.

**`juiSize` (title, figure).** A Text may take a size from the page or a path: `title` is the style of a first heading (`sdk_style_title`, strong);
`figure` is the new `sdk_style_figure`, text colour, strong, its own size and line height (`font_size_figure`, `line_height_figure`). It changes
the size and nothing else: the role stays `text`, never `heading`, a `juiVerbatim` Text still shows its signs and plain words, a heading ignores
it, and an unknown word leaves the body size. `juiTone` works with it and `juiStrong` changes nothing. A figure that does not fit on one line
in its figure size is drawn in the title size, wrapped; it never breaks inside a number. `scenarios/basic/look_cards.jsonl`.

**`juiVerbatim` (#1434).** `"juiVerbatim": true` on a Text draws, measures, names and copies the text as it stands: no heading, and
nothing else of Markdown; its role stays `text`. Use it where the page must show exactly what the data says: a message a person approves
before it is sent, a name or note another person wrote, a command or a file name. `scenarios/basic/text_verbatim.jsonl`.

## Tones (#1484)

`juiTone` gives a Text or an Icon one of five colours: `quiet` (matters less), `accent` (is going on, or stands out), `success`,
`warning`, `error`. A state such as "running" is no tone of its own: it takes `accent`. `juiStrong` draws a Text heavier in its own
size; it makes no heading. On a Button there is one tone, `error`: its action throws something away and cannot be undone (delete, void, discard).
The Button is then red in all three variants, filled for `primary`. It is not for "No", "Cancel" or "Close".

- **The words say it too.** A tone is never the only carrier of a meaning: a red "12" says nothing to a person who does not see the red, and
  a screen reader is told nothing about tone or weight (`a_tone_and_a_weight_say_nothing` in `core/engine/tests/accessibility_test.c`). Write "12 failed".
- **From the data.** Both may be a path, as a row of a List needs it: `"juiTone": {"@path": "tone"}`, or a call that chooses the word:
  `"juiTone": {"@call": "juiChoose", "args": {"if": ..., "then": "error", "else": "success"}}`. A word that is no tone leaves the part plain.
- **The ground decides.** On a filled or disabled Button and in a chosen row of a List the words take the colour that can be read there; their tone
  shows again when the row is no longer chosen. A borderless Button has no ground of its own, so a tone inside it stays. The same holds for an Icon; without a tone of its own it takes the colour of its Button's words.
- **A client that does not know the setting** shows the plain part.
- Each colour reaches 4.5:1 on page, card and panel, in light, dark and high contrast ([theme.md](../theme.md)); `looks_test` holds that.

`scenarios/basic/tones.jsonl`.

## Card asking for something

`juiTone: "warning"` on a Card (or a path to it) draws its frame in the warning text colour, same width, same room inside, on the ground every Card has. Any other word, or a word from the data that is not `warning`, leaves the plain Card. The tone says nothing to a screen reader: the Card's own words must say what is asked.

## The page

A `Column`, `Row` or `Card` that is the root of a surface is the page. It fills the window and scrolls when its content is higher, so it
gives its children an unbounded height: a Form, a Calendar or a nested Column higher than the window keeps its height and the page scrolls
to its end (#970, #967). When the surface fills the window, a root `Row` gets `card_padding` free at the sides and none above and below
(only a root `Column` keeps space above its first part and below its last one).
  A `Row` with a `weight` in it, such as a side menu beside a long page, scrolls as one when the page in it is a plain `Column`, and the
  menu goes along. Put the long part into a `List`: then the menu stands still (`page_weighted.jsonl`).

- A long Text in the page grows with its lines, so all of it can be read. Only a Text that is the root itself is bounded by the window and
  ends in "…".
- A List, a DataGrid or a LogView in the page scrolls itself and is never taller than the window; it lays out only the rows in view. With a
  `weight` it takes the height that is left, so a button bar after it stays at the foot. `scenarios/basic/page_fill_*.jsonl`.
- Where such a List stands in a page that scrolls too, a wheel or a drag over it moves the List first, and the page once the List is at its
  end. `scenarios/basic/page_nested_list.jsonl`.
- A `Column`, `Row` or `Card` that gets its height from its `weight` in a Column, and the panel of a Tabs that is the page or has such a
  `weight`, follows the same rule: when its content is higher than its share it scrolls that content, and what stands after it keeps its
  place, so a button bar stays at the foot below a long form. When the content fits, nothing changes (#1041).
  A weighted part is never lower than its content or three controls (`control_height`), whichever is less; when that does not fit, the
  page scrolls (`weight_floor.jsonl`).
  A List, a DataGrid or a LogView in such a `Row` or `Card` ends where the `Row` or `Card` ends and scrolls itself: it gives way, down to the
  same floor, before the `Row` or `Card` scrolls. In a `Column` without a `weight` of its own it is at most as high as the `Column`
  (`given_row_lists.jsonl`, `packages/given_row_views.jsonl`, #1126).
  `scenarios/basic/weight_*.jsonl`, `scenarios/basic/tabs_scrolls.jsonl`.
- The parts of a `Row` are measured at the width they get, so a text beside a mark or a button has all its lines and the `Row` is as high as
  they are (#1152). A `Row` whose parts do not fit side by side goes on in a line below, as many as it needs, so it does not scroll sideways
  (#1127, #1128). `justify` and `align` hold for each line, so a part alone on its line stands at the start with `spaceBetween`, as in CSS,
  and at the end with `end`. The one exception: of exactly two parts with `spaceBetween` the second, alone on the next line, stands at the
  end, so that "to the two ends" keeps its meaning on two lines. What scrolls sideways is a `List` with `direction` `horizontal`.
  How far a part gives way before the next one goes below: one with a `weight` down to three controls (`control_height`), a `TextField` and a
  `DateTimeInput` never below their label; of the parts without a `weight` one in each line, the one that can give most, down to the same
  floor. A Button keeps its width, and so does a component of a package that takes less than it is offered (a Drawer, a rail) and has no
  `weight`. So of two long texts without a `weight` only the wider gives way and the other keeps its full width; give both a `weight` to
  share the line. A `Row` with a template shows at most the first 48 items (`jui_list_window`), in as many lines as they need.
  `scenarios/basic/row_share.jsonl`, `core/engine/tests/wrap_test.c`.
  Each `Row` breaks for itself, so the rows of one list may get different shapes at large text. A row that keeps one shape at every width
  has two parts: a `Column` with a `weight` that holds the words one under the other, and what stands at the end without a `weight`.

Scenarios for the first case: `scenarios/packages/form_low_window.jsonl`, `scenarios/packages/form_calendar_low_window.jsonl`.

## Tabs

The panel is as high as its content, at most as high as the Tabs is below its bar. When the content is a Column with a part that has a
`weight`, the panel takes all of that height, and the part gets what the others leave, as on a page (#1663). That Column may stand in a Card,
a NavHost or another Tabs. `scenarios/basic/tabs_panel_list.jsonl`.

The open tab is the component `child` names, not its place in `tabs`: when the agent puts a tab in front or takes another one away, the
page the person reads stays open (#1305). That holds from the first frame on, also before anybody chose a tab. When the open tab itself
goes, the one now in its place opens, or the first when there is none. A press goes to the tab that was under the pointer when it came
down; when that tab is gone at the lift, nothing opens. `scenarios/basic/tabs_moved.jsonl`.

Inside an item of a List the open tab takes one of the 256 entries for state of items (`jui_item_state_cap`, [sdk.md](../sdk.md)), also
when nobody chose a tab. When all are in use, the oldest entry whose item is not laid out goes: a Tabs that loses its entry opens its first
tab when its item comes back. Only when all 256 belong to items laid out now is there no entry for one more: that Tabs shows its first tab,
does not keep a choice, and the frame counts in `frame.refused`.

## List

A `List` scrolls its children along its `direction` and gives each one an unbounded height (a horizontal List: width), so every child
is as tall as its content: a Card taller than the screen keeps its height and the next child follows it (#840). A child that scrolls
itself in that axis (a List, a DataGrid, any component that calls `sdk_scroller`, [sdk.md](../sdk.md)) is the exception: it is
never taller (wider) than the viewport, like a nested scroll container, so it keeps its own scrolling and a wheel, drag or Tab
inside it moves it, not the outer List. `scenarios/basic/list_child_grow.jsonl`.

**Give the items an `id`** (#1177): a field `id` in the item's data, a string or a number, different for every item of the list. Then the
focus, a held press, what is open, and the scroll offset inside an item belong to that item: they stay with it when the agent sorts the
list, puts items in front or removes others, and they are gone when the item is gone. Without an `id` they belong to the position, so after
a sort Enter presses the Button of whatever item stands there now: a new item in front gives the press, the focus and the typed letters to the neighbour. The scenario runner finds a list of controls without ids (rule `item_identity`). Two items with the same `id`: the first one has it, the second is
treated as if it had none. An `id` that changes is a new item, so do not bind a TextField to it. Only the field named `id` counts: items that carry their name in
another field (`runId`, `key`) stay with the position as before, until their data has the same value in a field `id` too.
`scenarios/basic/item_id.jsonl`, `scenarios/basic/item_id_open.jsonl`.

### Rows

`"juiRows": true` on a `List` or a `Column` (a plain boolean written in the page, not a path) makes its shown children touch, with one thin
line (`sdk_token_border_width`) in the Divider colour (`sdk_box_divider`) between two neighbours and none above the first or below the last.
`"juiRowLines": false` (static boolean, true or left out by default) removes the line and the room it takes; rows still touch, keep their heights, their lead and the ground under the pointer.
A child without a size (hidden or an empty `Column`) is no row and gets no line. Each row is at least
`max(control_height, line_height_body + 2 * gap)` high (38 px on the desk, 48 under a finger) and grows with larger text. A Text, Icon, Image,
Row or Column stands in the middle with at least one gap above and below; every other child (Button, Card, a field, a part of a package, a
`List` or `Column` that has `juiRows` itself, or a `Row` or `Column` in which one such child is all there is to see, up to three levels deep, so that all its rows look like those around them) takes the whole row, and a Button keeps its focus ring inside it. With `juiSelection`, the chosen and hovered grounds fill the whole row from line to line, and a chosen
borderless `Button` uses body text ink for contrast. A `direction: "horizontal"` `List` ignores `juiRows`, a weighted child in a `juiRows`
`Column` keeps its natural height, a page `Column` with `juiRows` still scrolls, and the lines are not announced to a screen reader.
In such a container a borderless `Button` has no padding of its own at the sides: its content begins and ends where a Text of the same
container and a heading above it do, on a page, beside a menu, in a `Card`. Its grounds, focus ring and target, and those of a chosen row,
reach one `gap` further out on both sides as far as there is room (a list that scrolls lets them out to its sides, a window's edge does not).
A button alone stands at the edge the same way when a `Column` with `juiRows` holds it, also at the end of a `Row`.
In a borderless `Button` that is a row, the lines of a `Column` that holds only texts (a `Row` of several texts counts as one line), also of one in the `Row` of that `Button` or one more `Column` inside it, stand `sdk_token_focus_width` (3 px) apart, and a `Button` whose content is higher than one line is that height and one `gap` above and below, never lower than `control_height`.
While a `Button` that is a row has the focus, Up and Down go to the row above or below, in the same column, overlay and scrolling area (a
list whose content fits does not count as one), and Home and End go to the first and the last row of the container the focused row is a child
of, no further. A templated `List` reaches only the rows it has built:
Down goes on as more are built, Home and End go to the first and the last built row. With no row further that way, the key scrolls as it did.
A list with `juiSelection` keeps its own keys.
`scenarios/basic/rows.jsonl`, `rows_edge.jsonl`, `rows_beside.jsonl`, `rows_lines.jsonl` and `rows_lines_beside.jsonl`, `scenarios/packages/rows_phone.jsonl` and `rows_desk.jsonl`.

## TextField

- Editing belongs to the core's text editor (#126). TextField calls `sdk_text_editor(node, value, flags)` in `paint`. The core handles:
  - the editing keys: caret and word moves, selection, erase, select all, copy, cut, paste;
  - pointer selection: double and triple click, drag, long press;
  - IME and undo.
- TextField itself keeps only the placing of the caret on a single press. DateTimeInput takes any character, and shows what is wrong (below).
- In the `number` variant a comma is the decimal point and is shown as a point (#1799); the value written is a text such as `12.5`. A space or a
  currency sign typed beside the number is left out. Any other sign is refused, and "Only digits and one point or comma" stands below the
  field until something is deleted or replaced, or the field is left. Until then nothing more goes in behind the number either, so that `1/2`
  does not become 12. A second point stands in the text, `1.234.50`, and so does the note as long as it does: while one types nobody can tell
  yet whether the first was a group or the decimal point.
  A paste is taken as a whole. It may have a `-` in front, a currency sign at either end and groups of three digits, all parted by the same
  point, comma or space: `12,50 €`, `1.234,50`, `1,234.50` and `1 234,5` are 12.50, 1234.50, 1234.50 and 1234.5. Everything else, `1/2` too, is
  refused, and the old value stays. So is `1,234`, which is one number in English and another in German. `1.234` is taken as it stands: it is the
  field's own way of writing. A paste longer than `maxLength` is refused as well, never cut; at its `maxLength` the field refuses without a word.
  What a keyboard is still composing is shown while it is digits with one point and a `-` in front, and left out otherwise. A refused commit
  leaves the text alone and ends the composition; an empty commit deletes the composed text, as in every field.
- A TextField edits up to 4,096 bytes. A paste that is longer keeps what fits, cut between whole letters, and the field says "Too long: the rest
  was left out" where a failed check stands, until its text changes. A longer value of the agent is shown, read-only, with "Too long to edit
  here" (#611). `maxLength` is the page's own limit and stays silent, as in a browser. A line break never gets into a one-line field (#1300).
- `obscured` sets `sdk_editor_masked`: the text is drawn as bullets and is never copied. Its edits are not in the undo history (#909): undo and
  redo do nothing while it has the focus, and undo in another field takes back that field's edits only. If the same data path has edits in
  the history, because the field was shown before or another field is bound to it, the next obscured edit forgets the whole history.
  While the app shows the text (another `variant`), the field is an ordinary one, and its edits and the text before them are recorded.
- JUI extensions, not in the A2UI schema:
  - `readOnly` (boolean) sets `sdk_editor_read_only`. The text can still be selected and copied, but never changed.
  - `maxLength` (number of code points, 1 to 65,535) sets the editor's limit, so typing and pasting stop there.

## An input without a path

TextField, CheckBox, Slider, DateTimeInput and ChoicePicker write to the path in `value`. A value written in the page (`"value": "Ana"`), or a computed one, leaves them
nowhere to write, so the input is read-only (#1500): it looks as before and tells a screen reader that it is read-only; one can focus it, select and copy its text; a press, a key or a letter
changes nothing, no list opens and no keyboard comes up. Under the mouse it does not light up, and only a field for text changes the cursor. When a person tries it all the same (a press, a letter,
Enter or Space), the agent gets one `INVALID_ACTION` for that component: "The property this input writes has no path; the input is read-only". To let a person change it, give `value` a path and put the first value into the data model:
`{"value": {"@path": "/name"}}`. The inputs of the other catalogs do the same: Select, AutoComplete, MoneyInput, Calendar and DateRangePicker ([form.md](form.md)),
Keypad and CartLine ([pos.md](pos.md)), DataPager ([table.md](table.md)). `scenarios/packages/inputs_fixed.jsonl`.

## JUI extension properties

Every JUI extension of Basic, on its own component type only (strict mode too). The protocol's Basic table adds them after each
type's upstream properties (`tools/catalog/basic_extensions.json`, [records.md](../records.md#catalog-tables)), and the capabilities
advertise them as `org_simplesoftware_jui_basic`.

| Component | Property | Type | What it does |
|---|---|---|---|
| Text | `juiVerbatim` | DynamicBoolean | the text stands as it is: `#` signs make no heading ([Text](#text)) |
| Text, Icon | `juiTone` | `"quiet"` \| `"accent"` \| `"success"` \| `"warning"` \| `"error"`, or a path | the colour of the words or the sign ([Tones](#tones-1484)) |
| Card | `juiTone` | `"warning"`, or a path | the frame takes the warning text colour, same width and room, no other ground; its words say what is asked ([Card asking for something](#card-asking-for-something)) |
| Text | `juiStrong` | DynamicBoolean | the text is drawn heavier, in its own size |
| Text | `juiSize` | `"title"` \| `"figure"`, or a path | the size of the text: first-heading size or figure size; a figure too wide for one line uses title size wrapped; the role stays `text` ([Text](#text)) |
| Button | `juiTone` | `"error"`, or a path | the Button is red: its action throws something away |
| TextField | `readOnly` | DynamicBoolean | the text can be selected and copied, never changed (`sdk_editor_read_only`) |
| TextField | `maxLength` | DynamicNumber | the most code points the field takes, 1 to 65,535; typing and pasting stop there |
| Button | `juiShortcut` | DynamicString | a keyboard shortcut of the Button (`"Mod+S"`, `"Ctrl+Shift+P"`, `"Delete"`, `"F2"`): pressing it activates the Button without moving the focus (`sdk_shortcut`, [sdk.md](../sdk.md)) |
| Button | `juiBusy` | DynamicBoolean | while true the Button waits for the agent: it draws disabled with a progress mark before its label, takes no press, focus or shortcut, and is announced as busy and disabled ([busy Button](#busy-button-609)) |
| List | `juiSelection` | DataBinding only | the path the List writes its selection to (the core selection model); a literal or a call is refused |
| List | `juiSelectionMode` | `"single"` \| `"multiple"` | how many items can be selected (default `single`) |
| Column | `juiShown` | DynamicBoolean, or a check such as `required` | false or not known: the Column takes no room and builds none of its children ([Functions that compute](#functions-that-compute)) |
| Column, List | `juiRows` | boolean | children touch with one thin Divider-coloured line between them, no gap, at least `max(control_height, line_height_body + 2 * gap)` high ([Rows](#rows)) |
| Column, List | `juiRowLines` | boolean | `false` draws no line and leaves no room for one between rows of `juiRows`; true or left out keeps the line |
| TextField, CheckBox, ChoicePicker, Slider, DateTimeInput | `disabled` | DynamicBoolean | while true the input takes no focus, no tap and no change, draws the disabled look and is announced as disabled (ChoicePicker keeps it in slot 8, after `weight` at 7) |

## Functions that compute

*Ticket #2434.* Besides the functions of the Basic catalog, JUI knows these. They need no `catalogId`, stand in JSON and inside `${...}`, may be nested, and
are listed under `functions` in the capability `org_simplesoftware_jui_basic`. An argument with a question mark may be left out.

| Function | Arguments | Result |
|---|---|---|
| `juiAdd`, `juiSubtract`, `juiMultiply` | `a`, `b` | exact, so cents stay cents |
| `juiDivide` | `a`, `b`, `decimals`? (0 to 6, 0) | a divided by b, rounded |
| `juiShare` | `part`, `whole`, `decimals`? | part in percent of whole, rounded: 25 of 200 is 12.5 with one decimal |
| `juiEqual`, `juiLess`, `juiGreater`, `juiAtLeast`, `juiAtMost` | `a`, `b` | true or false; numbers by size, two texts letter by letter, so dates as `2026-12-29` compare rightly and `'9'` stands after `'10'`; a text beside a number is read as a number |
| `juiChoose` | `if`, `then`, `else`?, `unknown`? | one of the values; `unknown` when `if` is not known |
| `juiPick` | `value`, `from` (an object, JSON only), `otherwise`? | the entry of `from` named like `value` |
| `juiKnown` | `value`, `otherwise` | `value`, or `otherwise` when it is not known or an empty text |
| `juiSum`, `juiSmallest`, `juiLargest` | `values`, `field`?, `where`?, `is`? | over a list; the sum of an empty one is 0, its smallest is not known |
| `juiCount` | `values`, `where`?, `is`? | how many entries |
| `juiMoney` | `value`, `currency`, `grouping`? | minor units as an amount: 431050 is `4,310.50 €`; not known while the currency is not |
| `juiNumber` | `value`, `decimals`?, `grouping`? | a number as text without zeros at its end; with `decimals` always that many |

- **Not known stays not known.** A value that is missing or is no number, a division by zero, and a number or an intermediate result of
  4,611,686,018,427,387,904 (2^62) or more in its digits, true and false where a number is wanted, and a left out argument that is needed give null, never 0 and never a wrong number. So does every calculation with such a value in it,
  and a sum in which one entry lacks the field. `juiMoney` and `juiNumber` write nothing for it: put `juiKnown` around them with the words that stand there instead.
- **Rounding** happens once, at the end, to the nearest; exactly half goes away from zero.
- `where` keeps the entries whose field of that name equals `is`; without `is`, those whose field is true. It knows no less or greater, and it does not know
  which rows a page hides: rows hidden where `cents` is 0 are left out of a count by taking `juiCount` with `where: 'cents', is: 0` off the count of all.
- `field` and `where` are names of the entries' own fields, not paths; one that begins with `/` is read from the top of the data model.
- **A sum belongs outside the rows of a list.** `juiSum`, `juiCount`, `juiSmallest` and `juiLargest` read every entry each time, about 500 instructions an
  entry. Once a page that is nothing; inside each row of a List of 400 it is 400 times 400 entries for one changed cell. Let the data carry a value
  that every row needs, such as the total of a share.
- `not` makes true out of not known, as in the specification. Take the opposite comparison instead.
- A value is worked out again only when a record writes a path it reads.
- A text that `juiChoose`, `juiPick` or `juiKnown` picks is drawn where it stands and takes no frame text ([limits.md](../limits.md#frame-text)).

**Parts that come and go.** A `Column` with `juiShown` false or not known stays as one empty node: its children are not built, their values not worked out,
its own `accessibility` is not read out, its `weight` takes no share, and among `juiRows` it is no row and gets no line. Left out, the Column is shown.

```json
{"id": "loss", "component": "Column", "juiShown": {"@call": "juiLess", "args": {"a": {"@path": "/left"}, "b": 0}}, "children": ["loss_words"]}
```

`scenarios/basic/computed.jsonl` shows a table whose total, share and words are computed in the page.

## Video and AudioPlayer

JUI 1.0 plays no media (#30); both components hold their place in the layout, draw no play mark, and say what they are:

- `Video` is 16:9 at the width it gets (320 px when unbounded). It draws `posterUrl` through the image pool when it has one (the
  placeholder box until the pixels arrive), else the placeholder box, with the visible caption "Video: not playable here" centred on it.
  It is announced as a group named by that caption. When the agent sends an `@accessibility` `label` (#293), the name is the label, a
  comma and the caption ("Opening night, Video: not playable here", #649), so it is never an unnamed image and never announces as playable.
- `AudioPlayer` is one control high: a field box with the visible caption of its `description` followed by ": not playable here" (or
  "AudioPlayer: not playable here" when it has no description), which is also its accessible name; an `@accessibility` `label` comes
  before it, joined by a comma, as for `Video`.

`scenarios/basic/media.jsonl` shows both in Ant light and Material dark.

## Icon

An `Icon` is decorative (#292): it adds no accessibility node, so a screen reader skips it. With an `@accessibility` `label` the core
gives it a node named by the label. An icon-only `Button` has no name from its content, so it needs its own `@accessibility` `label`;
the scenarios' `accessible_name` check flags it until it has one. `scenarios/basic/icon_names.jsonl` shows both cases, and a Video.

## ChoicePicker filter and Modal trigger

- `options` is written out in the page and takes no `@path`: at most 51 options of `label` and `value`, or 16 KiB of text; one more refuses the message, and the
  refusal says how many fit. For a longer list take a `Select` of the form package.
- A `filterable` ChoicePicker draws a field above its options, a text editor as a TextField is (#1513). What it says filters the options
  by their labels: anywhere in the label, small and capital letters alike (Latin, Greek and Cyrillic). The text is not in the data model;
  it takes up to 32 characters.
  A press beside the options stands on them and not in the filter, so that it opens no keyboard. For a screen reader the filter is a text box
  of its own inside the picker, with the picker's label.
  Enter takes the first option that is left when the filter holds text, and does nothing when it is empty. ArrowDown goes into the options, where the arrows and Space act on them; ArrowUp from the
  first one, a letter or Backspace goes back to the field. The filter stays when the focus leaves, but the core keeps two such texts in
  all: when a third component wants to edit one, a filter without the focus is emptied: nothing chosen is lost.
  It works without a path in `value` too (#1552): the picker stays read-only and chooses nothing, while its filter takes input and opens the
  keyboard, and the agent is told nothing until a person tries to choose an option. A disabled picker stays closed, its filter too.
  `scenarios/basic/choice_filter.jsonl`, `choice_editor.jsonl`, `choice_filter_fixed.jsonl`.
- The option that the arrow keys stand on is kept by its `value`. When options arrive in front or go between two keys, Enter and Space
  take the same option as before. When that option is gone, the one now in its place takes over (#1317). `scenarios/basic/choice_kept.jsonl`.
- A `Modal` whose trigger is a Button opens when the Button activates (tap, Enter or Space), after the Button sends its own action.
  `scenarios/basic/modal_button.jsonl`.
- An open `Modal` is a dialog in the middle of the window over the dimmed page (#1482): as wide as the overlay catalog's `Dialog` (at most
  480 px inside its padding), as high as its content. Content higher than the window scrolls inside the dialog. A `Card` as content is
  the dialog's own card, anything else gets its padding. A close sign stands at the upper right, last in Tab order, with at least 44 by
  44 px to press and the name "Close"; Escape and a press beside the dialog close it too, a press on its empty part does not. A screen
  reader is told the dialog's first text as its name, or the content's `@accessibility` label. An action inside does not close the
  `Modal`. `scenarios/basic/modal_close.jsonl`, `modal_long.jsonl`.
- The dialog is a node of its own in the frame: the core builds the `Modal` a second time, as the parent of its content
  (`parts_is_dialog`), so the sign has a place on the modal layer to draw, to press and to be read from. Its item is the `Modal`'s with
  one bit turned (`jui_dialog_bit`), so that focus, hover and press of the trigger and of the sign are two things
  (`scenarios/basic/modal_sign.jsonl`); whether it is open is the state of the `Modal` alone.

## Busy Button (#609)

A Button that starts a long operation (Start, Stop) shows that it waits for the agent, so nobody presses it twice:

- `@checks` already disables a Button from the data model: a check whose condition reads a path (`{"@call": "not", "args":
  {"value": {"@path": "/run/active"}}}`) fails while the agent keeps that path true. A disabled Button does not say why.
- `juiBusy` says why. Bind it to a path the agent writes (`"juiBusy": {"@path": "/run/stopping"}`). The press sends the action as
  usual; the agent's `updateDataModel` sets the path to true once it has started, and the Button draws disabled with a progress
  mark (the `refresh` icon) before its label and is announced as busy and disabled; a later update sets it back. The client
  never sets it by itself, so between the press and that update the Button looks and acts as before.
- `"juiBusyOnPress": true` closes that gap (#1336): the Button is busy from its own press on, with the look, the block and the
  words for a screen reader of `juiBusy`, so a second press sends nothing. It ends:
  - `juiBusy` bound to a path: at a write of the agent to that path (or above or under it), and no other, so a page with a clock or a
    stream does not end it at once;
  - no such path: at any write of the agent for the surface (data or components), but not before 1 s, so that on a page with a stream a
    double press is still caught;
  - in every case after 10 s, so a lost answer leaves no dead Button.
  Use it for an action that must not go out twice.
- The mark does not move: it needs no frames, respects reduced motion and keeps replay and the `settles` invariant.

`scenarios/basic/button_busy.jsonl` shows a Start Button disabled by a check (no mark) and a Stop Button made busy by the agent,
in Ant light and Material dark.

## Interaction states (#128)

Every control draws hover, pressed and keyboard focus through the paint variants, except a read-only `TextField` (including one too long to edit here), which draws no hover look while keeping its text cursor, keyboard focus look, selection and copy. The focus outline is described in docs/theme.md.

- **Release, not press.** Button, CheckBox and ChoicePicker act on release inside the control. A press that is cancelled, or that leaves the control, changes nothing.
- **What a date field takes.** `enableDate` asks for `YYYY-MM-DD`, `enableTime` for `HH:MM`, both for `YYYY-MM-DDTHH:MM`; with neither the field takes any text. The format is the empty field's placeholder and its accessible description. On Android a date-only or time-only field opens the date keyboard. A value that is no date or time of that kind, or lies outside `min` and `max`, is shown like a failed check: a red box, announced as invalid, and a line below in the error colour that says what is wanted ("Write it as 2026-12-31", "No such day", "No such time" for a right form that names no real one, "From 2027-06-01 to 2027-06-30", "Up to …"), in English until a host can give the core its words (#1181). It is judged when the checks of a field are (below), and also as soon as it is as long as the format; a `@checks` message of the page comes first. A date typed or pasted as day.month.year with dots ("23.12.2026") is one day only and is taken as "2026-12-23"; other forms, with slashes too, stay as typed. Seconds, fractions and a time zone are accepted on a time. The value stays bound as typed: a failed field holds no action, a date no more than any other. A page holds its Button with `@checks` on the same data, `regex` for the shape; no catalog function compares dates yet, so a date out of range reaches the agent, which has to check it.
- **Checks on fields.** TextField and DateTimeInput read `@checks` from slot 8 (after `weight` at 7, core #453). While a check
  fails the field draws the error variant, shows the first failing check's message on one caption line under the box in the theme's error text colour, and is
  announced as invalid, with the message as its accessible description; the message line is part of the measured height. ChoicePicker, CheckBox and
  Slider take `@checks` too: the ChoicePicker draws the message, a CheckBox and a Slider turn red and only announce it.
- **When a field says that it is wrong** (#1559). TextField, DateTimeInput, ChoicePicker, CheckBox, Slider, and the Form package's MoneyInput
  for `min` and `max`. Not while the person is at it: the message comes when the focus has left the field. From then on it follows every letter,
  also when the person comes back. Closing the on-screen keyboard is no leaving, the field keeps the focus. A press is not disturbed: a field left by a press on another
  control says it at the lift, so that nothing moves away under the finger. A page never opens with a field in red that holds nothing: no text,
  `0`, `false` and an empty list are quiet until the person has emptied the field. A value that is there and wrong
  from the start shows at once. A field that the agent empties, or an undo back to the empty start, is quiet again; a field the person has emptied stays wrong
  when the agent writes the same nothing. What the field does not take at all is told while typing: "Too long: the rest was left out", "Not an amount".
- **Disabled Button.** A Button with a failing `checks` or a true `juiBusy` is disabled:
  - it draws the disabled variant, and no action goes out;
  - it is announced as disabled, with the message of its first failing check as its description.
- **A press on a Button that is off because of its own `checks` is a try to send** (#1559), and so are Enter, Space, its shortcut and a screen reader's press:
  - in a Form every field of the Form says what is wrong with it, also an empty one that nobody has touched. Without a Form only the fields whose value the
    Button itself reads, in its `checks` or its action, do so: a Button in one card leaves the empty fields of the next card alone (`checks_try_cards.jsonl`);
  - the first wrong field comes into view and gets the focus, and the Button itself says nothing more;
  - when no field is wrong the focus stays on the Button. A screen reader has its message, nothing is drawn (#1605).
  So Tab stops on it, and the mouse has the hand over it. A busy Button, and one that is off for any other reason, stays closed: no press, no Tab stop. `scenarios/basic/checks_try.jsonl`.

The state scenarios show each control at rest, hovered and pressed (held, then cancelled), then each keyboard focus stop. Every package has the same pair of files:
- `scenarios/basic/states.jsonl`, in Ant light;
- `scenarios/basic/states_material.jsonl`, in Material dark, pointing from the Material layout;
- `scenarios/packages/<package>_states.jsonl` and `<package>_states_material.jsonl`.
