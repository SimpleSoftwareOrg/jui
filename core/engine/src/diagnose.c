#include "parts.h"

#include "core/components/basic/basic.h"
#include "core/frame/panels.h"

typedef struct {
    uint32_t code;
    JuiNote note;
    const char *message;
    uint32_t length;
} Diagnosis;

static const char unknown_text[] = "The catalog has no such component type; the renderer leaves it out";
static const char cyclic_text[] = "The component is its own ancestor; the renderer stops the cycle there";

static const char fixed_text[] = "The property this input writes has no path; the input is read-only";

static const char unheld_text[] = "The value is no number this input can hold; the input is read-only";

static const char unread_text[] = "A regex here is not supported (for example lookbehind, backreference, overlapping repeats, too long); its check is off";

static const char unshown_text[] = "A value here is not shown: it is no number the component can use (up to 9007199254740991), "
                                   "no date (YYYY-MM-DD), or no row read has its `field`";

enum {
    unknown_bytes = sizeof unknown_text - 1,
    cyclic_bytes = sizeof cyclic_text - 1,
    fixed_bytes = sizeof fixed_text - 1,
    unheld_bytes = sizeof unheld_text - 1,
    unread_bytes = sizeof unread_text - 1,
    unshown_bytes = sizeof unshown_text - 1
};

static const Diagnosis unknown_type = {records_code_unknown_component_type, jui_note_unknown_type, unknown_text, unknown_bytes};
static const Diagnosis cyclic_reference = {records_code_cyclic_reference, jui_note_cyclic, cyclic_text, cyclic_bytes};

static const SdkPackage *registered(const JuiEngine *engine, uint32_t catalog) {
    return catalog > jui_catalog_basic && catalog < jui_catalog_count ? engine->packages[catalog - jui_catalog_basic - 1] : 0;
}

static bool type_unknown(const JuiEngine *engine, uint32_t row) {
    uint32_t kind = jui_component_kind(&engine->tables, row);
    uint32_t catalog = jui_component_catalog(&engine->tables, row);
    if (catalog == jui_catalog_basic) {
        return kind == jui_basic_kind_count;
    }
    const SdkPackage *package = registered(engine, catalog);
    return package != 0 && kind != jui_kind_pending && kind >= package->component_count;
}

static bool cyclic(const JuiFrame *frame, uint32_t node) {
    for (uint32_t above = frame->parent[node]; above != jui_row_none; above = frame->parent[above]) {
        if (frame->row[above] == frame->row[node] && frame->context[above] == frame->context[node]) {
            return true;
        }
    }
    return false;
}

bool parts_error(JuiEngine *engine, ErrorPlace place, JuiBytes message) {
    RecordsError *error = records_writer_start(&engine->writer, records_kind_error, engine->protocol_sequence);
    if (error == 0) {
        return false;
    }
    error->code = place.code;
    error->surface = place.surface;
    error->component = place.component;
    error->message = records_writer_tail(&engine->writer, message.bytes, message.length);
    return records_writer_finish(&engine->writer) > 0;
}

__attribute__((minsize)) static void report(JuiEngine *engine, uint32_t row, const Diagnosis *diagnosis) {
    if (jui_component_noted(&engine->tables, row, diagnosis->note)) {
        return;
    }
    ErrorPlace place = {diagnosis->code, jui_component_surface(&engine->tables, row), jui_component_slot_id(&engine->tables, row)};
    if (parts_error(engine, place, (JuiBytes){(const uint8_t *)diagnosis->message, diagnosis->length})) {
        jui_component_note(&engine->tables, row, diagnosis->note);
    }
}

static const Diagnosis fixed_input = {records_code_invalid_action, jui_note_fixed, fixed_text, fixed_bytes};

void diagnose_fixed(JuiEngine *engine, uint32_t node) {
    report(engine, engine->frame.row[node], &fixed_input);
}

static const Diagnosis unheld_input = {records_code_data_error, jui_note_unheld, unheld_text, unheld_bytes};

void diagnose_unheld(JuiEngine *engine, uint32_t node) {
    report(engine, engine->frame.row[node], &unheld_input);
}

static const Diagnosis unread_regex = {records_code_expression_error, jui_note_unread_told, unread_text, unread_bytes};

static const Diagnosis unshown_figure = {records_code_data_error, jui_note_unshown_told, unshown_text, unshown_bytes};

void diagnose_painted(JuiEngine *engine, uint32_t node) {
    uint32_t row = engine->frame.row[node];
    if (jui_component_noted(&engine->tables, row, jui_note_unread)) {
        report(engine, row, &unread_regex);
    }
    if (jui_component_noted(&engine->tables, row, jui_note_unshown)) {
        report(engine, row, &unshown_figure);
    }
}

bool diagnose_node(JuiEngine *engine, uint32_t node) {
    uint32_t row = engine->frame.row[node];
    if (type_unknown(engine, row)) {
        jui_frame_leave_out(&engine->frame, node);
        report(engine, row, &unknown_type);
    }
    if (parts_is_dialog(engine, node) || !cyclic(&engine->frame, node) || jui_frame_host(&engine->frame, node) != node) {
        return false;
    }
    jui_frame_hide(&engine->frame, node);
    report(engine, row, &cyclic_reference);
    return true;
}
