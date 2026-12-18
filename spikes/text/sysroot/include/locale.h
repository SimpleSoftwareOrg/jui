#pragma once
#ifdef __cplusplus
extern "C" {
#endif
struct lconv { char *decimal_point; };
#define LC_ALL 6
#define LC_CTYPE 0
#define LC_NUMERIC 1
char *setlocale(int category, const char *locale);
struct lconv *localeconv(void);
#ifdef __cplusplus
}
#endif
