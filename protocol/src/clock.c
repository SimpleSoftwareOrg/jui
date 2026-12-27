#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

enum {
    millis_per_second = 1000,
    seconds_per_minute = 60,
    minutes_per_hour = 60,
    hours_per_day = 24,
    days_shift = 719468,
    days_per_era = 146097,
    years_per_era = 400,
    days_per_year = 365,
    leap_cycle = 4,
    century_cycle = 100,
    four_year_days = 1460,
    century_days = 36524,
    era_last_day = 146096,
    month_numerator = 5,
    month_bias = 2,
    month_days = 153,
    march_shift = 3,
    january_shift = 9,
    year_months = 10,
    february = 2,
    year_width = 4,
    pair_width = 2,
    millis_width = 3
};

typedef struct {
    uint64_t year;
    uint64_t month;
    uint64_t day;
} Civil;

static Civil civil_from_days(uint64_t days) {
    uint64_t shifted = days + days_shift;
    uint64_t era = shifted / days_per_era;
    uint64_t of_era = shifted - era * days_per_era;
    uint64_t year_of_era = (of_era - of_era / four_year_days + of_era / century_days - of_era / era_last_day) / days_per_year;
    uint64_t of_year = of_era - (days_per_year * year_of_era + year_of_era / leap_cycle - year_of_era / century_cycle);
    uint64_t shifted_month = (month_numerator * of_year + month_bias) / month_days;
    Civil civil;
    civil.day = of_year - (month_days * shifted_month + month_bias) / month_numerator + 1;
    civil.month = shifted_month < year_months ? shifted_month + march_shift : shifted_month - january_shift;
    civil.year = year_of_era + era * years_per_era + (civil.month <= february ? 1 : 0);
    return civil;
}

static void write_part(ProtocolWriter *writer, uint64_t value, uint32_t width, const char *separator) {
    writer_unsigned(writer, value, width);
    writer_text(writer, separator);
}

__attribute__((minsize)) void writer_timestamp(ProtocolWriter *writer, uint64_t milliseconds) {
    uint64_t seconds = milliseconds / millis_per_second;
    uint64_t minutes = seconds / seconds_per_minute;
    uint64_t hours = minutes / minutes_per_hour;
    Civil civil = civil_from_days(hours / hours_per_day);
    write_part(writer, civil.year, year_width, "-");
    write_part(writer, civil.month, pair_width, "-");
    write_part(writer, civil.day, pair_width, "T");
    write_part(writer, hours % hours_per_day, pair_width, ":");
    write_part(writer, minutes % minutes_per_hour, pair_width, ":");
    write_part(writer, seconds % seconds_per_minute, pair_width, ".");
    write_part(writer, milliseconds % millis_per_second, millis_width, "Z");
}
