#include "ctest/ctest.h"
#include "packages/form/form.h"

#include <string.h>

#include "core/engine/engine.h"
#include "core/frame/names.h"
#include "records/records.h"

enum {
    form_slot = 1,
    form_components = 10,
    buffer_bytes = 256
};

static const char form_id[] = "io.github.simplesoftwareorg.jui.form.v1";
static JuiEngine engine;
static uint8_t buffer[buffer_bytes];
static void announce(uint64_t hash) {
    RecordsWriter writer;
    jui_engine_init(&engine);
    records_writer_open(&writer, buffer, buffer_bytes, 1);
    RecordsCatalog *record = records_writer_start(&writer, records_kind_catalog, 0);
    record->catalog = form_slot;
    record->catalog_hash = hash;
    record->catalog_id = records_writer_tail(&writer, form_id, (uint32_t)strlen(form_id));
    JuiBytes bytes = {buffer, records_writer_finish(&writer) > 0 ? writer.used : 0};
    (void)jui_engine_apply(&engine, bytes);
}
static void the_descriptor_has_every_component(ctest_t *test) {
    const SdkPackage *package = form_package();
    CHECK_EQ_U64(test, package->abi_hash, sdk_abi_hash);
    CHECK_EQ_U64(test, package->component_count, form_components);
    for (uint32_t i = 0; i < package->component_count; i++) {
        CHECK(test, package->components[i].measure != 0 && package->components[i].paint != 0);
    }
}
static void the_core_binds_form_to_its_catalog(ctest_t *test) {
    announce(form_package()->catalog_hash);
    CHECK_EQ_U64(test, jui_engine_register(&engine, form_package()), jui_package_ok);
    CHECK(test, engine.packages[form_slot] == form_package());
}
static void another_catalog_hash_is_refused(ctest_t *test) {
    announce(form_package()->catalog_hash + 1);
    CHECK_EQ_U64(test, jui_engine_register(&engine, form_package()), jui_package_catalog);
    CHECK(test, engine.packages[form_slot] == 0);
}
static void money_formats_in_minor_units(ctest_t *test) {
    uint8_t text[form_money_bytes];
    FormMoneyStyle euro = {',', ' ', 2, false, {'E', 'U', 'R'}};
    FormMoneyStyle yen = {'.', ',', 0, true, {'J', 'P', 'Y'}};
    uint32_t length = form_money_format(123456789, euro, text, form_money_bytes);
    CHECK_EQ_MEM(test, text, length, "1 234 567,89", 12);
    length = form_money_format(-7, euro, text, form_money_bytes);
    CHECK_EQ_MEM(test, text, length, "-0,07", 5);
    length = form_money_format(1500, yen, text, form_money_bytes);
    CHECK_EQ_MEM(test, text, length, "1,500", 5);
    CHECK_EQ_U64(test, form_money_format(1000000, euro, text, 4), 0);
}
static FormMoneyStyle money_in(const char *tag, const char *code) {
    FormMoneyStyle style = form_money_locale((const uint8_t *)tag, (uint32_t)strlen(tag));
    memcpy(style.code, code, sizeof style.code);
    style.digits = form_currency_digits(style.code);
    return style;
}
static void money_follows_the_locale(ctest_t *test) {
    uint8_t text[form_money_bytes];
    uint32_t length = form_money_text(-123456, money_in("en-US", "USD"), text, form_money_bytes);
    CHECK_EQ_MEM(test, text, length, "-$1,234.56", 10);
    length = form_money_text(25047, money_in("en-IE", "EUR"), text, form_money_bytes);
    CHECK_EQ_MEM(test, text, length, "\xE2\x82\xAC" "250.47", 9);
    length = form_money_text(123456, money_in("de-DE", "EUR"), text, form_money_bytes);
    CHECK_EQ_MEM(test, text, length, "1.234,56 \xE2\x82\xAC", 12);
    length = form_money_text(123456, money_in("bg-BG", "BGN"), text, form_money_bytes);
    CHECK_EQ_MEM(test, text, length, "1 234,56 BGN", 12);
    length = form_money_text(1500, money_in("ja", "JPY"), text, form_money_bytes);
    CHECK_EQ_MEM(test, text, length, "\xC2\xA5" "1,500", 7);
    length = form_money_text(990, money_in("pt-BR", "BRL"), text, form_money_bytes);
    CHECK_EQ_MEM(test, text, length, "BRL 9,90", 8);
    CHECK_EQ_U64(test, form_money_text(1000000, money_in("", "EUR"), text, 8), 0);
}
static bool reads(const char *text, FormMoneyStyle style, int64_t wanted) {
    int64_t minor = 0;
    return form_money_parse((const uint8_t *)text, (uint32_t)strlen(text), style, &minor) && minor == wanted;
}
static bool refuses(const char *text, FormMoneyStyle style) {
    int64_t minor = 0;
    return !form_money_parse((const uint8_t *)text, (uint32_t)strlen(text), style, &minor);
}
static void money_parses_without_floats(ctest_t *test) {
    FormMoneyStyle euro = {',', ' ', 2, false, {'E', 'U', 'R'}};
    CHECK(test, reads("1 234,5", euro, 123450) && reads("-3", euro, -300));
    CHECK(test, refuses("1,234", euro) && refuses("1,2,3", euro) && refuses("", euro));
    CHECK(test, refuses("99999999999999999999", euro));
}
static void money_reads_comma_and_point(ctest_t *test) {
    FormMoneyStyle bulgarian = money_in("bg-BG", "EUR"), american = money_in("en-US", "USD");
    CHECK(test, reads("75", bulgarian, 7500) && reads("12.5", bulgarian, 1250) && reads("12,5", bulgarian, 1250));
    CHECK(test, reads("12.5", american, 1250) && reads("12,5", american, 1250));
    CHECK(test, reads("-0,5", bulgarian, -50) && reads("5,", bulgarian, 500));
}
static void money_tells_grouping_from_the_decimal_sign(ctest_t *test) {
    FormMoneyStyle bulgarian = money_in("bg-BG", "EUR"), american = money_in("en-US", "USD");
    CHECK(test, reads("1.234,50", bulgarian, 123450) && reads("1,234.50", american, 123450));
    CHECK(test, reads("1,234", american, 123400) && reads("1,234,567", american, 123456700));
}
static void money_refuses_what_is_no_amount(ctest_t *test) {
    FormMoneyStyle american = money_in("en-US", "USD"), lev = money_in("bg-BG", "BGN");
    const char *bad[] = {"(5,00)", "(5,00", "5,00)", "( 5,00 )", "(5,00) лв.", "(5,00).",
                         "5,00(", "5,00)(", "5,00()(", "-(5,00)", "(-5,00)", "(", ")", "(5,00)()"};
    const char *good[] = {"5,00()", "5,00(.)", "5,00().", "5()"};
    for (uint32_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        CHECK(test, refuses(bad[i], lev));
    }
    for (uint32_t i = 0; i < sizeof good / sizeof good[0]; i++) {
        CHECK(test, reads(good[i], lev, 500));
    }
    CHECK(test, reads("-5,00", lev, -500) && refuses("1.2,34.5", american) && refuses("-", american) && refuses("5-", american) && refuses(",,", american));
}
static void money_leaves_outer_currency_points(ctest_t *test) {
    struct { const char *text, *tag, *code; int64_t wanted; bool valid; } cases[] = {
        {"12,50.", "bg-BG", "BGN", 1250, 1}, {".12,50", "bg-BG", "BGN", 1250, 1}, {"12,50", "bg-BG", "BGN", 1250, 1},
        {"12,50.", "da-DK", "DKK", 1250, 1}, {".12.50", "de-CH", "CHF", 1250, 1}, {".12.50", "en-IN", "INR", 1250, 1},
        {"12,5", "bg-BG", "EUR", 1250, 1}, {"1.250,50.", "bg-BG", "BGN", 125050, 1}, {"1 250,50.", "bg-BG", "BGN", 125050, 1},
        {"1250,50.", "bg-BG", "BGN", 125050, 1}, {"5,", "bg-BG", "BGN", 500, 1}, {",5", "bg-BG", "BGN", 50, 1},
        {".5", "bg-BG", "BGN", 50, 1}, {"5.", "bg-BG", "BGN", 500, 1}, {"-3", "bg-BG", "BGN", -300, 1},
        {"-12,50.", "bg-BG", "BGN", -1250, 1}, {"-.12,50", "bg-BG", "BGN", -1250, 1}, {".12,50.", "bg-BG", "BGN", 1250, 1},
        {"1.250.", "de-DE", "EUR", 125000, 1}, {"1.250", "de-DE", "EUR", 125000, 1}, {"1,250", "ja", "JPY", 1250, 1},
        {"1,250.", "ja", "JPY", 1250, 1}, {"12.5.2026", "bg-BG", "BGN", 0, 0}, {"1,2,3", "bg-BG", "BGN", 0, 0},
        {".5.", "bg-BG", "BGN", 0, 0}, {"1.250.", "bg-BG", "BGN", 0, 0}, {"1.250", "bg-BG", "BGN", 0, 0},
        {"12,50.-", "bg-BG", "BGN", 0, 0}, {".-12,50", "bg-BG", "BGN", 0, 0}, {"12 лв. 5 ст", "bg-BG", "BGN", 0, 0},
        {"12€50", "bg-BG", "BGN", 0, 0}, {"лв. 12", "bg-BG", "BGN", 1200, 1}, {"Fr. -12.50", "bg-BG", "BGN", -1250, 1},
        {"лв. -12,50", "bg-BG", "BGN", -1250, 1}, {"12.50 лв.", "bg-BG", "BGN", 1250, 1}, {"лв. 12,50", "bg-BG", "BGN", 1250, 1},
        {"BGN 1 250,50", "bg-BG", "BGN", 125050, 1}, {"12 kr. 5 øre", "da-DK", "DKK", 0, 0}, {"1'250.50", "de-CH", "CHF", 125050, 1},
        {"BGN 12,50 лв.", "bg-BG", "BGN", 1250, 1}, {"12,50 лв.\n3,00 лв.", "bg-BG", "BGN", 0, 0}, {"12a5", "bg-BG", "BGN", 0, 0},
        {"Fr. -12.50", "de-CH", "CHF", -1250, 1}, {"1/2", "bg-BG", "BGN", 0, 0}, {"5,00 (20 ДДС)", "bg-BG", "BGN", 0, 0},
        {"--5", "bg-BG", "BGN", 0, 0}, {"5-", "bg-BG", "BGN", 0, 0}, {"лв.", "bg-BG", "BGN", 0, 0},
        {"лв.5", "bg-BG", "BGN", 500, 1}, {"лв. .5", "bg-BG", "BGN", 50, 1}, {"5,00 (с ДДС)", "bg-BG", "BGN", 500, 1},
        {"-$1,234.56", "en-US", "USD", -123456, 1}, {"-Fr. -12.50", "de-CH", "CHF", 0, 0},
        {"$.50", "en-US", "USD", 50, 1}, {"-$.50", "en-US", "USD", -50, 1}, {"US$.50", "en-US", "USD", 50, 1},
        {"€.50", "en-IE", "EUR", 50, 1}, {"£.99", "en-GB", "GBP", 99, 1}, {"$1.50", "en-US", "USD", 150, 1},
        {"kr.5", "da-DK", "DKK", 500, 1}, {"Fr.12.50", "de-CH", "CHF", 1250, 1}};
    for (uint32_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        FormMoneyStyle style = money_in(cases[i].tag, cases[i].code);
        CHECK(test, cases[i].valid ? reads(cases[i].text, style, cases[i].wanted) : refuses(cases[i].text, style));
    }
}
static void currencies_know_their_digits(ctest_t *test) {
    CHECK_EQ_U64(test, form_currency_digits((const uint8_t *)"EUR"), 2);
    CHECK_EQ_U64(test, form_currency_digits((const uint8_t *)"BGN"), 2);
    CHECK_EQ_U64(test, form_currency_digits((const uint8_t *)"JPY"), 0);
    CHECK_EQ_U64(test, form_currency_digits((const uint8_t *)"KWD"), 3);
    CHECK_EQ_U64(test, form_currency_digits((const uint8_t *)"RWF"), 0);
    CHECK_EQ_U64(test, form_currency_digits((const uint8_t *)"XPF"), 0);
}

