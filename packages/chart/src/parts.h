#ifndef JUI_PACKAGES_CHART_SRC_PARTS_H
#define JUI_PACKAGES_CHART_SRC_PARTS_H

#include <stdbool.h>
#include <stdint.h>

#include "core/sdk/sdk.h"
#include "packages/chart/src/catalog.h"

enum chart_layout {
    chart_halves = 2,
    chart_quarter = sdk_path_unit,
    chart_ticks = 5,
    chart_base = 10,
    chart_default_width = 400,
    chart_default_height = 200,
    chart_pen = 8,
    chart_dot = 3,
    chart_swatch = 4,
    chart_band_share = 70,
    chart_percent = 100,
    chart_palette_size = 8,
    chart_alpha_bits = 8,
    chart_alpha_mask = 255,
    chart_area_alpha = 89,
    chart_area_fade = 8,
    chart_dot_alpha = 191,
    chart_guide_alpha = 128,
    chart_mark_cap = 65535
};

static const char chart_unknown_plain[] = "not known";

enum chart_place {
    chart_place_blue = 0,
    chart_place_orange = 1,
    chart_place_cyan = 2,
    chart_place_gold = 3,
    chart_place_magenta = 4,
    chart_place_green = 5,
    chart_place_purple = 6,
    chart_place_red = 7
};

typedef struct {
    int64_t low;
    int64_t high;
    int64_t step;
} ChartScale;

typedef struct {
    uint32_t left;
    uint32_t top;
    uint32_t width;
    uint32_t height;
    uint32_t count;
    uint32_t format;
    ChartScale scale;
} ChartPlot;

typedef struct {
    SdkNode node;
    SdkPoint point;
    SdkSize size;
    uint32_t labels;
    uint32_t decimals;
} ChartFrame;

typedef struct {
    uint32_t chosen;
    uint32_t wanted;
} ChartPick;

typedef struct {
    uint32_t left;
    uint32_t top;
    uint32_t width;
    uint32_t height;
    uint32_t centre;
    uint32_t half;
    uint32_t middle;
} ChartTipPlace;

typedef struct {
    SdkNode node;
    uint32_t name;
    uint32_t letter;
    uint32_t colour;
    uint32_t slot;
    uint32_t item;
    uint32_t format;
    int32_t share;
    bool present;
} ChartTipRow;

typedef struct {
    uint32_t low;
    uint32_t high;
} ChartEnds;

uint32_t chart_less(uint32_t first, uint32_t second);
uint32_t chart_more(uint32_t first, uint32_t second);
uint32_t chart_format(SdkNode node, uint32_t slot);
SdkSize chart_measure(SdkNode node, SdkSize max);
SdkSize chart_pie_measure(SdkNode node, SdkSize max);
ChartFrame chart_frame_of(SdkNode node, SdkPoint point, SdkSize size);
void chart_nothing(SdkNode node, SdkPoint point, SdkSize size);
SdkSize chart_none(SdkNode node, SdkSize max);

ChartScale chart_scale_of(int64_t lowest, int64_t highest);
int64_t chart_sum(int64_t total, int64_t value);
uint32_t chart_ratio(int64_t part, int64_t whole, uint32_t most, uint32_t scale);
ChartEnds chart_ends(SdkNode node, uint32_t slot);
ChartScale chart_list_range(SdkNode node, uint32_t slot);
uint32_t chart_tick_count(const ChartScale *scale, uint32_t limit);
int64_t chart_tick(const ChartScale *scale, uint32_t index);
uint32_t chart_offset(const ChartScale *scale, int64_t value, uint32_t extent);

uint32_t chart_categories(SdkNode node);
uint32_t chart_caption_line(void);
ChartScale chart_series_scale(SdkNode node, bool stacked);
ChartScale chart_kind_scale(SdkNode node);
int64_t chart_stack(SdkNode node, uint32_t index, uint32_t series);

uint32_t chart_legend(SdkNode node, SdkPoint point, uint32_t width);
ChartPlot chart_plot_of(const ChartFrame *frame, ChartScale scale);
uint32_t chart_tick_stride(const ChartScale *scale, uint32_t extent, uint32_t needed);
void chart_value_axis(const ChartPlot *plot);
void chart_category_axis(SdkNode node, uint32_t slot, const ChartPlot *plot);
uint32_t chart_category_at(const ChartFrame *frame, const ChartPlot *plot, SdkPoint point);
uint32_t chart_band_centre(const ChartPlot *plot, uint32_t index);
uint32_t chart_value_top(const ChartPlot *plot, int64_t value);

uint32_t chart_colour(uint32_t order);
uint32_t chart_slice_colour(uint32_t order, uint32_t count);
uint32_t chart_series_colour(SdkNode node, uint32_t order);
uint32_t chart_faded(uint32_t colour, uint32_t alpha);
void chart_disc(uint32_t left, uint32_t top, uint32_t radius, uint32_t colour);
void chart_block(SdkPoint corner, SdkPoint far, uint32_t colour);

