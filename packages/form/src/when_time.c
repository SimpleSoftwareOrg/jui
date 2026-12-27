#include "parts.h"

enum {
    when_false_len = 5,
    when_hour_minutes = 60,
    when_hours_day = 24,
    when_hour_at = 11,
    when_minute_at = 14,
    when_year_digits = 4,
    when_weekday_letters = 3,
    when_step_5 = 5,
    when_step_10 = 10,
    when_step_30 = 30,
    when_step_60 = 60,
    when_serial_shift = 12,
    when_has_time_bit = 0x800,
    when_minute_mask = 0x7FF,
    when_fallback_year = 2027
};

bool form_when_with_time(SdkNode node) {
    return sdk_number(node, form_when_input_time) != 0 || sdk_text_length(node, form_when_input_time) != when_false_len;
}

bool form_when_disabled(SdkNode node) {
    return sdk_number(node, form_when_input_disabled) != 0;
}

bool form_when_open(SdkNode node) {
    bool raw = sdk_number(node, form_when_input_open) != 0;
    if (sdk_writes(node, form_when_input_open) != 0) {
        return raw;
    }
    return raw != ((sdk_state(node) & form_when_local_open) != 0);
}

uint32_t form_when_step(SdkNode node) {
    int32_t value = sdk_number(node, form_when_input_step);
    bool valid = value == when_step_5 || value == when_step_10 || value == form_when_default_step || value == when_step_30 || value == when_step_60;
    return valid ? (uint32_t)value : form_when_default_step;
}

static bool two_digits(const uint8_t *text, uint32_t offset, uint32_t limit, uint32_t *out) {
    uint8_t first = text[offset];
    uint8_t second = text[offset + 1];
    if (first < '0' || first > '9' || second < '0' || second > '9') {
        return false;
    }
    *out = (uint32_t)(first - '0') * form_decimal + (uint32_t)(second - '0');
    return *out < limit;
}

uint16_t form_when_short(uint32_t value) {
    return form_less(value, UINT16_MAX) & UINT16_MAX;
}

static bool parse_clock(const uint8_t *text, uint32_t serial, WhenMoment *out) {
    uint32_t hour = 0;
    uint32_t minute = 0;
    bool sep = text[form_date_bytes] == 'T' && text[when_minute_at - 1] == ':';
    if (!sep || !two_digits(text, when_hour_at, when_hours_day, &hour) || !two_digits(text, when_minute_at, when_hour_minutes, &minute)) {
        return false;
    }
    *out = (WhenMoment){serial, form_when_short(hour * when_hour_minutes + minute), true, true};
    return true;
}

bool form_when_parse(const uint8_t *text, uint32_t length, WhenMoment *out) {
    FormDate date = {0, 0, 0};
    *out = (WhenMoment){0, 0, false, false};
    if ((length != form_date_bytes && length != form_when_bytes) || !form_date_parse(text, form_date_bytes, &date) || date.year == 0) {
        return false;
    }
    if (length == form_date_bytes) {
        *out = (WhenMoment){form_serial(date), 0, false, true};
        return true;
    }
    return parse_clock(text, form_serial(date), out);
}

WhenMoment form_when_read(SdkNode node, uint32_t slot, bool mark_unshown) {
    WhenMoment moment = {0, 0, false, false};
    uint32_t full = sdk_text_length(node, slot);
    if (full == 0) {
        return moment;
    }
    uint8_t text[form_when_bytes];
    uint32_t used = form_read_text(node, slot, text, form_when_bytes);
    if (full <= form_when_bytes && form_when_parse(text, used, &moment)) {
        return moment;
    }
    if (mark_unshown) {
        sdk_unshown(node);
    }
    return (WhenMoment){0, 0, false, false};
}

WhenRule form_when_rule(SdkNode node, WhenMoment value) {
    uint32_t step = form_when_step(node);
    uint32_t extra = value.valid && value.has_time && value.minutes % step != 0 ? value.minutes : form_when_time_none;
    return (WhenRule){form_when_read(node, form_when_input_min, true), form_when_read(node, form_when_input_max, true),
                      form_when_short(step), form_when_short(extra)};
}

uint32_t form_when_pack(WhenMoment moment) {
    if (!moment.valid) {
        return 0;
    }
    return moment.serial << when_serial_shift | (moment.has_time ? when_has_time_bit : 0) | (moment.minutes & when_minute_mask);
}

static const uint8_t digits[] = "0123456789";

static void put_pair(uint8_t *out, uint32_t value) {
    out[0] = digits[value / form_decimal % form_decimal];
    out[1] = digits[value % form_decimal];
}

uint32_t form_when_format_iso(WhenMoment moment, bool with_time, uint8_t *out) {
    (void)form_date_format(form_date_of(moment.serial), out);
    if (!with_time) {
        return form_date_bytes;
    }
    out[form_date_bytes] = 'T';
    put_pair(out + when_hour_at, moment.minutes / when_hour_minutes);
    out[when_minute_at - 1] = ':';
    put_pair(out + when_minute_at, moment.minutes % when_hour_minutes);
    return form_when_bytes;
}