static void dates_parse_and_format(ctest_t *test) {
    FormDate date = {0, 0, 0};
    uint8_t text[form_date_bytes];
    CHECK(test, form_date_parse((const uint8_t *)"2024-02-29", form_date_bytes, &date));
    CHECK(test, date.year == 2024 && date.month == 2 && date.day == 29);
    CHECK(test, !form_date_parse((const uint8_t *)"2025-02-29", form_date_bytes, &date));
    CHECK(test, !form_date_parse((const uint8_t *)"2025-13-01", form_date_bytes, &date));
    CHECK(test, !form_date_parse((const uint8_t *)"2025/01/01", form_date_bytes, &date));
    date = (FormDate){2026, 3, 7};
    form_date_format(date, text);
    CHECK_EQ_MEM(test, text, form_date_bytes, "2026-03-07", form_date_bytes);
}

static bool same_date(FormDate first, FormDate second) {
    return first.year == second.year && first.month == second.month && first.day == second.day;
}

static void serials_round_trip(ctest_t *test) {
    uint32_t start = form_serial((FormDate){2024, 2, 28});
    CHECK(test, same_date(form_date_of(start + 1), (FormDate){2024, 2, 29}));
    CHECK(test, same_date(form_date_of(start + 2), (FormDate){2024, 3, 1}));
    CHECK(test, same_date(form_date_of(form_serial((FormDate){1999, 12, 31}) + 1), (FormDate){2000, 1, 1}));
    CHECK_EQ_U64(test, form_serial((FormDate){2027, 1, 1}) - form_serial((FormDate){2026, 1, 1}), 365);
    CHECK(test, same_date(form_date_of(form_months_moved(form_serial((FormDate){2026, 1, 31}), 1)), (FormDate){2026, 2, 28}));
    CHECK(test, same_date(form_date_of(form_months_moved(form_serial((FormDate){2026, 1, 15}), -1)), (FormDate){2025, 12, 15}));
    CHECK(test, same_date(form_date_of(form_months_moved(form_serial((FormDate){2024, 2, 29}), 12)), (FormDate){2025, 2, 28}));
}

