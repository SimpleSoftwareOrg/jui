#define _POSIX_C_SOURCE 199309L
#include <stdio.h>
#include <sys/resource.h>
#include <time.h>

typedef struct font_pattern font_pattern;
typedef struct font_config font_config;

font_config *FcInitLoadConfigAndFonts(void);
font_pattern *FcNameParse(const unsigned char *name);
int FcConfigSubstitute(font_config *config, font_pattern *pattern, int kind);
void FcDefaultSubstitute(font_pattern *pattern);
font_pattern *FcFontMatch(font_config *config, font_pattern *pattern, int *result);
int FcPatternGetString(const font_pattern *pattern, const char *object, int index, unsigned char **value);
void FcPatternDestroy(font_pattern *pattern);
int FcGetVersion(void);

enum { match_pattern_kind = 0, match_repeats = 200 };

static double seconds_now(void)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (double)now.tv_sec + (double)now.tv_nsec * 1e-9;
}

static long resident_kib(void)
{
    struct rusage usage;
    getrusage(RUSAGE_SELF, &usage);
    return usage.ru_maxrss;
}

static font_pattern *match_name(font_config *config, const char *name)
{
    int result = 0;
    font_pattern *pattern = FcNameParse((const unsigned char *)name), *matched;
    FcConfigSubstitute(config, pattern, match_pattern_kind);
    FcDefaultSubstitute(pattern);
    matched = FcFontMatch(config, pattern, &result);
    FcPatternDestroy(pattern);
    return matched;
}

int main(int argument_count, char **arguments)
{
    long before = resident_kib();
    double start = seconds_now(), init_seconds, match_seconds;
    font_config *config = FcInitLoadConfigAndFonts();
    font_pattern *matched;
    unsigned char *family = NULL;
    int repeat;
    init_seconds = seconds_now() - start;
    start = seconds_now();
    for (repeat = 0; repeat < match_repeats; repeat += 1) {
        FcPatternDestroy(match_name(config, argument_count > 1 ? arguments[1] : "sans-serif"));
    }
    match_seconds = (seconds_now() - start) / match_repeats;
    matched = match_name(config, argument_count > 1 ? arguments[1] : "sans-serif");
    FcPatternGetString(matched, "family", 0, &family);
    printf("{\"kind\": \"fontconfig_time\", \"version\": %d, \"init_ms\": %.2f, \"match_us\": %.1f, "
           "\"max_rss_growth_kib\": %ld, \"family\": \"%s\"}\n", FcGetVersion(), init_seconds * 1e3,
           match_seconds * 1e6, resident_kib() - before, family ? (const char *)family : "");
    FcPatternDestroy(matched);
    return 0;
}
