#pragma once
#ifdef __cplusplus
extern "C" {
#endif
struct lconv { char *decimal_point; };
char *setlocale(int, const char *); struct lconv *localeconv(void);
#define LC_ALL 6
#define LC_NUMERIC 4
#ifdef __cplusplus
}
#endif
