#include "ctest/ctest.h"
#include "packages/form/money.h"

#include <string.h>

static bool other(const char *text, const char *code) {
    return form_money_other_currency((const uint8_t *)text, (uint32_t)strlen(text), (const uint8_t *)code);
}

static void other_currency_is_caught_in_eur_usd_and_gbp(ctest_t *test) {
    const struct { const char *text, *code; bool wanted; } cases[] = {
        {"$ 5,00", "EUR", true}, {"£5", "EUR", true}, {"5,00 лв.", "EUR", true},
        {"USD 5", "EUR", true}, {"5 bgn", "EUR", true}, {"5 USD", "EUR", true},
        {"5usd", "EUR", true}, {"5 GBP", "EUR", true}, {"5 gbp", "EUR", true},
        {"5 Usd", "EUR", true}, {"12,50 € / 24,45 лв.", "EUR", true}, {"", "EUR", false},
        {"€ 5,00", "EUR", false}, {"6,00 EUR", "EUR", false}, {"6,00 eur", "EUR", false},
        {"7 euro", "EUR", false}, {"8,50 (с ДДС)", "EUR", false}, {"CHF 8", "EUR", false},
        {"9 €", "USD", true}, {"US$ 9", "USD", false}, {"9 £", "USD", true},
        {"9 лв.", "USD", true}, {"9 eur", "USD", true}, {"7 euro", "USD", false},
        {"5 €", "GBP", true}, {"$ 5", "GBP", true}, {"5 лв.", "GBP", true},
        {"5 usd", "GBP", true}, {"£ 5", "GBP", false}, {"5 GBP", "GBP", false},
        {"9 €", "CHF", false}, {"$ 5", "CHF", false}, {"€ 5,00", "BGN", false},
        {"$ 5,00", "BGN", false}, {"£ 5", "SEK", false}, {"5 euro", "USD", false},
        {"5 EUR", "USD", true}, {"5 USD", "GBP", true}, {"5 BGN", "USD", true},
        {"5 zeur", "USD", false}, {"5 bgn.", "EUR", true}, {"5 EURs", "USD", false},
    };
    for (uint32_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        CHECK_EQ_U64(test, other(cases[i].text, cases[i].code) ? 1 : 0, cases[i].wanted ? 1 : 0);
    }
}

CTEST_SUITE("money_currency",
            { "other_currency_is_caught_in_eur_usd_and_gbp", other_currency_is_caught_in_eur_usd_and_gbp })
