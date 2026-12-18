#pragma once
#ifdef __cplusplus
extern "C" {
#endif
typedef long jmp_buf[32];
int setjmp(jmp_buf environment) __attribute__((returns_twice));
void longjmp(jmp_buf environment, int value) __attribute__((noreturn));
#ifdef __cplusplus
}
#endif
