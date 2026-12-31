# Nothing jumps

What a person did not ask for must not change on the screen from one moment to the next: a scroll bar that gets longer, a button that lights up
while the page moves, a line that comes and pushes. `tools/scenario/explore/smooth.mjs` (`nothing_jumps`, #1595) looks for it on every page.

How strong each number is: **measured** = a study tested this value, **derived** = our step from a measured value, **convention** = common
practice or our choice. No study we found tested a scroll bar. **The bands below were never tested with people**: they rank changes and find
regressions, and do not say how many people look.

## Rules

"In one step" is within 33 ms, so a rule is the same at 60 and at 120 Hz. What only scrolled has not changed. The px are for a desktop (39.6 px
for a degree, at 60 cm) and for a phone (33 px, at 30 cm).

| What happens | Limit | How strong |
|---|---|---|
| An edge jumps, grows or widens in one step | fails from 10 px, on a phone 9; warns from 2 | 0.26 degrees drew attention [1]: measured for letters in a search task, derived for a page |
| Something appears in one step | fails from a contrast step of 0.1, warns from 0.02 | that it draws the eye [2] and needs a step in brightness [3] is measured, both numbers are convention |
| Something goes, shrinks or gets fainter | the same, counted half | the direction is measured [2] [4], and disputed; the half is convention |
| A part gets longer and shorter again during a scroll | never | derived |
| Flashes: more than 3 in a second on a large area | never | standard, WCAG 2.3.1 [5]; this check does not measure it yet |

## The number

`pull = 100 * S * K * G * M * V * U * Q`, for every part that changed; a change has the number of its strongest part. **From 50 on it fails, from 20
to 49 it is counted.** Both are a proposal.

| Factor | What it is | How strong |
|---|---|---|
| S, the step | how far an edge went, 0 at 0.05 degrees and 1 at 0.26; or how far the brightness went, 0 at a contrast step of 0.02 and 1 at 0.1; the larger one. 1 for what is new or gone | the ends of the edge are measured [1] [6], the rest is convention |
| K, contrast | how much it stands out from what lies under it: 0 at 0.02, 1 at 0.2 | derived [7], the upper end is convention |
| G, area | the root of the changed area against 0.16 square degrees (an icon of 16 px) | derived [8], the root is convention |
| M, smoothness | 0.4 when it goes on in one direction for three pictures or more; one too faint to be seen counts when no picture takes more than three fifths of the way | convention; the studies disagree [9] [10] |
| V, direction | 0.5 for going, shrinking and fading | convention |
| U, unrest | 0.8 while the page scrolls | convention |
| Q, asked for | 0.3 for a change at the control that was pressed less than 500 ms ago. Scrolling asks for nothing, and neither does a mouse elsewhere | the 500 ms are those of Cumulative Layout Shift [11], the 0.3 is convention |

A number whose digits become other digits in the same place, as in a running clock, has at most 49: to go on is what it is there for. It is counted
and never fails. This is our choice, no study says so. What it does not see is a number that flips to and fro many times a second: the check prints
how often the busiest place changes in a second, and that never fails either.

A thumb that goes from 40 to 120 px in one step has 80. The same way over 200 ms has 32: easing helps a small change, it does not make a large one
harmless.

## The cure, in this order

1. **Do not change it.** The scroll bar of a List keeps its length while the List learns how high its rows are.
2. **Change it once, at rest.** The look under the mouse goes when a scroll starts and comes back 100 ms after the last movement. The 100 ms are what
   [Chromium announced in 2015](https://groups.google.com/a/chromium.org/g/blink-dev/c/KIoVljZw5fc).
3. **Ease it**, when it must change while a person looks. With reduced motion it changes at once.

## The check

```sh
RUNNER=... node tools/scenario/explore/smooth.mjs                                  # every page by wheel, finger and mouse, as in CI
RUNNER=... node tools/scenario/explore/smooth.mjs scenarios/packages/log.jsonl     # one page
RUNNER=... node tools/scenario/explore/smooth.mjs --only window,own --top 60       # a window that changes its size, and the scenario's own steps
```

It draws a picture every 32 ms, pairs what it shows with the picture before, by component, row and words, takes the scrolling away and gives each
change that is left its number (`explore/smooth_judge.mjs`). The window and the scenario's own steps are listed and never fail: much of what
changes there was asked for by a press, a key or the agent.

[`tools/scenario/smooth_known.tsv`](../tools/scenario/smooth_known.tsv) lists the jumps of today, each with its cause and its issue: for every
page (`*`) where the cause belongs to the part, as a Tooltip that comes in one step, else page by page. **A new
jump of 50 or more fails.** Cure it; if that is for later, file an issue under #1595 and add the line. When a listed jump is gone the check says
`fixed: remove …`: a warning in a pull request, a failure in the night.

It waits until what fades in with the page is there. It plays with full motion, as a person has it who did not ask for less. It does not see: a flash between two of its pictures, a stroke or a shape
that only moves its points, a page whose packages come late, the host's own scroll bars, and where a person looks. It plays the Ant look, light, at
the comfortable density.

Fine steps of the Android spline glide remain open; the Android glide steps in whole CSS pixels.

## Sources

Read in full or in the parts that matter: 5, 7, 8, 11. Only the abstract: 1, 2, 3, 4, 9, 10. Through another source: 6.

1. [Sunny, von Mühlenen 2014](https://doi.org/10.3758/s13414-013-0587-x), sudden displacements
2. [Boot, Kramer, Peterson 2005](https://doi.org/10.3758/bf03193543), appearing against going
3. [Hollingworth, Simons, Franconeri 2010](https://doi.org/10.3758/app.72.5.1298), no attention without a step in brightness
4. [Franconeri, Simons 2003](https://doi.org/10.3758/bf03194829), growing against shrinking
5. [WCAG 2.3.1](https://www.w3.org/WAI/WCAG22/Understanding/three-flashes-or-below-threshold.html), flashes
6. [Legge, Campbell 1981](https://doi.org/10.1016/0042-6989(81)90114-0), the smallest displacement seen
7. [Schütz and others 2008](https://doi.org/10.1038/nn.2194), what is seen while the eye follows something
8. [Bartram, Ware, Calvert 2003](https://www.interruptions.net/literature/Bartram-IJHCS03.pdf), moving icons at the edge
9. [Sunny, von Mühlenen 2011](https://doi.org/10.3758/s13423-011-0152-3), smooth motion does not draw attention
10. [Smith, Abrams 2018](https://doi.org/10.3758/s13414-018-1548-1), it does
11. [Layout shift](https://web.dev/articles/cls), how Chrome counts it
