#include "config_defaults.h"
#include "string.h"
#include <stdint.h>

void *os_memcpy(void *dst, const void *src, size_t n)
{
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    for (size_t i = 0; i < n; i++) {
        d[i] = s[i];
    }
    return dst;
}

void *os_memset(void *dst, int c, size_t n)
{
    uint8_t *d = (uint8_t *)dst;
    const uint8_t val = (uint8_t)c;
    for (size_t i = 0; i < n; i++) {
        d[i] = val;
    }
    return dst;
}

void *os_memmove(void *dst, const void *src, size_t n)
{
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    if (d < s) {
        while (n-- > 0) {
            *d++ = *s++;
        }
    } else if (d > s) {
        d += n;
        s += n;
        while (n-- > 0) {
            *--d = *--s;
        }
    }
    return dst;
}

int os_memcmp(const void *a, const void *b, size_t n)
{
    const uint8_t *pa = (const uint8_t *)a;
    const uint8_t *pb = (const uint8_t *)b;
    while (n-- > 0) {
        if (*pa != *pb) {
            return (int)*pa - (int)*pb;
        }
        pa++;
        pb++;
    }
    return 0;
}

size_t os_strlen(const char *s)
{
    const char *p = s;
    while (*p != '\0') {
        p++;
    }
    return (size_t)(p - s);
}

int os_strcmp(const char *a, const char *b)
{
    while (*a && (*a == *b)) {
        a++;
        b++;
    }
    return (int)(unsigned char)*a - (int)(unsigned char)*b;
}

int os_strncmp(const char *a, const char *b, size_t n)
{
    while (n > 0 && *a && (*a == *b)) {
        a++;
        b++;
        n--;
    }
    return n == 0 ? 0 : (int)(unsigned char)*a - (int)(unsigned char)*b;
}

char *os_strchr(const char *s, int c)
{
    const char target = (char)c;
    for (;; s++) {
        if (*s == target) {
            return (char *)s;
        }
        if (*s == '\0') {
            return NULL;
        }
    }
}

#if !TARGET_HOST
void *memcpy(void *dst, const void *src, size_t n) __attribute__((alias("os_memcpy")));
void *memset(void *dst, int c, size_t n) __attribute__((alias("os_memset")));
void *memmove(void *dst, const void *src, size_t n) __attribute__((alias("os_memmove")));
int   memcmp(const void *a, const void *b, size_t n) __attribute__((alias("os_memcmp")));
size_t strlen(const char *s) __attribute__((alias("os_strlen")));
int   strcmp(const char *a, const char *b) __attribute__((alias("os_strcmp")));
int   strncmp(const char *a, const char *b, size_t n) __attribute__((alias("os_strncmp")));
char *strchr(const char *s, int c) __attribute__((alias("os_strchr")));
#endif