static void calendars_know_weeks(ctest_t *test) {
    CHECK_EQ_U64(test, form_weekday((FormDate){2026, 12, 19}), 5);
    CHECK_EQ_U64(test, form_weekday((FormDate){2024, 2, 29}), 3);
    CHECK_EQ_U64(test, form_weekday((FormDate){2000, 1, 1}), 5);
    CHECK_EQ_U64(test, form_weekday((FormDate){2026, 6, 1}), 0);
    CHECK_EQ_U64(test, form_days_in_month(1900, 2), 28);
    CHECK_EQ_U64(test, form_days_in_month(2000, 2), 29);
    CHECK_EQ_U64(test, form_days_in_month(2026, 4), 30);
    CHECK_EQ_U64(test, form_days_in_month(2026, 12), 31);
}

static void send_frame(uint64_t wall) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, 1);
    RecordsFrame *record = records_writer_start(&writer, records_kind_frame, 0);
    record->wall = wall;
    JuiBytes bytes = {buffer, records_writer_finish(&writer) > 0 ? writer.used : 0};
    (void)jui_engine_apply(&engine, bytes);
}

static FormDate today_at(uint64_t wall) {
    send_frame(wall);
    jui_frame_enter(&engine);
    FormDate date = form_today();
    jui_frame_enter(0);
    return date;
}