uint32_t chart_event(SdkNode node, uint32_t kind, uint32_t argument);
uint32_t chart_pie_event(SdkNode node, uint32_t kind, uint32_t argument);
uint32_t chart_scatter_event(SdkNode node, uint32_t kind, uint32_t argument);
uint32_t chart_heat_event(SdkNode node, uint32_t kind, uint32_t argument);
uint32_t chart_mark_event(SdkNode node, uint32_t kind, uint32_t argument, ChartPick pick);
uint32_t chart_label_event(SdkNode node, uint32_t kind, uint32_t argument, ChartPick pick);
bool chart_takes(uint32_t kind);
SdkPoint chart_event_point(const ChartPlot *plot, uint32_t kind, SdkPoint point);
void chart_follow(SdkNode node);
uint32_t chart_places(SdkNode node);
uint32_t chart_selected(SdkNode node, uint32_t count);
uint32_t chart_mark_shown(SdkNode node, uint32_t count, uint32_t under);
uint32_t chart_mark_aside(SdkNode node, uint32_t count, uint32_t shown);
void chart_target(SdkNode node, SdkPoint point, SdkSize size);
void chart_plot_target(const ChartFrame *frame, const ChartPlot *plot);
uint32_t chart_moved(uint32_t chosen, uint32_t key, uint32_t count);
uint32_t chart_shown(SdkNode node, const ChartPlot *plot);

bool chart_unknown(SdkNode node, uint32_t index);
int64_t chart_known(SdkNode node, uint32_t slot, uint32_t index);
uint32_t chart_unknown_slot(SdkNode node);
uint32_t chart_unknown_words(SdkNode node);
uint32_t chart_unknown_rest(void);
uint32_t chart_unknown_parts(SdkNode node);
uint32_t chart_unknown_count(SdkNode node, uint32_t index);
bool chart_nothing_known(SdkNode node);
void chart_unknown_middle(SdkNode node, SdkPoint point, SdkSize size);
void chart_unknown_mark(SdkNode node, uint32_t left, uint32_t right, uint32_t foot);
void chart_unknown_spot(SdkNode node, SdkPoint centre, uint32_t room);
void chart_zero_mark(SdkNode node, uint32_t left, uint32_t right, uint32_t foot);
void chart_axis_known(SdkNode node, const ChartPlot *plot);

bool chart_has_value(SdkNode series, uint32_t index);
bool chart_named(SdkNode node, uint32_t slot, uint32_t index);
uint32_t chart_label(uint32_t slot, uint32_t index);
void chart_tooltip(const ChartFrame *frame, const ChartPlot *plot);
void chart_tip(SdkNode node, uint32_t mark, const ChartTipPlace *place);
uint32_t chart_tip_rows(SdkNode node);
uint32_t chart_tip_heading(SdkNode node, uint32_t mark);
ChartTipRow chart_tip_row(SdkNode node, uint32_t mark, uint32_t order);
ChartTipRow chart_pie_row(SdkNode node, uint32_t mark, uint32_t order);
ChartTipRow chart_scatter_row(SdkNode node, uint32_t mark, uint32_t order);
ChartTipRow chart_heat_row(SdkNode node, uint32_t mark);
int64_t chart_pie_total(SdkNode node);
int32_t chart_share(int64_t value, int64_t total);
uint32_t chart_heat_columns(SdkNode node);

void chart_expose_series(SdkNode node, uint32_t decimals_slot);
void chart_expose_heat(SdkNode node, uint32_t chosen);
void chart_expose_pie(SdkNode node, uint32_t chosen);
void chart_expose_total(SdkNode node, int64_t total);
void chart_expose_scatter(SdkNode node, uint32_t chosen);
void chart_expose_kpi(SdkNode node);
uint32_t chart_kpi_change(SdkNode node);
uint32_t chart_kpi_exact(SdkNode node);
bool chart_kpi_compared(SdkNode node);
uint32_t chart_row_figure(const ChartTipRow *row);

SdkSize chart_line_measure(SdkNode node, SdkSize max);
void chart_line_paint(SdkNode node, SdkPoint point, SdkSize size);
void chart_bar_paint(SdkNode node, SdkPoint point, SdkSize size);
void chart_pie_paint(SdkNode node, SdkPoint point, SdkSize size);
void chart_scatter_paint(SdkNode node, SdkPoint point, SdkSize size);
void chart_heat_paint(SdkNode node, SdkPoint point, SdkSize size);
SdkSize chart_kpi_measure(SdkNode node, SdkSize max);
void chart_kpi_paint(SdkNode node, SdkPoint point, SdkSize size);

#endif
