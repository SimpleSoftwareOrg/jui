#include "internal.h"

enum {
    decimal_base = 10,
    year_digits = 4,
    pair_digits = 2,
    millis_digits = 3,
    month_count = 12,
    day_max = 31,
    hour_count = 24,
    minute_count = 60,
    minutes_per_day = 1440,
    week_days = 7,
    noon = 12,
    february = 2,
    march = 3,
    year_days = 365,
    month_run = 153,
    half_run = 2,
    run_months = 5,
    leap_day = 29,
    fraction_cap = 32,
    token_bytes = 4
};

typedef struct {
    int32_t year;
    int32_t month;
    int32_t day;
    int32_t hour;
    int32_t minute;
    int32_t second;
    int32_t millis;
    int32_t offset;
} Moment;

typedef enum {
    field_year,
    field_short_year,
    field_month,
    field_day,
    field_weekday,
    field_hour,
    field_clock,
    field_minute,
    field_second,
    field_half,
    field_count
} Field;

enum {
    whole_name = 0,
    short_name = 3,
    weekday_names = month_count + 1,
    half_names = weekday_names + week_days
};

typedef struct {
    char text[token_bytes + 1];
    uint8_t field;
    uint8_t width;
} Token;

static const Token tokens[] = {
    {"yyyy", field_year, 1},          {"yy", field_short_year, pair_digits}, {"MMMM", field_month, whole_name}, {"MMM", field_month, short_name},
    {"MM", field_month, pair_digits}, {"M", field_month, 1},                 {"EEEE", field_weekday, whole_name}, {"E", field_weekday, short_name},
    {"dd", field_day, pair_digits},   {"d", field_day, 1},                   {"HH", field_hour, pair_digits},   {"H", field_hour, 1},
    {"hh", field_clock, pair_digits}, {"h", field_clock, 1},                 {"mm", field_minute, pair_digits}, {"ss", field_second, pair_digits},
    {"a", field_half, whole_name},
};
static const char names[] = "JanuaryFebruaryMarchAprilMayJuneJulyAugustSeptemberOctoberNovemberDecember"
                            "MondayTuesdayWednesdayThursdayFridaySaturdaySundayAMPM";
static const uint8_t name_starts[] = {0, 7, 15, 20, 25, 28, 32, 36, 42, 51, 58, 66, 74, 80, 87, 96, 104, 110, 118, 124, 126, 128};
static const uint8_t month_days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
static const int32_t leap_cycle = 4;
static const int32_t leap_centuries = 16;
static const int32_t century = 100;
static const int32_t era_years = 400;
static const uint8_t month_shifts[] = {6, 2, 1, 4, 6, 2, 4, 0, 3, 5, 1, 3};

static bool leap(int32_t year) {
    return year % (year % century != 0 ? leap_cycle : leap_centuries) == 0;
}

static int32_t days_in(int32_t year, int32_t month) {
    return month == february && leap(year) ? leap_day : month_days[month - 1];
}

static void read_fraction(EvalScan *scan, Moment *moment) {
    if (!eval_scan_take(scan, '.') && !eval_scan_take(scan, ',')) {
        return;
    }
    scan->fine = scan->fine && eval_scan_digit(scan);
    for (uint32_t i = 0; i < millis_digits; i++) {
        bool has = eval_scan_digit(scan);
        moment->millis = moment->millis * decimal_base + (has ? scan->text.bytes[scan->spot] - '0' : 0);
        scan->spot += has ? 1 : 0;
    }
    for (uint32_t i = millis_digits; i < fraction_cap && eval_scan_digit(scan); i++) {
        scan->spot++;
    }
}

static void read_zone(EvalScan *scan, Moment *moment) {
    if (eval_scan_take(scan, 'Z')) {
        return;
    }
    bool negative = eval_scan_take(scan, '-');
    if (!negative && !eval_scan_take(scan, '+')) {
        return;
    }
    int32_t hours = eval_scan_number(scan, pair_digits);
    bool colon = eval_scan_take(scan, ':');
    int32_t minutes = eval_scan_digit(scan) || colon ? eval_scan_number(scan, pair_digits) : 0;
    int32_t total = hours * minute_count + minutes;
    moment->offset = negative ? -total : total;
    scan->fine = scan->fine && hours < hour_count && minutes < minute_count;
}