static void today_follows_frame_wall_utc(ctest_t *test) {
    jui_engine_init(&engine);
    jui_frame_enter(&engine);
    CHECK_EQ_U64(test, sdk_today(), 0);
    CHECK(test, same_date(today_at(0), (FormDate){1970, 1, 1}));
    CHECK(test, same_date(today_at(1709208000000ULL), (FormDate){2024, 2, 29}));
    CHECK(test, same_date(today_at(1797724799999ULL), (FormDate){2026, 12, 19}));
    CHECK(test, same_date(today_at(1797724800000ULL), (FormDate){2026, 12, 20}));
    CHECK(test, same_date(today_at(1798761599999ULL), (FormDate){2026, 12, 31}));
    CHECK(test, same_date(today_at(1798761600000ULL), (FormDate){2027, 1, 1}));
    CHECK(test, same_date(today_at(4107542399999ULL), (FormDate){2100, 2, 28}));
    CHECK(test, same_date(today_at(4107542400000ULL), (FormDate){2100, 3, 1}));
}

static void apply(RecordsWriter *writer) {
    JuiBytes bytes = {buffer, records_writer_finish(writer) > 0 ? writer->used : 0};
    (void)jui_engine_apply(&engine, bytes);
}

static void text_property(uint32_t component, uint32_t key, const char *text) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, 4);
    RecordsProperty *record = records_writer_start(&writer, records_kind_property, 0);
    record->surface = 0;
    record->component = component;
    record->key = key;
    record->value = records_value_string;
    record->text = records_writer_tail(&writer, text, (uint32_t)strlen(text));
    apply(&writer);
}
static void open_surface(void) {
    RecordsWriter writer;
    announce(form_package()->catalog_hash);
    (void)jui_engine_register(&engine, form_package());
    records_writer_open(&writer, buffer, buffer_bytes, 2);
    RecordsSurfaceCreate *surface = records_writer_start(&writer, records_kind_surface_create, 0);
    surface->surface = 0;
    surface->catalog = form_slot;
    surface->surface_id = records_writer_tail(&writer, "main", 4);
    apply(&writer);
}
static void open_component(uint32_t type) {
    RecordsWriter writer;
    open_surface();
    records_writer_open(&writer, buffer, buffer_bytes, 3);
    RecordsViewport *viewport = records_writer_start(&writer, records_kind_viewport, 0);
    viewport->width = 360;
    viewport->height = 640;
    apply(&writer);
    records_writer_open(&writer, buffer, buffer_bytes, 4);
    RecordsComponent *component = records_writer_start(&writer, records_kind_component, 0);
    component->surface = 0;
    component->component = 0;
    component->catalog = form_slot;
    component->type = type;
    component->component_id = records_writer_tail(&writer, "root", 4);
    apply(&writer);
}
static void open_money_input(const char *locale, const char *currency) {
    open_component(5);
    text_property(0, 3, locale);
    text_property(0, 2, currency);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
}
static uint32_t measure_money_input_evals(const char *locale) {
    open_money_input(locale, "USD");
    uint32_t before = engine.frame.text_evals;
    form_package()->components[5].paint(0, sdk_point(0, 0), sdk_size(240, 40));
    return engine.frame.text_evals - before;
}
static void money_input_locale_evals_do_not_grow_with_length(ctest_t *test) {
    uint32_t short_evals = measure_money_input_evals("en");
    uint32_t long_evals = measure_money_input_evals("en-US-0123456789");
    CHECK(test, engine.frame.nodes > 0);
    CHECK_EQ_U64(test, long_evals, short_evals);
}
static void number_property(uint32_t key, double amount) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, 4);
    RecordsProperty *record = records_writer_start(&writer, records_kind_property, 0);
    record->key = key;
    record->value = records_value_number;
    record->number = amount;
    apply(&writer);
}
static void amount_property(double amount) {
    number_property(1, amount);
}
static void keep_locals_of_others(void) {
    for (uint32_t i = 0; i < jui_local_text_cap; i++) {
        engine.local_texts.texts[i].row = 100 + i;
        engine.local_texts.texts[i].item = jui_row_none;
        engine.local_texts.texts[i].length = 1;
    }
    engine.local_texts.count = jui_local_text_cap;
}
static uint32_t money_event(uint32_t kind, uint32_t argument) {
    return form_package()->components[5].event(0, kind, argument);
}
static void a_money_input_without_room_for_its_text_changes_nothing(ctest_t *test) {
    open_money_input("en", "USD");
    amount_property(5000);
    keep_locals_of_others();
    CHECK_EQ_U64(test, money_event(sdk_event_press, sdk_point(20, 10)), 1);
    CHECK_EQ_U64(test, sdk_state(0), 0);
    CHECK_EQ_U64(test, money_event(sdk_event_text, '7'), 0);
    engine.local_texts.count = 0;
    CHECK_EQ_U64(test, money_event(sdk_event_press, sdk_point(20, 10)), 1);
    CHECK_EQ_U64(test, sdk_state(0), 5000 * 2 + 1);
}

