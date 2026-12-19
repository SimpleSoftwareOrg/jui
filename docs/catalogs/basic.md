# Basic catalog in JUI

The Basic catalog is A2UI v1.0's own (`https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json`). JUI draws it with the
components in `core/components/basic/`; this page lists only where JUI goes past the schema.

## TextField

- Editing belongs to the core's text editor (#126). TextField calls `sdk_text_editor(node, value, flags)` in `paint`. The core handles:
  - the editing keys: caret and word moves, selection, erase, select all, copy, cut, paste;
  - pointer selection: double and triple click, drag, long press;
  - IME and undo.
- TextField itself keeps only two jobs:
  - placing the caret on a single press;
  - filtering typed characters. The `number` variant takes digits, `.` and `-`; DateTimeInput takes digits, `-`, `:` and `T`.
- `obscured` sets `sdk_editor_masked`: the text is drawn as bullets and is never copied.
- JUI extensions, not in the A2UI schema:
  - `readOnly` (boolean) sets `sdk_editor_read_only`. The text can still be selected and copied, but never changed.
  - `maxLength` (number of code points, 1 to 65,535) sets the editor's limit, so typing and pasting stop there.
- The protocol's Basic table (`protocol/catalogs/basic.c`) is generated from the upstream schema. It must list the two extension
  properties before an agent's message can use them; until then a strict surface rejects them as unknown properties.

## Video and AudioPlayer

JUI 1.0 plays no media (#30); both components hold their place in the layout and say what they are:

- `Video` is 16:9 at the width it gets (320 px when unbounded). It draws `posterUrl` through the image pool when it has one (the
  placeholder box until the pixels arrive), else the placeholder box, with a play mark in the middle. It is announced as an image.
- `AudioPlayer` is one control high: a field box with a play mark and `description`, which is also its accessible name.

`scenarios/basic/media.jsonl` shows both in Ant light and Material dark.

## Interaction states (#128)

Every control draws hover, pressed and keyboard focus through the paint variants. The focus outline is described in docs/theme.md.

- **Release, not press.** Button, CheckBox and ChoicePicker act on release inside the control. A press that is cancelled, or that leaves the control, changes nothing.
- **Disabled Button.** A Button with a failing `checks` is disabled:
  - it draws the disabled variant;
  - it takes no press;
  - it is left out of the Tab order;
  - it is announced as disabled.

The state scenarios show each control at rest, hovered and pressed (held, then cancelled), then each keyboard focus stop. Every package has the same pair of files:
- `scenarios/basic/states.jsonl`, in Ant light;
- `scenarios/basic/states_material.jsonl`, in Material dark, pointing from the Material layout;
- `scenarios/packages/<package>_states.jsonl` and `<package>_states_material.jsonl`.
