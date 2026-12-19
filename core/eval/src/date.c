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
    weekday_epoch = 3,
    noon = 12,
    february = 2,
    leap_day = 29,
    fraction_cap = 32,
    digit_buffer = 12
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

typedef struct {
    JuiBytes text;
    uint32_t spot;
    bool fine;
} Scan;

typedef enum {
    token_year,
    token_short_year,
    token_month_name,
    token_month_short,
    token_month_pair,
    token_month,
    token_day_name,
    token_day_short,
    token_day_pair,
    token_day,
    token_hour_pair,
    token_hour,
    token_clock_pair,
    token_clock,
    token_minute_pair,
    token_second_pair,
    token_meridiem,
    token_percent,
    token_count
} Token;

static const char *const tokens[] = {"yyyy", "yy", "MMMM", "MMM", "MM", "M", "EEEE", "E", "dd", "d", "HH", "H", "hh", "h", "mm", "ss",
                                     "a", "%"};
static const char *const month_names[] = {"January", "February", "March",     "April",   "May",      "June",
                                          "July",    "August",   "September", "October", "November", "December"};
static const char *const month_shorts[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
static const char *const day_names[] = {"Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"};
static const char *const day_shorts[] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
static const uint8_t digit_glyphs[] = "0123456789";
static const int32_t month_days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
static const int32_t leap_cycle = 4;
static const int32_t century = 100;
static const int32_t era_years = 400;
static const int32_t era_days = 146097;
static const int32_t epoch_shift = 719468;
static const int32_t month_span = 153;
static const int32_t month_round = 2;
static const int32_t month_base = 5;
static const int32_t march_shift = 3;
static const int32_t year_days = 365;
static const int32_t era_tail = 1460;
static const int32_t era_middle = 36524;

static bool digit_at(const Scan *scan) {
    return scan->spot < scan->text.length && scan->text.bytes[scan->spot] >= '0' && scan->text.bytes[scan->spot] <= '9';
}

static int32_t number_of(Scan *scan, uint32_t digits) {
    int32_t value = 0;
    for (uint32_t i = 0; i < digits; i++) {
        scan->fine = scan->fine && digit_at(scan);
        value = scan->fine ? value * decimal_base + (scan->text.bytes[scan->spot] - '0') : value;
        scan->spot += scan->fine ? 1 : 0;
    }
    return value;
}

static bool take(Scan *scan, uint8_t byte) {
    bool found = scan->fine && scan->spot < scan->text.length && scan->text.bytes[scan->spot] == byte;
    scan->spot += found ? 1 : 0;
    return found;
}

static bool leap(int32_t year) {
    return year % leap_cycle == 0 && (year % century != 0 || year % era_years == 0);
}

static int32_t days_in(int32_t year, int32_t month) {
    return month == february && leap(year) ? leap_day : month_days[month - 1];
}

static void read_fraction(Scan *scan, Moment *moment) {
    if (!take(scan, '.') && !take(scan, ',')) {
        return;
    }
    scan->fine = scan->fine && digit_at(scan);
    uint32_t kept = 0;
    for (uint32_t i = 0; i < fraction_cap && digit_at(scan); i++) {
        int32_t digit = scan->text.bytes[scan->spot] - '0';
        moment->millis = i < millis_digits ? moment->millis * decimal_base + digit : moment->millis;
        kept += i < millis_digits ? 1 : 0;
        scan->spot++;
    }
    for (uint32_t i = kept; i < millis_digits; i++) {
        moment->millis *= decimal_base;
    }
}

static void read_zone(Scan *scan, Moment *moment) {
    if (take(scan, 'Z')) {
        return;
    }
    bool negative = take(scan, '-');
    if (!negative && !take(scan, '+')) {
        return;
    }
    int32_t hours = number_of(scan, pair_digits);
    bool colon = take(scan, ':');
    int32_t minutes = digit_at(scan) || colon ? number_of(scan, pair_digits) : 0;
    int32_t total = hours * minute_count + minutes;
    moment->offset = negative ? -total : total;
    scan->fine = scan->fine && hours < hour_count && minutes < minute_count;
}

static void read_time(Scan *scan, Moment *moment) {
    if (!take(scan, 'T') && !take(scan, ' ')) {
        return;
    }
    moment->hour = number_of(scan, pair_digits);
    if (take(scan, ':')) {
        moment->minute = number_of(scan, pair_digits);
        moment->second = take(scan, ':') ? number_of(scan, pair_digits) : 0;
        read_fraction(scan, moment);
    }
    read_zone(scan, moment);
    scan->fine = scan->fine && moment->hour < hour_count && moment->minute < minute_count && moment->second < minute_count;
}

static bool parse_moment(JuiBytes text, Moment *moment) {
    Scan scan = {text, 0, true};
    Moment blank = {0, 0, 0, 0, 0, 0, 0, 0};
    *moment = blank;
    moment->year = number_of(&scan, year_digits);
    scan.fine = take(&scan, '-');
    moment->month = number_of(&scan, pair_digits);
    scan.fine = take(&scan, '-');
    moment->day = number_of(&scan, pair_digits);
    bool dated = scan.fine && moment->year > 0 && moment->month >= 1 && moment->month <= month_count;
    scan.fine = dated && moment->day >= 1 && moment->day <= days_in(moment->year, moment->month);
    read_time(&scan, moment);
    return scan.fine && scan.spot == text.length;
}

static int32_t days_from_civil(int32_t year, int32_t month, int32_t day) {
    int32_t shifted = month <= month_round ? year - 1 : year;
    int32_t era = shifted / era_years;
    int32_t year_of_era = shifted - era * era_years;
    int32_t month_index = month > month_round ? month - march_shift : month + month_count - march_shift;
    int32_t day_of_year = (month_span * month_index + month_round) / month_base + day - 1;
    int32_t day_of_era = year_of_era * year_days + year_of_era / leap_cycle - year_of_era / century + day_of_year;
    return era * era_days + day_of_era - epoch_shift;
}

static void civil_from_days(int32_t days, Moment *moment) {
    int32_t shifted = days + epoch_shift;
    int32_t era = shifted / era_days;
    int32_t day_of_era = shifted - era * era_days;
    int32_t year_of_era = (day_of_era - day_of_era / era_tail + day_of_era / era_middle - day_of_era / (era_days - 1)) / year_days;
    int32_t day_of_year = day_of_era - (year_days * year_of_era + year_of_era / leap_cycle - year_of_era / century);
    int32_t month_index = (month_base * day_of_year + month_round) / month_span;
    moment->day = day_of_year - (month_span * month_index + month_round) / month_base + 1;
    moment->month = month_index < month_count - month_round ? month_index + march_shift : month_index + march_shift - month_count;
    moment->year = year_of_era + era * era_years + (moment->month <= month_round ? 1 : 0);
}

static void to_utc(Moment *moment) {
    int32_t days = days_from_civil(moment->year, moment->month, moment->day);
    int32_t minutes = moment->hour * minute_count + moment->minute - moment->offset;
    int32_t carry = minutes < 0 ? -1 : (minutes >= minutes_per_day ? 1 : 0);
    minutes -= carry * minutes_per_day;
    civil_from_days(days + carry, moment);
    moment->hour = minutes / minute_count;
    moment->minute = minutes % minute_count;
    moment->offset = 0;
}

static bool put_number(JuiExpr *expr, int32_t value, uint32_t width) {
    int32_t rest = value < 0 ? -value : value;
    uint32_t count = 1;
    for (int32_t left = rest / decimal_base; left > 0 && count < digit_buffer; left /= decimal_base) {
        count++;
    }
    count = count < width ? width : count;
    if (count > jui_expr_scratch_bytes - expr->scratch_used) {
        return false;
    }
    for (uint32_t i = 0; i < count; i++) {
        expr->scratch[expr->scratch_used + count - 1 - i] = digit_glyphs[rest % decimal_base];
        rest /= decimal_base;
    }
    expr->scratch_used += count;
    return true;
}

static bool put_iso(JuiExpr *expr, Moment moment) {
    static const char *const marks[] = {"-", "-", "T", ":", ":", ".", "Z"};
    static const uint32_t widths[] = {year_digits, pair_digits, pair_digits, pair_digits, pair_digits, pair_digits, millis_digits};
    to_utc(&moment);
    const int32_t fields[] = {moment.year, moment.month, moment.day, moment.hour, moment.minute, moment.second, moment.millis};
    bool fine = true;
    for (uint32_t i = 0; fine && i < sizeof fields / sizeof fields[0]; i++) {
        fine = put_number(expr, fields[i], widths[i]) && eval_put_text(expr, marks[i]);
    }
    return fine;
}

static int32_t weekday(const Moment *moment) {
    int32_t days = days_from_civil(moment->year, moment->month, moment->day) + weekday_epoch;
    int32_t rest = days % week_days;
    return rest < 0 ? rest + week_days : rest;
}

static bool put_short_year(JuiExpr *expr, int32_t year) {
    return year >= century ? put_number(expr, year % century, pair_digits) : put_number(expr, year, 1);
}

static bool put_day(JuiExpr *expr, Token token, const Moment *moment) {
    switch (token) {
    case token_day_name: return eval_put_text(expr, day_names[weekday(moment)]);
    case token_day_short: return eval_put_text(expr, day_shorts[weekday(moment)]);
    case token_day_pair: return put_number(expr, moment->day, pair_digits);
    default: return put_number(expr, moment->day, 1);
    }
}

static bool put_calendar(JuiExpr *expr, Token token, const Moment *moment) {
    switch (token) {
    case token_year: return put_number(expr, moment->year, 1);
    case token_short_year: return put_short_year(expr, moment->year);
    case token_month_name: return eval_put_text(expr, month_names[moment->month - 1]);
    case token_month_short: return eval_put_text(expr, month_shorts[moment->month - 1]);
    case token_month_pair: return put_number(expr, moment->month, pair_digits);
    case token_month: return put_number(expr, moment->month, 1);
    default: return put_day(expr, token, moment);
    }
}

static bool put_clock(JuiExpr *expr, Token token, const Moment *moment) {
    int32_t twelve = moment->hour % noon == 0 ? noon : moment->hour % noon;
    switch (token) {
    case token_hour_pair: return put_number(expr, moment->hour, pair_digits);
    case token_hour: return put_number(expr, moment->hour, 1);
    case token_clock_pair: return put_number(expr, twelve, pair_digits);
    case token_clock: return put_number(expr, twelve, 1);
    case token_minute_pair: return put_number(expr, moment->minute, pair_digits);
    case token_second_pair: return put_number(expr, moment->second, pair_digits);
    case token_meridiem: return eval_put_text(expr, moment->hour < noon ? "AM" : "PM");
    default: return eval_put_text(expr, "%");
    }
}

static uint32_t token_at(JuiBytes format, uint32_t spot, uint32_t *length) {
    for (uint32_t i = 0; i < token_count; i++) {
        uint32_t size = 0;
        while (tokens[i][size] != 0 && spot + size < format.length && format.bytes[spot + size] == (uint8_t)tokens[i][size]) {
            size++;
        }
        if (tokens[i][size] == 0) {
            *length = size;
            return i;
        }
    }
    *length = 1;
    return token_count;
}

static bool put_pattern(JuiExpr *expr, JuiBytes format, const Moment *moment) {
    bool fine = true;
    uint32_t length = 1;
    for (uint32_t spot = 0; fine && spot < format.length; spot += length) {
        uint32_t token = token_at(format, spot, &length);
        if (token == token_count) {
            fine = eval_put(expr, format.bytes + spot, 1);
        } else {
            fine = token <= token_day ? put_calendar(expr, token, moment) : put_clock(expr, token, moment);
        }
    }
    return fine;
}

JuiExprStatus eval_format_date_call(const EvalCall *call, JuiValue *result) {
    JuiValue value = eval_argument(call, "value");
    JuiValue format = eval_argument(call, "format");
    JuiBytes pattern = {(const uint8_t *)"yyyy-MM-dd", sizeof "yyyy-MM-dd" - 1};
    Moment moment;
    uint32_t start = call->expr->scratch_used;
    *result = eval_string("");
    if (value.type != jui_type_string || !parse_moment(value.text, &moment)) {
        return jui_expr_ok;
    }
    if (!eval_missing(format) && !eval_text(call, format, &pattern)) {
        return jui_expr_full;
    }
    bool fine = eval_same(pattern, "ISO") ? put_iso(call->expr, moment) : put_pattern(call->expr, pattern, &moment);
    *result = eval_since(call->expr, start);
    return fine ? jui_expr_ok : jui_expr_full;
}