static const JuiA11yRow *find_a11y_row(uint32_t row, uint32_t column) {
    for (uint32_t i = 0; i < engine.frame.a11y_rows.count; i++) {
        const JuiA11yRow *entry = &engine.frame.a11y_rows.rows[i];
        if (entry->row == row && entry->column == column) {
            return entry;
        }
    }
    return 0;
}

static bool bytes_is(JuiBytes name, const char *text) {
    return name.length == strlen(text) && memcmp(name.bytes, text, name.length) == 0;
}

static bool entry_text_is(uint32_t node, uint32_t offset, uint32_t length, const char *text) {
    return bytes_is(jui_frame_name(&engine, node, offset, length), text);
}

static void check_day(ctest_t *test, uint32_t place, const char *date, uint32_t flags) {
    const JuiA11yRow *entry = find_a11y_row(place >> 8, place & 255);
    CHECK(test, entry != 0);
    if (entry == 0) {
        return;
    }
    CHECK_EQ_U64(test, entry->role, sdk_role_cell);
    CHECK(test, entry->down[0] == (place >> 8) + 1 && entry->down[1] == 0);
    CHECK(test, entry->across[0] == (place & 255) && entry->across[1] == 7);
    CHECK(test, entry_text_is(entry->node, entry->text_offset, entry->text_length, date));
    uint32_t mask = sdk_a11y_active | sdk_a11y_selected | sdk_a11y_has_selected | sdk_a11y_disabled;
    CHECK_EQ_U64(test, entry->flags & mask, flags | sdk_a11y_has_selected);
}

