# The `chart` catalog

*Tickets #56–#61 · catalog id `io.github.simplesoftwareorg.jui.chart.v1` · schema [`catalogs/chart/catalog.json`](../../catalogs/chart/catalog.json) ·
package [`packages/chart`](../../packages/chart) · plan §5, milestone 0.5*

A small chart set of our own (J9) for business dashboards: lines and areas, grouped and stacked bars, pie and donut, scatter, an
hour-by-weekday heat map and a KPI tile. Every chart reads its numbers from the data model, so an agent updates a chart by writing
data, not by sending the chart again.

## Numbers

Values are integers. `decimals`, 0 to 15, says where the point goes: with 2, the value 1250 shows as `12.50` (money in cents); any other is refused (#1896). Axes pick
ticks of 1, 2 or 5 times a power of ten in those units, so the same data always gives the same ticks on every platform. A figure (a Kpi, the
tooltip, the ends of a HeatMap's legend, what a screen reader hears) is right up to ±(2^53 − 1) and "–" beyond (#1543). Axes, bars, lines, dots, slices, shades and the
trend of a Kpi read the same 64 bits (#1778): a bar of 3,000,000,000 ends beside `3G`. Only a value past ±(2^53 − 1), whose figure is "–", is drawn at that bound; the sum of a
stack or a pie goes on to ±2^60. Axis labels past 10,000 units switch to the compact form (`12.3k`, `4.5M`, `3G`, `9007.1T`).
A screen reader hears the share of a slice as its tooltip shows it, cut to whole percent.
On a low or narrow plot, or with large text, an axis labels every second, third, … tick, so that the labels keep a readable gap; the
lowest and the highest label always stay, one at zero goes first when it fits, and every tick keeps its grid line. The labels along the bottom of a line or bar chart stay inside the plot (#934).
A line, bar or scatter chart takes the pointer from the top of its plot down to its lower edge, the labels included, so that large
text does not shrink the target below 48 px (#947): on a drawn category label the pointer reads and pins that category, between two
labels the one above. The focus ring stays round the plot.

## Values that are not known

A number that nobody has is not 0 (#1711). `unknown` of a `Series` or a `PieChart` is a list beside `values`, 1 where the value is not known and 0
or nothing where it is; the number sent there is not used. The scale, a stack, the total and the shares leave the place out.

- `BarChart` keeps the place and its label and writes `?` at the foot, one for each series that is not known, or one for the whole place when none is.
  In a stack it stands on the part that is known. Where a bar is narrower than the sign, three short dashes above each other stand there instead.
- `LineChart` breaks the line and its area; one value between two gaps is a dot.
- `PieChart` is never a whole circle then: the known slices share three quarters of it among each other, and the last quarter stays open with a `?`,
  however many parts are not known. The legend writes the words beside the name, and the hole of a donut says `77 + ?`. Nobody knows the shares of the
  whole, so the tooltip and a screen reader say the numbers without a percentage ("Bar: 42, Kitchen: 26, Tickets not known").
- A chart in which nothing is known shows its words in the middle, its labels, and no scale.

The tooltip and a screen reader say the same words: `unknownLabel`, or `not known` without it. A screen reader hears the ends of the known values and
the first three places without one ("0 to 38, not known: Thu"), for a chosen place "Thu: not known", and for a donut "Total: 77, and a part that is not known".
A real 0 in a `BarChart` has no bar: a `0` stands at its foot, where a place that is not known has its `?`. Where a bar is narrower than the sign, a grey line half as
wide stands there. Outside a stack any other number has a bar of at least 2 px, so it never looks like 0. A stack writes its `0` when all its parts are 0.
`ScatterChart` does not take `unknown`.

## Components

| Component | Properties (slot order) | Children | Draws |
|---|---|---|---|
| `Series` | `values`, `label`, `x`, `color`, `unknown`, `unknownLabel` | — | nothing itself: one line, bar colour or point colour of its chart |
| `LineChart` | `labels`, `area`, `decimals`, `min`, `max`, `height` | Series | a line per series, optionally with the area under it fading toward the axis |
| `BarChart` | `labels`, `stacked`, `decimals`, `max`, `height` | Series | grouped bars per category, or stacked |
| `PieChart` | `values`, `labels`, `donut`, `decimals`, `height`, `unknown`, `unknownLabel` | — | slices from 12 o'clock clockwise, a legend on the right, or under the pie where a name would be cut beside it (#1524), one entry a line; the chart is then higher than `height` by the legend, which takes no more than `height` itself. In a place too low for that (a Dock's panel) the legend stays beside the pie and its long names end in an ellipsis. When the legend has no room for every entry, its last line is a plus and the number of the entries left out, which the slices still show on hover, tap and by key. Pies side by side in a Row stay side by side, each with its own legend: what stands under what is the page's choice; a donut shows the total in the hole |
| `ScatterChart` | `decimals`, `height` | Series with `x` | a dot per (`x`, value) pair on two value axes |
| `HeatMap` | `values`, `columns`, `rowLabels`, `columnLabels`, `decimals`, `height` | — | a grid of cells, row by row, shaded from the palette's light to dark end, with a colour key under it (the ramp between the lowest and the highest value, `decimals` applied); row labels that would run into each other are left out, as on a category axis |
| `Kpi` | `value`, `label`, `decimals`, `delta`, `trend`, `format` | — | a card: label (wrapping inside the card and pushing the rest down), the figure (in the compact format, 12.3k, when the full one is wider than the card's inner width, #794; in a card that is too narrow for a usual figure, 888.8k, or a usual change, the space at the sides is the gap instead of the card's padding, whatever the tile shows, so that tiles of one width stand in line and a new value moves nothing sideways; a short form that is still too wide loses its decimal, 12k, then it has the size of a caption, and the change loses its decimal, 12%, and at last has a sign instead of its arrow, -12%; a figure is never cut, #892), a rising or falling mark with the change (on its own line under the figure when it does not fit beside it), a sparkline of `trend`; its name for a screen reader is the label and the whole figure with its percent sign and its change, "Bar share, 42.10% -3.0%", also when the card shows a short form (#1639) |

Lists (`values`, `labels`, `x`, `trend`, …) are arrays or `{"@path": "/…"}` bindings to arrays in the data model. `height` defaults to 200 px;
the width is what the parent gives. `delta` is in percent times 10 (125 is +12.5 %); 0 shows `0.0%` without an arrow, and a Kpi without a `delta` shows no change (#1776). `format` is `plain`, `compact` or `percent`.
Every component also takes `weight` (slot 7), as Basic's do.

## Interaction

Line and bar charts are focus targets. Resting the pointer on the plot shows the category whose band is under it (#867): on line charts a
guide line and a point on each series, on bar charts a band behind the category's bars, and a card with the category, then per series its
swatch, `label` and exact value (never the axis' compact form). A series without a value there has no row and no point. The card goes
right of the mark, else left of it, else to the plot's left edge; rows that do not fit the plot's height end in `+N`, a name that does not
fit ends in an ellipsis.

A press released on the plot, or Left, Right, Home and End, pins a category; a second press on it, or Escape, closes it. While the pointer
reads another category the pinned one keeps its marks, and the card is back on it when the pointer leaves. A key shows its own category
under a resting pointer until the pointer moves again. A finger has no hover: a tap pins, a drag that scrolls the page pins nothing. A
finger that moves sideways in the plot takes the hint along from value to value, in a HeatMap from cell to cell and in a ScatterChart from
point to point, also past the ends; up and down scrolls the page and moves no hint, unless the finger has rested on the plot for 500 ms
first (`sdk_drag_area`). A mouse does the same while its button is held. A PieChart has no axis to follow and keeps the tap (#1650,
`scenarios/packages/chart_follow.jsonl`, `chart_follow_mouse.jsonl`). The
pinned category stays pinned by its label (LineChart, BarChart and PieChart): when the days move on, the card goes with its day, and it
closes when that day is gone (#1317, `scenarios/packages/chart_kept.jsonl`). A press that is held
while the days move on pins the day it began on, or nothing when that day is gone. Of two equal labels, as in a chart of two weeks, the one
nearer to the old place counts. A HeatMap with `rowLabels` keeps its cell by the row's label and the column (#1493,
`scenarios/packages/chart_heat_kept.jsonl`). A chart without labels and a ScatterChart count by the place. The
pinned category is component state, so replay shows it; the hovered one is derived from the pointer in `paint` (`sdk_hover_point`) and
stored nowhere. The tooltip card is drawn with the chart, after its series and inside the plot, so it stacks with the surface or overlay that holds the chart: a modal's scrim covers it (`scenarios/packages/tooltip_modal.jsonl`). The layer above the page (`sdk_layer`) is drawn after every overlay, over a modal's scrim.

## Drawing

The package draws through the SDK only: `sdk_path_point` fills the frame's point pool, `sdk_stroke`, `sdk_area` and `sdk_fill` draw
lines, areas and polygons from it (two points fill the rectangle they span: bars and heat-map cells), `sdk_arc` draws slices and
dots, `sdk_value_*` and `sdk_item_*` write numbers and list items as text. The pool holds 1,024 points per frame
([limits](../limits.md)); a 7 by 24 heat map takes 336 of them, a line point one, a bar two.

## Palette

The theme gives the colours (#61), as SDK tokens from `theme/slots.txt`:

| Token | Use |
|---|---|
| `sdk_token_color_chart_1` … `_8` | series and slices in order (blue, orange, cyan, gold, magenta, green, purple, red); `color` picks one by name; the KPI's rising mark is the green, its falling mark the red |
| `sdk_token_color_sequential_low`, `_high` | the heat map's ramp, from few to many |
| `sdk_token_color_diverging_low`, `_middle`, `_high` | for charts around a midpoint (no component uses them yet) |

The eight colours of the series stand in each theme's `light.tokens.json` and `dark.tokens.json` (`color.chart.*`) and are taken as they are.
Two that stand beside each other in this order, the eighth and the first too, differ by at least 8 (CIEDE2000) for people without red, green
or blue cones, as Machado, Oliveira and Fernandes (2009) simulate them (#1701); the smallest difference is 8.9. A pie closes, so its last slice
touches its first: with 7 slices (or 15, 23, …) it leaves out the green and ends in purple and red, and with 9 (or 17, 25, …) its last slice is
cyan instead of a second blue. So the promise holds for a pie of any number of slices.
Only the slices that are drawn take a colour and count for that ending (#1785): a value of zero, or one too small for 1/4,096 of the turn, is not in
the ring and its mark in the legend and the tooltip is grey, the secondary text colour. When a live value becomes zero, the slices after it therefore
take the colour before theirs, and take their own again when it comes back; that is accepted, because the legend and the tooltip change with the ring in
the same frame, while two like colours side by side would stay as long as the zero does. In high contrast a colour that
does not reach 4.5:1 against the container goes on until it does: in Ant toward the text colour, in Material to another tone of its hue.

The heat map and the diverging colours come from the two hue seeds of `seed.tokens.json` (`color.chart.cool`, `color.chart.warm`): Ant takes
step 6 of the hue's palette and darkens (light mode) or lightens (dark mode) it toward the text colour until it reaches 3:1 against
`colorBgContainer`; Material takes tone 40 (light) or 80 (dark) of the hue's HCT palette, or the nearest tone that reaches 3:1 against its
lowest container. In high contrast the ratio is 4.5:1. `tools/tokens/tests/tokens_test.sh` checks the ratios (`contrast_probe.awk`) and the
differences (`neighbours_stay_apart`, `apart_probe.awk`) for every theme and mode in both contrasts, in CI.

## Tests

`packages/chart/tests/chart_test.c` builds each chart through the engine with the package registered, paints it and rasterises it
on the CPU, and pins a frame digest and a pixel digest per chart in Ant light and Material dark (`CHART_PICTURES=dir` writes the
pictures). `scale_test.c` pins the ticks, including the widest range. `wide_test.c` reads each axis as a person does and finds the end of a bar,
the point of a line and a dot beside the label of its own size, for values from 1 to 2^53 − 1 on both sides of 0 (#1778). `slices_test.c` draws
every pie of 3 to 9 values with every choice of zeros and holds ring, legend and tooltip to one colour a value (#1785); `legend_test.c` draws a pie at
every width from 120 to 400 px and allows no cut name (#1524). `unknown_test.c` holds values that are not known: the mark, the gap, the scale, the words (#1711). `axis_test.c` checks that
no axis label touches another or leaves the chart at any of some 6,000 sizes. The web window is 2 KiB (1 KiB of stack); the package is
about 4.8 KB gzipped.

## Status

The package builds for the web and natively and registers with the core. Not yet:

| Gap | Needs |
|---|---|
| charts arriving by name (scenarios, agents) draw as placeholders | type and property names of a package catalog in the scenario compiler and the protocol (as for nav) |
| accessibility | done (#727, #1639): each chart is an `image` named by its `@accessibility` `label`, else by its first Series' label, with a text summary as its value (the range of each series, or `<label>: v1, v2` for the selected category of a line or bar chart, using its number when there is no label; with two or more series, each series' name precedes its figure or range, also on an unselected scatter chart; a pie's shares; a heat map's range, its description the colour key: `Colour key: 5 lightest, 117 darkest`); a Kpi is a `text` node named by its label whose value is the figure and its change (`12345.67 +12.5%`). Per-series legend entries are not exposed as list items |
| a large figure style for the KPI | a display text style in the SDK; the figure uses the strong body style |
