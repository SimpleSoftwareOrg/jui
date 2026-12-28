#include <stddef.h>

#include "core/components/basic/basic.h"
#include "packages/chart/chart.h"
#include "packages/code/code.h"
#include "packages/display/display.h"
#include "packages/dock/dock.h"
#include "packages/edit/edit.h"
#include "packages/form/form.h"
#include "packages/log/log.h"
#include "packages/mark/mark.h"
#include "packages/nav/nav.h"
#include "packages/overlay/overlay.h"
#include "packages/pos/pos.h"
#include "packages/table/table.h"
#include "packages/track/track.h"
#include "packages/work/work.h"
#include "platform/native/apps/apps.h"
#include "platform/native/packages/packages.h"
#include "protocol/catalogs/catalogs.h"

static const char *const overlay_names[] = {"Dialog", "Sheet", "Popover", "Tooltip", "Toast", "Menu", "MenuItem", "ContextMenu"};
static const char *const table_names[] = {"DataGrid", "DataColumn", "DataPager", "Descriptions", "DescriptionItem", "Statistic"};
static const char *const form_names[] = {"Select", "SelectOption", "AutoComplete", "DateRangePicker", "Calendar", "MoneyInput", "Form", "FormItem", "CalendarEntry", "WhenInput"};
static const char *const display_names[] = {"Tree", "TreeItem", "Timeline", "TimelineItem", "QRCode", "Picture"};
static const char *const pos_names[] = {"Keypad", "ProductGrid", "ProductTile", "CartLine"};
static const char *const chart_names[] = {"Series", "LineChart", "BarChart", "PieChart", "ScatterChart", "HeatMap", "Kpi"};
static const char *const edit_names[] = {"HistoryButton"};
static const char *const log_names[] = {"LogView"};
static const char *const dock_names[] = {"Dock", "DockMark"};
static const char *const work_names[] = {"StateRow", "Badge", "PaceBar", "Sparkline", "TreeList", "Palette", "MoveList", "SplitBar", "SplitPart"};
static const char *const code_names[] = {"DiffView"};
static const char *const track_names[] = {"Spans", "StepMap"};
static const char *const mark_names[] = {"MarkLayer", "Compare"};

static const PackagesEntry desktop_entries[] = {
    {jui_basic_catalog_id, 0, NULL, jui_basic_kind_count, 0},
    {NULL, &nav_descriptor, NULL, apps_nav_types, &protocol_catalog_nav},
    {"io.github.simplesoftwareorg.jui.overlay.v1", &overlay_descriptor, overlay_names, sizeof overlay_names / sizeof overlay_names[0],
     &protocol_catalog_overlay},
    {"io.github.simplesoftwareorg.jui.table.v1", &table_descriptor, table_names, sizeof table_names / sizeof table_names[0], &protocol_catalog_table},
    {"io.github.simplesoftwareorg.jui.form.v1", &form_descriptor, form_names, sizeof form_names / sizeof form_names[0], &protocol_catalog_form},
    {"io.github.simplesoftwareorg.jui.display.v1", &display_descriptor, display_names, sizeof display_names / sizeof display_names[0],
     &protocol_catalog_display},
    {"io.github.simplesoftwareorg.jui.pos.v1", &pos_descriptor, pos_names, sizeof pos_names / sizeof pos_names[0], &protocol_catalog_pos},
    {"io.github.simplesoftwareorg.jui.chart.v1", &chart_descriptor, chart_names, sizeof chart_names / sizeof chart_names[0], &protocol_catalog_chart},
    {"io.github.simplesoftwareorg.jui.edit.v1", &edit_descriptor, edit_names, sizeof edit_names / sizeof edit_names[0], &protocol_catalog_edit},
    {"io.github.simplesoftwareorg.jui.log.v1", &log_descriptor, log_names, sizeof log_names / sizeof log_names[0], &protocol_catalog_log},
    {"io.github.simplesoftwareorg.jui.dock.v1", &dock_descriptor, dock_names, sizeof dock_names / sizeof dock_names[0], &protocol_catalog_dock},
    {"io.github.simplesoftwareorg.jui.work.v1", &work_descriptor, work_names, sizeof work_names / sizeof work_names[0], &protocol_catalog_work},
    {"io.github.simplesoftwareorg.jui.code.v1", &code_descriptor, code_names, sizeof code_names / sizeof code_names[0], &protocol_catalog_code},
    {"io.github.simplesoftwareorg.jui.track.v1", &track_descriptor, track_names, sizeof track_names / sizeof track_names[0], &protocol_catalog_track},
    {"io.github.simplesoftwareorg.jui.mark.v1", &mark_descriptor, mark_names, sizeof mark_names / sizeof mark_names[0], &protocol_catalog_mark},
};

const PackagesList packages_of_app = {desktop_entries, sizeof desktop_entries / sizeof desktop_entries[0]};