static void check_week_bounds(ctest_t *test, const JuiA11yRow *first, const JuiA11yRow *week, const JuiA11yRow *day) {
    CHECK_EQ_U64(test, sdk_left(first->point), sdk_left(week->point));
    CHECK_EQ_U64(test, sdk_width(week->size), sdk_width(day->size) * 7);
    CHECK_EQ_U64(test, sdk_height(week->size), sdk_height(day->size));
    CHECK_EQ_U64(test, sdk_left(day->point), sdk_left(week->point) + sdk_width(day->size) * 3);
    CHECK_EQ_U64(test, sdk_top(day->point), sdk_top(week->point));
}

static void check_week_box(ctest_t *test) {
    const JuiA11yRow *first = find_a11y_row(1, 0);
    const JuiA11yRow *week = find_a11y_row(3, 0);
    const JuiA11yRow *day = find_a11y_row(3, 4);
    bool found = first != 0 && week != 0 && day != 0;
    CHECK(test, found);
    if (!found) {
        return;
    }
    CHECK_EQ_U64(test, week->role, sdk_role_row);
    CHECK_EQ_U64(test, week->down[0], 4);
    CHECK_EQ_U64(test, week->across[1], 7);
    check_week_bounds(test, first, week, day);
}

static void calendar_is_a_grid_of_week_rows_and_day_cells(ctest_t *test) {
    open_component(4);
    text_property(0, 0, "2026-12-16");
    text_property(0, 2, "2026-12");
    text_property(0, 8, "2026-12-05");
    text_property(0, 9, "2026-12-20");
    number_property(10, 7);
    jui_engine_frame(&engine);
    CHECK(test, engine.frame.a11y_count > 0 && engine.frame.a11y[0].role == sdk_role_grid);
    CHECK(test, entry_text_is(engine.frame.a11y[0].node, engine.frame.a11y[0].text_offset, engine.frame.a11y[0].text_length, "Dec 2026"));
    CHECK_EQ_U64(test, engine.frame.a11y[0].flags & (sdk_a11y_has_selected | sdk_a11y_selected), 0);
    CHECK_EQ_U64(test, engine.frame.a11y_rows.count, 38);
    check_week_box(test);
    check_day(test, 3 << 8 | 4, "2026-12-16", sdk_a11y_active | sdk_a11y_selected);
    check_day(test, 1 << 8 | 3, "2026-12-01", sdk_a11y_disabled);
    check_day(test, 4 << 8 | 2, "2026-12-21", sdk_a11y_disabled);
}

