# The `log` catalog

*Ticket #605 · catalog id `io.github.simplesoftwareorg.jui.log.v1` · schema [`catalogs/log/catalog.json`](../../catalogs/log/catalog.json)
· package [`packages/log`](../../packages/log)*

A view of the lines an agent streams with the `juiAppendLog` message: build output, a job's log. The lines live in the core
(`core/log`, [log-view.md](../log-view.md)); the view draws the ones in sight, one row per line, never wrapped.

## Components

| Component | Properties (slot order) | Children | Behaviour |
|---|---|---|---|
| `LogView` | `label`, `followTail` (default `true`), `maxLines` (default 0: all the core keeps), `font` (`code`, `body`; default `code`), `diff` (boolean, default `false`: `+` lines in the success colour and `-` lines in the error colour, sign kept; only in `code`) | none | the log's lines in the `code` (monospaced) or `body` style. With `diff` true, lines starting with `+` draw as `sdk_style_added` and lines starting with `-` as `sdk_style_removed`; other lines and empty lines keep the base style, and `font` `body` keeps the body style. While following, the newest line stays in view. Up, Page Up, Home or the wheel stop following and hold the line in view while lines arrive, and a "Jump to end" row appears at the bottom unless the log is empty; End, a tap on that row or scrolling to the end follow again. When lines were evicted or hidden by `maxLines`, the first row reads "N earlier lines dropped". One Tab stop with role `log`; each visible row is a list item with its place among the kept lines. A line wider than the view is cut at its edge, and the whole log moves sideways (#1470). A window with more rows than the frame has text room for (6,144 bytes) shows fewer, and a page is what it shows |

## Scenario

`scenarios/packages/log.jsonl` covers these steps:

1. Five lines; a tab and an escape sequence show as spaces.
2. Thirty lines: the view follows the newest.
3. Page Up holds the place while five more arrive, with "Jump to end".
4. End follows again.
5. Fifty lines past `maxLines` 40: the first row reads "10 earlier lines dropped".
6. A `clear` starts a new run.

While a finger or button is down on a log that follows its end, or it still glides, lines that arrive wait below; then it follows again
(#1317, `scenarios/packages/log_held_at_end.jsonl`).

Lines wider than the view move sideways, all together (#1470, `scenarios/packages/log_sideways.jsonl`, `log_side_body.jsonl`): with
a finger, with Shift and the wheel, and with Left and Right (40 px a press), as far as the longest line in view ends. A letter cut in
two at the edge says that there is more. New lines keep the position, also while the log follows its end. When only short lines are in
view they are shown from their start, and the position is back with the next long one.
A bar at the bottom shows which part of the longest line in view one sees (`scenarios/packages/bar_across.jsonl`,
`bar_across_touch.jsonl`): on the desktop at rest, in a strip of 8 px that stays once a long line was in view (also in a log that is emptied, so that no line jumps while lines come and go), with a thumb to drag and a
track to press; on a phone while a finger moves the lines.

`scenarios/packages/log_diff.jsonl` shows added, removed, plain and empty lines in light and dark of both themes, each
visible row keeping its sign in the accessible text.

`scenarios/packages/log_sizes.jsonl` reads 112 lines in windows 2,100 and 1,540 px high and 560 px wide: an empty log
has no "Jump to end", every line is in one of the pages, and a narrow window shows as many lines as a wide one.
