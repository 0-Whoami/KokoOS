/**
 * @file include/string.h
 * @brief Memory and NUL-terminated string manipulation routines.
 */

#ifndef OS_STRING_H
#define OS_STRING_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

void  *os_memcpy(void *dst, const void *src, size_t n);
void  *os_memset(void *dst, int c, size_t n);
void  *os_memmove(void *dst, const void *src, size_t n);
int    os_memcmp(const void *a, const void *b, size_t n);
size_t os_strlen(const char *s);
int    os_strcmp(const char *a, const char *b);
int    os_strncmp(const char *a, const char *b, size_t n);
char  *os_strchr(const char *s, int c);

#define memcpy  os_memcpy
#define memset  os_memset
#define memmove os_memmove
#define memcmp  os_memcmp
#define strlen  os_strlen
#define strcmp  os_strcmp
#define strncmp os_strncmp
#define strchr  os_strchr

#ifdef __cplusplus
}
#endif

#endif /* OS_STRING_H */
