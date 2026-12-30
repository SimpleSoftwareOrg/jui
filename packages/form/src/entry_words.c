#include "parts.h"

enum {
    digits_cap = 10, short_len = 3,
    off_today = 0, off_day = 2, off_more = 5, off_empty = 10, off_trouble = 25, off_needs = 32, off_tails = 41,
    off_previous = 55, off_next = 63, off_month_word = 67, off_week_word = 73,
    len_today = 5, len_day = 3, len_more = 5, len_empty = 15, len_trouble = 7, len_needs = 9,
    len_previous = 8, len_next = 4, len_month_word = 6, len_week_word = 5,
    nibble_shift = 4, nibble_mask = 15, byte_shift = 8, tail_len_bits = 0x352223, tail_len_mask = 7,
    wed_idx = 2, thu_idx = 3, sat_idx = 5,
    half_months = 6, half_leads = 3, leads_lo = 0x200010, leads_hi = 0x006543,
    tails_lo = 0x003211, tails_hi = 0x556540, lead_chars_lo = 0x796572, lead_chars_hi = 0x6f7475,
    words_len = 78
};

static const uint8_t entry_words[words_len] = "today moreNothing plannedtroubleneeds youuarchilstemberPreviousNext month week";

void form_entry_put_decimal(uint32_t value) {
    uint8_t digits[digits_cap];
    uint32_t used = 0;
    do {
        digits[used] = ('0' + value % form_decimal) & UINT8_MAX;
        used++;
        value /= form_decimal;
    } while (value > 0 && used < digits_cap);
    while (used > 0) {
        used--;
        (void)sdk_scratch_put(digits[used]);
    }
}

void form_entry_put_comma(void) {
    (void)sdk_scratch_put(',');
    (void)sdk_scratch_put(' ');
}

void form_entry_put_alert(bool is_error) {
    form_put_bytes(entry_words + (is_error ? off_trouble : off_needs), is_error ? len_trouble : len_needs);
}

void form_entry_put_today(void) {
    form_put_bytes(entry_words + off_today, len_today);
}

void form_entry_put_nothing(void) {
    form_put_bytes(entry_words + off_empty, len_empty);
}

void form_entry_put_more(uint32_t count) {
    form_entry_put_decimal(count);
    form_put_bytes(entry_words + off_more, len_more);
}

void form_entry_put_month_turn(bool previous, bool weekly) {
    form_put_bytes(entry_words + (previous ? off_previous : off_next), previous ? len_previous : len_next);
    form_put_bytes(entry_words + (weekly ? off_week_word : off_month_word), weekly ? len_week_word : len_month_word);
}

void form_entry_put_month(uint32_t month) {
    uint32_t shift = (month % half_months) * nibble_shift;
    uint32_t lead = ((month < half_months ? leads_lo : leads_hi) >> shift) & nibble_mask;
    uint32_t tail = ((month < half_months ? tails_lo : tails_hi) >> shift) & nibble_mask;
    form_put_month(month + 1);
    if (lead != 0) {
        uint32_t chars = lead <= half_leads ? lead_chars_lo : lead_chars_hi;
        uint32_t idx = lead <= half_leads ? lead - 1 : lead - 1 - half_leads;
        (void)sdk_scratch_put((chars >> (idx * byte_shift)) & UINT8_MAX);
    }
    if (tail != 0) {
        uint32_t off = off_tails + (tail - 1) * form_halves + (tail >= form_halves ? 1u : 0u);
        form_put_bytes(entry_words + off, (tail_len_bits >> ((tail - 1) * nibble_shift)) & tail_len_mask);
    }
    if (month <= 1) {
        (void)sdk_scratch_put('y');
    }
}

static void put_weekday_middle(uint32_t day) {
    if (day == 1) {
        (void)sdk_scratch_put('s');
    } else if (day == wed_idx) {
        (void)sdk_scratch_put('n');
        (void)sdk_scratch_put('e');
        (void)sdk_scratch_put('s');
    } else if (day == thu_idx) {
        (void)sdk_scratch_put('r');
        (void)sdk_scratch_put('s');
    } else if (day == sat_idx) {
        (void)sdk_scratch_put('u');
        (void)sdk_scratch_put('r');
    }
}

void form_entry_heading(uint32_t serial) {
    FormDate date = form_date_of(serial);
    uint32_t day = form_weekday(date);
    sdk_scratch_clear();
    form_put_weekday(day, short_len);
    put_weekday_middle(day);
    form_put_bytes(entry_words + off_day, len_day);
    (void)sdk_scratch_put(' ');
    form_entry_put_decimal(date.day);
    (void)sdk_scratch_put(' ');
    form_entry_put_month(date.month - 1);
}