static void read_time(EvalScan *scan, Moment *moment) {
    if (!eval_scan_take(scan, 'T') && !eval_scan_take(scan, ' ')) {
        return;
    }
    moment->hour = eval_scan_number(scan, pair_digits);
    if (eval_scan_take(scan, ':')) {
        moment->minute = eval_scan_number(scan, pair_digits);
        moment->second = eval_scan_take(scan, ':') ? eval_scan_number(scan, pair_digits) : 0;
        read_fraction(scan, moment);
    }
    read_zone(scan, moment);
    scan->fine = scan->fine && moment->hour < hour_count && moment->minute < minute_count && moment->second < minute_count;
}

static bool parse_moment(JuiBytes text, Moment *moment) {
    EvalScan scan = {text, 0, true};
    Moment blank = {0, 0, 0, 0, 0, 0, 0, 0};
    *moment = blank;
    moment->year = eval_scan_number(&scan, year_digits);
    scan.fine = eval_scan_take(&scan, '-');
    moment->month = eval_scan_number(&scan, pair_digits);
    scan.fine = eval_scan_take(&scan, '-');
    moment->day = eval_scan_number(&scan, pair_digits);
    bool dated = scan.fine && moment->year > 0 && moment->month >= 1 && moment->month <= month_count;
    scan.fine = dated && moment->day >= 1 && moment->day <= days_in(moment->year, moment->month);
    read_time(&scan, moment);
    return scan.fine && scan.spot == text.length;
}

static void move_day(Moment *moment, int32_t days) {
    moment->day += days;
    int32_t last = days_in(moment->year, moment->month);
    int32_t months = moment->day < 1 ? -1 : (moment->day > last ? 1 : 0);
    int32_t month = moment->month + months;
    int32_t years = month < 1 ? -1 : (month > month_count ? 1 : 0);
    moment->month = month - years * month_count;
    moment->year += years;
    if (months != 0) {
        moment->day = months < 0 ? days_in(moment->year, moment->month) : 1;
    }
}

static void to_utc(Moment *moment) {
    int32_t minutes = moment->hour * minute_count + moment->minute - moment->offset;
    int32_t carry = minutes < 0 ? -1 : (minutes >= minutes_per_day ? 1 : 0);
    minutes -= carry * minutes_per_day;
    move_day(moment, carry);
    moment->hour = minutes / minute_count;
    moment->minute = minutes % minute_count;
    moment->offset = 0;
}

static bool put_iso(JuiExpr *expr, Moment moment) {
    static const uint8_t marks[] = "--T::.Z";
    static const uint8_t widths[] = {year_digits, pair_digits, pair_digits, pair_digits, pair_digits, pair_digits, millis_digits};
    to_utc(&moment);
    const int32_t fields[] = {moment.year, moment.month, moment.day, moment.hour, moment.minute, moment.second, moment.millis};
    bool fine = true;
    for (uint32_t i = 0; fine && i < sizeof fields / sizeof fields[0]; i++) {
        fine = eval_put_number(expr, fields[i], widths[i]) && eval_put(expr, marks + i, 1);
    }
    return fine;
}

static int32_t weekday(const Moment *moment) {
    int32_t year = moment->year - (moment->month <= february ? 1 : 0);
    return (year + year / leap_cycle - year / century + year / era_years + month_shifts[moment->month - 1] + moment->day) % week_days;
}

static const Token *token_at(JuiBytes format, uint32_t spot, uint32_t *length) {
    for (uint32_t i = 0; i < sizeof tokens / sizeof tokens[0]; i++) {
        const char *text = tokens[i].text;
        uint32_t size = 0;
        while (text[size] != 0 && spot + size < format.length && format.bytes[spot + size] == (uint8_t)text[size]) {
            size++;
        }
        if (text[size] == 0) {
            *length = size;
            return &tokens[i];
        }
    }
    *length = 1;
    return 0;
}

