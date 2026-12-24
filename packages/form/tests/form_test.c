#include "ctest/ctest.h"
#include "packages/form/form.h"

#include <string.h>

#include "core/engine/engine.h"
#include "records/records.h"

enum {
    form_slot = 1,
    form_components = 8,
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

static void money_parses_without_floats(ctest_t *test) {
    FormMoneyStyle euro = {',', ' ', 2, false, {'E', 'U', 'R'}};
    int64_t minor = 0;
    CHECK(test, form_money_parse((const uint8_t *)"1 234,5", 7, euro, &minor) && minor == 123450);
    CHECK(test, form_money_parse((const uint8_t *)"-3", 2, euro, &minor) && minor == -300);
    CHECK(test, !form_money_parse((const uint8_t *)"1,234", 5, euro, &minor));
    CHECK(test, !form_money_parse((const uint8_t *)"1,2,3", 5, euro, &minor));
    CHECK(test, !form_money_parse((const uint8_t *)"", 0, euro, &minor));
    CHECK(test, !form_money_parse((const uint8_t *)"99999999999999999999", 20, euro, &minor));
}

static bool reads(const char *text, FormMoneyStyle style, int64_t wanted) {
    int64_t minor = 0;
    return form_money_parse((const uint8_t *)text, (uint32_t)strlen(text), style, &minor) && minor == wanted;
}

static void money_reads_comma_and_point(ctest_t *test) {
    FormMoneyStyle bulgarian = money_in("bg-BG", "EUR");
    FormMoneyStyle american = money_in("en-US", "USD");
    bulgarian.digits = 2;
    american.digits = 2;
    CHECK(test, reads("75", bulgarian, 7500));
    CHECK(test, reads("12.5", bulgarian, 1250));
    CHECK(test, reads("12,5", bulgarian, 1250));
    CHECK(test, reads("12.5", american, 1250));
    CHECK(test, reads("12,5", american, 1250));
    CHECK(test, reads("-0,5", bulgarian, -50));
    CHECK(test, reads("5,", bulgarian, 500));
}

static void money_tells_grouping_from_the_decimal_sign(ctest_t *test) {
    FormMoneyStyle bulgarian = money_in("bg-BG", "EUR");
    FormMoneyStyle american = money_in("en-US", "USD");
    bulgarian.digits = 2;
    american.digits = 2;
    CHECK(test, reads("1.234,50", bulgarian, 123450));
    CHECK(test, reads("1,234.50", american, 123450));
    CHECK(test, reads("1,234", american, 123400));
    CHECK(test, reads("1,234,567", american, 123456700));
}

static void money_refuses_what_is_no_amount(ctest_t *test) {
    FormMoneyStyle american = money_in("en-US", "USD");
    int64_t minor = 0;
    american.digits = 2;
    CHECK(test, !form_money_parse((const uint8_t *)"1.2,34.5", 8, american, &minor));
    CHECK(test, !form_money_parse((const uint8_t *)"-", 1, american, &minor));
    CHECK(test, !form_money_parse((const uint8_t *)"5-", 2, american, &minor));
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
    CHECK_EQ_MEM(test, text, form_date_format(date, text), "2026-03-07", form_date_bytes);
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

static void search_matches_word_starts(ctest_t *test) {
    const uint8_t *label = (const uint8_t *)"Flat White Coffee";
    CHECK(test, form_prefix_match(label, 17, (const uint8_t *)"whi", 3));
    CHECK(test, form_prefix_match(label, 17, (const uint8_t *)"FLAT", 4));
    CHECK(test, !form_prefix_match(label, 17, (const uint8_t *)"hite", 4));
    CHECK(test, form_prefix_match(label, 17, (const uint8_t *)"", 0));
    CHECK(test, !form_prefix_match(label, 17, (const uint8_t *)"coffees", 7));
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

static void open_money_input(const char *locale, const char *currency) {
    RecordsWriter writer;
    open_surface();
    records_writer_open(&writer, buffer, buffer_bytes, 3);
    RecordsComponent *component = records_writer_start(&writer, records_kind_component, 0);
    component->surface = 0;
    component->component = 0;
    component->catalog = form_slot;
    component->type = 5;
    component->component_id = records_writer_tail(&writer, "root", 4);
    apply(&writer);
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

static void amount_property(double amount) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, buffer_bytes, 4);
    RecordsProperty *record = records_writer_start(&writer, records_kind_property, 0);
    record->key = 1;
    record->value = records_value_number;
    record->number = amount;
    apply(&writer);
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

CTEST_SUITE("form",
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
            { "money_follows_the_locale", money_follows_the_locale },
            { "currencies_know_their_digits", currencies_know_their_digits },
            { "dates_parse_and_format", dates_parse_and_format },
            { "calendars_know_weeks", calendars_know_weeks },
            { "serials_round_trip", serials_round_trip },
            { "today_follows_frame_wall_utc", today_follows_frame_wall_utc },
            { "search_matches_word_starts", search_matches_word_starts })
