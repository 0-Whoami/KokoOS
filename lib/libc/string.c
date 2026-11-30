#include "string.h"
#include "accel.h"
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
    uint8_t val = (uint8_t)c;
    for (size_t i = 0; i < n; i++) {
        d[i] = val;
    }
    return dst;
}

void *os_memmove(void *dst, const void *src, size_t n)
{
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    if (d == s || n == 0) {
        return dst;
    }
    if (d < s) {
        for (size_t i = 0; i < n; i++) {
            d[i] = s[i];
        }
    } else {
        for (size_t i = n; i > 0; i--) {
            d[i - 1] = s[i - 1];
        }
    }
    return dst;
}

int os_memcmp(const void *a, const void *b, size_t n)
{
    const uint8_t *pa = (const uint8_t *)a;
    const uint8_t *pb = (const uint8_t *)b;
    for (size_t i = 0; i < n; i++) {
        if (pa[i] != pb[i]) {
            return (int)pa[i] - (int)pb[i];
        }
    }
    return 0;
}

size_t os_strlen(const char *s)
{
    size_t len = 0;
    while (s[len] != '\0') {
        len++;
    }
    return len;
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
    for (size_t i = 0; i < n; i++) {
        unsigned char ca = (unsigned char)a[i];
        unsigned char cb = (unsigned char)b[i];
        if (ca != cb || ca == '\0') {
            return (int)ca - (int)cb;
        }
    }
    return 0;
}

char *os_strchr(const char *s, int c)
{
    char target = (char)c;
    while (*s != '\0') {
        if (*s == target) {
            return (char *)s;
        }
        s++;
    }
    return target == '\0' ? (char *)s : NULL;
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