static void calendar_monday_first_and_six_week_month(ctest_t *test) {
    open_component(4);
    text_property(0, 0, "2026-12-16");
    text_property(0, 2, "2026-12");
    number_property(10, 1);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.a11y_rows.count, 38);
    check_day(test, 3 << 8 | 3, "2026-12-16", sdk_a11y_active | sdk_a11y_selected);
    check_day(test, 1 << 8 | 2, "2026-12-01", 0);
    open_component(4);
    text_property(0, 2, "2026-08");
    number_property(10, 7);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.a11y_rows.count, 39);
}

static void calendar_week_view_emits_only_cursor_week(ctest_t *test) {
    open_component(4);
    text_property(0, 0, "2026-12-31");
    text_property(0, 2, "2026-12");
    number_property(3, 2);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.a11y_rows.count, 7);
    CHECK(test, find_a11y_row(5, 0) != 0);
    check_day(test, 5 << 8 | 4, "2026-12-31", sdk_a11y_active | sdk_a11y_selected);
    open_component(4);
    text_property(0, 0, "2026-12-01");
    text_property(0, 2, "2026-12");
    number_property(3, 2);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.a11y_rows.count, 9);
    CHECK(test, find_a11y_row(1, 0) != 0);
    check_day(test, 1 << 8 | 2, "2026-12-01", sdk_a11y_active | sdk_a11y_selected);
}

static void check_picker_closed(ctest_t *test) {
    CHECK_EQ_U64(test, engine.frame.a11y_rows.count, 0);
    CHECK_EQ_U64(test, engine.frame.a11y_count, 1);
    CHECK_EQ_U64(test, engine.frame.a11y[0].role, sdk_role_button);
    CHECK(test, entry_text_is(engine.frame.a11y[0].node, engine.frame.a11y[0].text_offset, engine.frame.a11y[0].text_length, "Stay"));
    CHECK_EQ_U64(test, engine.frame.a11y[0].flags & (sdk_a11y_has_expanded | sdk_a11y_expanded), sdk_a11y_has_expanded);
}

