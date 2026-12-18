#pragma once
#ifdef __cplusplus
extern "C" {
#endif
extern const char jui_sample_text[];
extern const int jui_sample_length;
int jui_utf8_decode(const char *text, int length, int offset, unsigned *codepoint);
#ifdef __cplusplus
}
#endif
