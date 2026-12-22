# Exploring JUI as an LLM agent (#280)

You explore one JUI screen through a deterministic harness and look for what no code check knows yet: flow logic, copy, layout,
perceived state, inconsistency between similar components. **You find, code checks.** A finding counts only as a scenario that replays
plus a check someone can write in code. Nothing you say fails CI.

## Setup

```sh
export RUNNER=<the scenario runner binary>      # tools/scenario/run.sh builds it
export UX_OUT=<your findings directory>
node tools/scenario/explore/ux.mjs charter tools/scenario/explore/charters/<charter>.json     # read it first
```

Below, `ux` stands for `node tools/scenario/explore/ux.mjs`, run from the repository root with `RUNNER` and `UX_OUT` set (a shell
that forgets them between calls needs them on every call). Each call replays the session from its directory, so calls are independent.

The charter gives your persona, the start, the variant (viewport, scale, text size, pointer), the focus, the classes to look for, the
checks that already exist (do not report what they report) and the "not a bug" list (do not report those again).

## The loop

1. `ux start S --charter FILE` (or `--start SCREEN` with `--viewport 390x844 --scale 2 --text-scale 150 --pointer touch --device phone`).
   It prints the semantics tree: one node per line, `role "name" ="value" #handle:Type x,y wxh flags`, `*focus*` on the focused node,
   `offscreen` for nodes outside the viewport; table rows print as `row #grid@3: cell | cell`. `S` is a new directory.
2. Act as your persona would, with scenario lines (docs/scenarios.md, "The file"):
   - `ux step S '{"tap": "pay"}'` taps a node's hit area by its handle (`product[2]`, `#pay`); add `"hold": 800` (ms) for a long press;
   - `'{"key": "Tab"}'`, `'{"key": ["ArrowDown", "shift"]}'`, `'{"type": "text"}'`, `'{"scroll": [x, y, 120]}'`,
     `'{"pointer": ["down", x, y]}'` … `["move", …]` … `["up", …]` for drags, `'{"preferences": {"textScale": 200}}'`,
     `'{"viewport": [360, 640]}'`. Several lines in one step are one gesture. Times are added for you.
   - The demo agent answers the actions a step sends by itself.
3. Read what the step prints: the actions sent, data model changes, focus changes, the tree diff (`+` added, `-` removed, `~` changed,
   `moved:`), and `violation …` lines (an existing check fired: note it, it is not your finding).
4. Look closer when something seems off: `ux shot S [--region x,y,w,h]` writes a PNG of the frame (read it with your image tool);
   `ux facts S HANDLE` prints the node's flags, name source, hit areas, every draw (kind, rect, style and state, text) and the colours
   under it; `ux tree S [--all] [--depth N]` reprints the tree.
5. Keep going until the charter's step budget is spent. A session only grows: to try another path, `ux start` a new directory.

## Should this react to hover?

For each kind of thing on the screen, answer before you move the pointer there:

1. **Does a press act here?** Then it should show that it is the thing a press would take: this key, this row, not the whole block around it. Expected: `feedback`.
2. **Is there something the user wants to know that the picture does not say?** An exact value in a chart, the rest of a cut text, what an icon means, why a button is grey. Expected: `hint`, and say which words it should show.
3. **Neither?** Then nothing should move. A heading or a card that reacts promises an action that does not exist. Expected: `none`.

Then hover (`ux step S '{"hover": "HANDLE"}'`) and compare three things: your answer, the row of `catalogs/hover.tsv` that is printed, and what happened.

- *What happened differs from the row*: `hover_expected` reports it. Not your finding, unless the row's probe does not reach this case; then say which probe would.
- *Your answer differs from the row, or there is no row for this part*: this is your finding. Propose the new row, with its reason.
- *All three agree*: go on.

For a hint ask further: are these the words the user needs, or are they on the screen already? Does it cover what the user is reading? Does it go away when the pointer leaves, and on Escape? Can a user with a finger or a keyboard get the same? Information that only a mouse can reach is a finding, whatever the row says.

Save with `--class hover --kind predicate --check 'hover_row: <catalog> <component> <part> <verdict> <shows> <touch> <keyboard>: <reason>'`. You propose, the owner or the lead decides, and the table changes in a pull request. Nothing you say fails CI.

## What is a finding

Something your persona would call wrong, in a class of the charter, that the existing checks do not report: a dead end, an action
without feedback, a label that misleads, a value without its unit, misaligned or cut content, two similar components that behave
differently, a tree that says something else than the picture. Not a finding: a matter of taste, an issue a `violation` line already
names, anything on the charter's "not a bug" list.

Save it as soon as the frame shows it:

```sh
ux save S --title "Till: a wrong item can only be undone by Clear" --class flow \
  --rationale "After a mistaken tap the order offers no way to remove one line; Clear drops the whole order" \
  --kind expect --check '{"expect": {"a11y": {"line_remove": {"role": "button"}}}}' --node 'line_name[0]'
```

- `--class`: one id of `charters/classes.json`.
- `--node`: the handle the finding is about; its type and catalog go into the signature.
- `--kind` and `--check`, the proposed check, one of:
  - `rule`: an existing invariant with parameters (`target_size bound 48 on DataPager`);
  - `predicate`: a new rule as a predicate over frame facts, named first (`header_above_cells: every DataColumn header lies above its
    cells`); `ux save` refuses a predicate without its `name:`;
  - `relation`: a variant relation (`textScale: the pager's buttons keep their order at 200 %`);
  - `expect`: an expectation line the scenario must meet (`{"expect": {...}}`, JSON; `ux save` refuses anything else);
  - `golden`: an image of the frame.

  Without a check the finding is `visual` (a "visual review" item for a human). It never fails CI.
- The scenario saved is the whole session up to now, ending at the frame that shows the finding. `ux save` replays it three times and
  refuses (`refused: …`, nothing written) unless every frame is the same each time and the same as when you explored it.

## Triage (before a human sees anything)

1. `ux verify $UX_OUT/*.jsonl`: drop what does not replay.
2. `ux dedupe $UX_OUT`: findings with one signature (class, check, component type, catalog) are one finding; keep the shortest. The
   check part is the rule, predicate or relation name, or an expect line's key paths (`expect:a11y.line_remove.role`).
3. A second judge (another model, or you at another temperature) reads each finding's PNG and `ux facts` and answers: is it real, is it
   in the class, is the check right? Drop what it rejects.
4. Every rejected finding goes into its charter's `notABug` list: `{"signature": "…", "what": "…", "reason": "…"}`.
5. `RUNNER=… node tools/scenario/explore/bundle.mjs PAGE $UX_OUT` writes the bundle the findings page (#281) shows.

Report the accepted findings with their files, class and proposed check; and the number of steps you took.
