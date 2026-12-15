/**
 * @file include/stdlib.h
 * @brief Minimal freestanding standard library conversion routines.
 */

#ifndef OS_STDLIB_H
#define OS_STDLIB_H

#ifdef __cplusplus
extern "C" {
#endif

long os_strtol(const char *str, char **endptr, int base);

static inline int os_atoi(const char *str)
{
    return (int)os_strtol(str, (char **)0, 10);
}

#define strtol os_strtol
#define atoi   os_atoi

#ifdef __cplusplus
}
#endif

#endif /* OS_STDLIB_H */