static bool put_field(JuiExpr *expr, const Token *token, const int32_t *values) {
    int32_t value = values[token->field];
    bool early = token->field == field_short_year && values[field_year] < century;
    if (token->width != whole_name && token->width != short_name) {
        return eval_put_number(expr, value, early ? 1 : token->width);
    }
    uint32_t start = name_starts[value - 1];
    uint32_t length = token->width == short_name ? short_name : name_starts[value] - start;
    return eval_put(expr, (const uint8_t *)names + start, length);
}

typedef struct {
    int32_t field[field_count];
} FieldValues;

static FieldValues values_of(const Moment *moment) {
    return (FieldValues){{
        [field_year] = moment->year,
        [field_short_year] = moment->year % century,
        [field_month] = moment->month,
        [field_day] = moment->day,
        [field_weekday] = weekday_names + weekday(moment),
        [field_hour] = moment->hour,
        [field_clock] = moment->hour % noon == 0 ? noon : moment->hour % noon,
        [field_minute] = moment->minute,
        [field_second] = moment->second,
        [field_half] = half_names + moment->hour / noon,
    }};
}

static bool put_pattern(JuiExpr *expr, JuiBytes format, const Moment *moment) {
    FieldValues values = values_of(moment);
    bool fine = true;
    uint32_t length = 1;
    for (uint32_t spot = 0; fine && spot < format.length; spot += length) {
        const Token *token = token_at(format, spot, &length);
        fine = token != 0 ? put_field(expr, token, values.field) : eval_put(expr, format.bytes + spot, 1);
    }
    return fine;
}

__attribute__((minsize)) JuiExprStatus eval_format_date_call(const EvalCall *call, JuiValue *result) {
    JuiValue value;
    JuiValue format;
    eval_argument(call, "value", &value);
    eval_argument(call, "format", &format);
    JuiBytes pattern = {(const uint8_t *)"yyyy-MM-dd", sizeof "yyyy-MM-dd" - 1};
    Moment moment;
    uint32_t start = call->expr->scratch_used;
    eval_string("", result);
    if (value.type != jui_type_string || !parse_moment(value.text, &moment)) {
        return jui_expr_ok;
    }
    if (!eval_missing_raw(&format) && !eval_text_raw(call, &format, &pattern)) {
        return jui_expr_full;
    }
    bool fine = jui_bytes_is(pattern, "ISO") ? put_iso(call->expr, moment) : put_pattern(call->expr, pattern, &moment);
    eval_since(call->expr, start, result);
    return fine ? jui_expr_ok : jui_expr_full;
}

static int64_t minutes_of(const Moment *moment) {
    int32_t early = moment->month <= february ? 1 : 0;
    int32_t year = moment->year - early;
    int32_t months = moment->month - march + early * month_count;
    int32_t days = year * year_days + year / leap_cycle - year / century + year / era_years + (months * month_run + half_run) / run_months + moment->day;
    return (int64_t)days * minutes_per_day + moment->hour * minute_count + moment->minute - moment->offset;
}

__attribute__((minsize)) void eval_between_call(const EvalCall *call, JuiValue *result) {
    JuiValue from;
    JuiValue until;
    JuiValue span;
    Moment first;
    Moment second;
    eval_argument(call, "from", &from);
    eval_argument(call, "to", &until);
    eval_argument(call, "span", &span);
    int64_t size = span.type == jui_type_absent ? 1 : jui_expr_whole_raw(&span);
    bool texts = from.type == jui_type_string && until.type == jui_type_string;
    if (texts && size > 0 && parse_moment(from.text, &first) && parse_moment(until.text, &second)) {
        int64_t minutes = minutes_of(&second) - minutes_of(&first);
        eval_blank(jui_type_number, result);
        result->number.mantissa = minutes / size - (minutes % size < 0 ? 1 : 0);
    }
}