static void check_picker_grid(ctest_t *test, const char *value) {
    const JuiA11y *grid = &engine.frame.a11y[0];
    CHECK_EQ_U64(test, engine.frame.a11y_count, 1);
    CHECK_EQ_U64(test, grid->role, sdk_role_grid);
    CHECK(test, entry_text_is(grid->node, grid->text_offset, grid->text_length, "Stay"));
    CHECK(test, bytes_is(jui_frame_text(&engine.frame, grid->value_offset, grid->value_length), value));
    CHECK_EQ_U64(test, grid->flags & (sdk_a11y_has_expanded | sdk_a11y_expanded), sdk_a11y_has_expanded | sdk_a11y_expanded);
    CHECK_EQ_U64(test, grid->flags & (sdk_a11y_has_selected | sdk_a11y_selected), 0);
}

static void date_range_picker_shares_month_rows_when_open(ctest_t *test) {
    open_component(3);
    text_property(0, 0, "Stay");
    text_property(0, 1, "2026-12-10");
    text_property(0, 2, "2026-12-12");
    text_property(0, 3, "2026-12-05");
    text_property(0, 4, "2026-12-20");
    number_property(5, 0);
    jui_engine_frame(&engine);
    check_picker_closed(test);
    number_property(5, 1);
    jui_engine_frame(&engine);
    check_picker_grid(test, "2026-12-10");
    CHECK_EQ_U64(test, engine.frame.a11y_rows.count, 38);
    check_day(test, 2 << 8 | 4, "2026-12-10", sdk_a11y_active | sdk_a11y_selected);
    check_day(test, 2 << 8 | 6, "2026-12-12", sdk_a11y_selected);
    check_day(test, 2 << 8 | 7, "2026-12-13", 0);
    check_day(test, 4 << 8 | 1, "2026-12-21", sdk_a11y_disabled);
    jui_frame_enter(&engine);
    CHECK_EQ_U64(test, form_package()->components[3].event(0, sdk_event_key, sdk_key_page_up), 1);
    jui_engine_frame(&engine);
    check_picker_grid(test, "2026-11-10");
    number_property(5, 0);
    jui_engine_frame(&engine);
    check_picker_closed(test);
}

CTEST_SUITE("form",
            { "calendar_is_a_grid_of_week_rows_and_day_cells", calendar_is_a_grid_of_week_rows_and_day_cells },
            { "calendar_monday_first_and_six_week_month", calendar_monday_first_and_six_week_month },
            { "calendar_week_view_emits_only_cursor_week", calendar_week_view_emits_only_cursor_week },
            { "date_range_picker_shares_month_rows_when_open", date_range_picker_shares_month_rows_when_open },
            { "a_money_input_without_room_for_its_text_changes_nothing", a_money_input_without_room_for_its_text_changes_nothing },
            { "money_input_locale_evals_do_not_grow_with_length", money_input_locale_evals_do_not_grow_with_length },
            { "the_descriptor_has_every_component", the_descriptor_has_every_component },
            { "the_core_binds_form_to_its_catalog", the_core_binds_form_to_its_catalog },
            { "another_catalog_hash_is_refused", another_catalog_hash_is_refused },
            { "money_formats_in_minor_units", money_formats_in_minor_units },
            { "money_parses_without_floats", money_parses_without_floats },
            { "money_reads_comma_and_point", money_reads_comma_and_point },
            { "money_tells_grouping_from_the_decimal_sign", money_tells_grouping_from_the_decimal_sign },
            { "money_refuses_what_is_no_amount", money_refuses_what_is_no_amount },
            { "money_leaves_outer_currency_points", money_leaves_outer_currency_points },
            { "money_follows_the_locale", money_follows_the_locale },
            { "currencies_know_their_digits", currencies_know_their_digits },
            { "dates_parse_and_format", dates_parse_and_format },
            { "calendars_know_weeks", calendars_know_weeks },
            { "serials_round_trip", serials_round_trip },
            { "today_follows_frame_wall_utc", today_follows_frame_wall_utc })
