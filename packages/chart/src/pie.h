#ifndef JUI_PACKAGES_CHART_SRC_PIE_H
#define JUI_PACKAGES_CHART_SRC_PIE_H

#include "packages/chart/src/parts.h"

typedef struct {
    SdkNode node;
    uint32_t count;
    uint32_t drawn;
    uint32_t listed;
    int64_t total;
    uint32_t turns;
    SdkPoint middle;
    uint32_t radius;
    uint32_t inner;
    SdkPoint legend;
    uint32_t legend_width;
    uint32_t line;
    uint32_t total_style;
    uint32_t total_format;
    bool donut;
    bool partly;
    bool below;
    bool under;
} ChartPie;

typedef struct {
    int64_t done;
    uint32_t start;
    uint32_t sweep;
    uint32_t order;
} ChartSlice;

__attribute__((warn_unused_result)) ChartPie chart_pie_shares(SdkNode node);
__attribute__((warn_unused_result)) ChartPie chart_pie_of(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) uint32_t chart_pie_colour(const ChartPie *pie, const ChartSlice *slice);
void chart_next_slice(const ChartPie *pie, uint32_t index, ChartSlice *slice);
__attribute__((warn_unused_result)) ChartSlice chart_slice_of(const ChartPie *pie, uint32_t index);
__attribute__((warn_unused_result)) uint32_t chart_pie_at(const ChartPie *pie, SdkPoint point);
__attribute__((warn_unused_result)) SdkPoint chart_pie_spoke(const ChartPie *pie, uint32_t turn, uint32_t reach);
void chart_pie_gaps(const ChartPie *pie, const ChartSlice *slice);
void chart_pie_tip(const ChartPie *pie, uint32_t mark, SdkPoint point, SdkSize size);

#endif