static void put_time(uint32_t minutes) {
    uint8_t pair[when_year_digits + 1];
    put_pair(pair, minutes / when_hour_minutes);
    pair[form_halves] = ':';
    put_pair(pair + form_halves + 1, minutes % when_hour_minutes);
    form_put_bytes(pair, when_year_digits + 1);
}

void form_when_scratch_time(uint32_t minutes) {
    sdk_scratch_clear();
    put_time(minutes);
}

static void put_day_words(FormDate date, const uint8_t *iso) {
    form_put_weekday(form_weekday(date), when_weekday_letters);
    (void)sdk_scratch_put(' ');
    if (date.day >= form_decimal) {
        (void)sdk_scratch_put(digits[date.day / form_decimal % form_decimal]);
    }
    (void)sdk_scratch_put(digits[date.day % form_decimal]);
    (void)sdk_scratch_put(' ');
    form_put_month(date.month);
    (void)sdk_scratch_put(' ');
    form_put_bytes(iso, when_year_digits);
}

void form_when_scratch_words(WhenMoment moment, bool with_time) {
    uint8_t iso[form_date_bytes];
    FormDate date = form_date_of(moment.serial);
    (void)form_date_format(date, iso);
    sdk_scratch_clear();
    put_day_words(date, iso);
    if (with_time && moment.has_time) {
        (void)sdk_scratch_put(',');
        (void)sdk_scratch_put(' ');
        put_time(moment.minutes);
    }
}

static bool has_extra(uint32_t step, uint32_t extra) {
    return extra < form_when_minutes_day && extra % step != 0;
}

uint32_t form_when_time_count(uint32_t step, uint32_t extra) {
    return form_when_minutes_day / step + (has_extra(step, extra) ? 1u : 0u);
}

uint32_t form_when_time_at(uint32_t index, uint32_t step, uint32_t extra) {
    if (!has_extra(step, extra)) {
        return index * step;
    }
    uint32_t place = extra / step + 1;
    if (index == place) {
        return extra;
    }
    return (index > place ? index - 1 : index) * step;
}

uint32_t form_when_time_index(uint32_t minutes, uint32_t step, uint32_t extra) {
    uint32_t base = minutes / step;
    if (!has_extra(step, extra)) {
        return base;
    }
    uint32_t place = extra / step + 1;
    if (minutes == extra) {
        return place;
    }
    return base >= place ? base + 1 : base;
}

bool form_when_day_allowed(uint32_t serial, const WhenRule *rule) {
    bool low = !rule->least.valid || serial >= rule->least.serial;
    bool high = !rule->most.valid || serial <= rule->most.serial;
    return low && high;
}

bool form_when_moment_allowed(uint32_t serial, uint32_t minutes, const WhenRule *rule) {
    if (!form_when_day_allowed(serial, rule)) {
        return false;
    }
    bool low = !rule->least.valid || serial > rule->least.serial || !rule->least.has_time || minutes >= rule->least.minutes;
    bool high = !rule->most.valid || serial < rule->most.serial || !rule->most.has_time || minutes <= rule->most.minutes;
    return low && high;
}

bool form_when_time_bounds(uint32_t serial, const WhenRule *rule, uint32_t *first, uint32_t *last) {
    uint32_t count = form_when_time_count(rule->step, rule->extra);
    bool found = false;
    for (uint32_t i = 0; i < count; i++) {
        if (form_when_moment_allowed(serial, form_when_time_at(i, rule->step, rule->extra), rule)) {
            *first = found ? *first : i;
            *last = i;
            found = true;
        }
    }
    return found;
}

bool form_when_pick_minutes(uint32_t serial, uint32_t preferred, const WhenRule *rule, uint32_t *out) {
    uint32_t count = form_when_time_count(rule->step, rule->extra);
    uint32_t fallback = form_when_time_none;
    for (uint32_t i = 0; i < count; i++) {
        uint32_t minutes = form_when_time_at(i, rule->step, rule->extra);
        if (!form_when_moment_allowed(serial, minutes, rule)) {
            continue;
        }
        if (minutes >= preferred) {
            *out = minutes;
            return true;
        }
        fallback = minutes;
    }
    *out = fallback;
    return fallback != form_when_time_none;
}

uint32_t form_when_fallback_serial(WhenMoment value, WhenMoment today, WhenMoment least) {
    if (value.valid) {
        return value.serial;
    }
    if (today.valid) {
        return today.serial;
    }
    return least.valid ? least.serial : form_serial((FormDate){when_fallback_year, 1, 1});
}

uint32_t form_when_base_serial(SdkNode node, WhenMoment value, WhenMoment least) {
    return form_when_fallback_serial(value, form_when_read(node, form_when_input_today, true), least);
}
