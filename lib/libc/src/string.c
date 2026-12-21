/**
 * @file lib/libc/src/string.c
 * @brief Freestanding memory and string manipulation primitives for KokoOS.
 */

#include <kernel/config.h>
#include "string.h"
#include <stdint.h>

/** @brief Alias-safe machine-word type for aligned bulk memory operations. */
typedef uintptr_t __attribute__((__may_alias__)) word_t;

#if defined(__x86_64__) || defined(__aarch64__) || defined(__ARM_FEATURE_UNALIGNED)
/** @brief Alias-safe unaligned machine-word type for targets with hardware unaligned loads/stores. */
typedef uintptr_t __attribute__((__may_alias__, __aligned__(1))) uword_t;
#endif

void *os_memcpy(void *dst, const void *src, size_t n)
{
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;

#if defined(__x86_64__) || defined(__aarch64__) || defined(__ARM_FEATURE_UNALIGNED)
    if (n >= sizeof(uintptr_t)) {
        uword_t *dw = (uword_t *)(void *)d;
        const uword_t *sw = (const uword_t *)(const void *)s;
        while (n >= sizeof(uintptr_t)) {
            *dw++ = *sw++;
            n -= sizeof(uintptr_t);
        }
        d = (uint8_t *)dw;
        s = (const uint8_t *)sw;
    }
#else
    if (n >= sizeof(uintptr_t) &&
        (((uintptr_t)d ^ (uintptr_t)s) & (sizeof(uintptr_t) - 1u)) == 0u) {
        while (((uintptr_t)d & (sizeof(uintptr_t) - 1u)) != 0u) {
            *d++ = *s++;
            n--;
        }
        word_t *dw = (word_t *)(void *)d;
        const word_t *sw = (const word_t *)(const void *)s;
        while (n >= sizeof(uintptr_t)) {
            *dw++ = *sw++;
            n -= sizeof(uintptr_t);
        }
        d = (uint8_t *)dw;
        s = (const uint8_t *)sw;
    }
#endif
    for (size_t i = 0u; i < n; i++) {
        d[i] = s[i];
    }
    return dst;
}

void *os_memset(void *dst, int c, size_t n)
{
    uint8_t *d = (uint8_t *)dst;
    const uint8_t val = (uint8_t)c;

    if (n >= sizeof(uintptr_t)) {
        while (((uintptr_t)d & (sizeof(uintptr_t) - 1u)) != 0u) {
            *d++ = val;
            n--;
        }
        const uintptr_t pattern = ((uintptr_t)-1 / 0xFFu) * (uintptr_t)val;
        word_t *dw = (word_t *)(void *)d;
        while (n >= sizeof(uintptr_t)) {
            *dw++ = pattern;
            n -= sizeof(uintptr_t);
        }
        d = (uint8_t *)dw;
    }
    while (n-- > 0u) {
        *d++ = val;
    }
    return dst;
}

void *os_memmove(void *dst, const void *src, size_t n)
{
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    /* Copy forward via os_memcpy when d < s, or backward when d > s to handle overlap. */
    if (d < s) {
        return os_memcpy(dst, src, n);
    } else if (d > s) {
        d += n;
        s += n;
        if (n >= sizeof(uintptr_t) * 2u &&
            (((uintptr_t)d ^ (uintptr_t)s) & (sizeof(uintptr_t) - 1u)) == 0u) {
            while (((uintptr_t)d & (sizeof(uintptr_t) - 1u)) != 0u) {
                *--d = *--s;
                n--;
            }
            word_t *dw = (word_t *)(void *)d;
            const word_t *sw = (const word_t *)(const void *)s;
            while (n >= sizeof(uintptr_t)) {
                *--dw = *--sw;
                n -= sizeof(uintptr_t);
            }
            d = (uint8_t *)dw;
            s = (const uint8_t *)sw;
        }
        while (n-- > 0u) {
            *--d = *--s;
        }
    }
    return dst;
}

int os_memcmp(const void *a, const void *b, size_t n)
{
    const uint8_t *pa = (const uint8_t *)a;
    const uint8_t *pb = (const uint8_t *)b;

    if (n >= sizeof(uintptr_t) &&
        (((uintptr_t)pa ^ (uintptr_t)pb) & (sizeof(uintptr_t) - 1u)) == 0u) {
        while (((uintptr_t)pa & (sizeof(uintptr_t) - 1u)) != 0u) {
            if (*pa != *pb) {
                return (int)*pa - (int)*pb;
            }
            pa++;
            pb++;
            n--;
        }
        const word_t *wa = (const word_t *)(const void *)pa;
        const word_t *wb = (const word_t *)(const void *)pb;
        while (n >= sizeof(uintptr_t) && *wa == *wb) {
            wa++;
            wb++;
            n -= sizeof(uintptr_t);
        }
        pa = (const uint8_t *)wa;
        pb = (const uint8_t *)wb;
    }
    while (n-- > 0u) {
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
    /* Compare as unsigned char per C standard string ordering rules. */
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
        /* Check target before NUL so searching for '\0' returns the terminator. */
        if (*s == target) {
            return (char *)s;
        }
        if (*s == '\0') {
            return NULL;
        }
    }
}

#if !TARGET_HOST
#undef memcpy
#undef memset
#undef memmove
#undef memcmp
#undef strlen
#undef strcmp
#undef strncmp
#undef strchr

/**
 * @brief Standard symbol alias for os_memcpy() (satisfies compiler-emitted calls).
 * @param dst Destination memory buffer.
 * @param src Source memory buffer.
 * @param n   Number of bytes to copy.
 * @return @p dst.
 */
void *memcpy(void *dst, const void *src, size_t n) __attribute__((alias("os_memcpy")));

/**
 * @brief Standard symbol alias for os_memset() (satisfies compiler-emitted calls).
 * @param dst Destination memory buffer.
 * @param c   Byte value (converted to `unsigned char`) to fill.
 * @param n   Number of bytes to set.
 * @return @p dst.
 */
void *memset(void *dst, int c, size_t n) __attribute__((alias("os_memset")));

/**
 * @brief Standard symbol alias for os_memmove() (satisfies compiler-emitted calls).
 * @param dst Destination memory buffer.
 * @param src Source memory buffer.
 * @param n   Number of bytes to move.
 * @return @p dst.
 */
void *memmove(void *dst, const void *src, size_t n) __attribute__((alias("os_memmove")));

/**
 * @brief Standard symbol alias for os_memcmp() (satisfies compiler-emitted calls).
 * @param a First memory buffer.
 * @param b Second memory buffer.
 * @param n Number of bytes to compare.
 * @return Difference between first mismatched bytes, or 0 if equal.
 */
int   memcmp(const void *a, const void *b, size_t n) __attribute__((alias("os_memcmp")));

/**
 * @brief Standard symbol alias for os_strlen().
 * @param s NUL-terminated string.
 * @return Length of @p s in bytes excluding the NUL terminator.
 */
size_t strlen(const char *s) __attribute__((alias("os_strlen")));

/**
 * @brief Standard symbol alias for os_strcmp().
 * @param a First NUL-terminated string.
 * @param b Second NUL-terminated string.
 * @return Negative, zero, or positive ordering difference.
 */
int   strcmp(const char *a, const char *b) __attribute__((alias("os_strcmp")));

/**
 * @brief Standard symbol alias for os_strncmp().
 * @param a First string.
 * @param b Second string.
 * @param n Maximum number of characters to compare.
 * @return Negative, zero, or positive ordering difference within @p n bytes.
 */
int   strncmp(const char *a, const char *b, size_t n) __attribute__((alias("os_strncmp")));

/**
 * @brief Standard symbol alias for os_strchr().
 * @param s NUL-terminated string to search.
 * @param c Character (converted to `char`) to locate.
 * @return Pointer to first match in @p s, or `NULL` if not found.
 */
char *strchr(const char *s, int c) __attribute__((alias("os_strchr")));

#if defined(__arm__)
void __aeabi_memcpy(void *dst, const void *src, size_t n);
void __aeabi_memcpy4(void *dst, const void *src, size_t n);
void __aeabi_memcpy8(void *dst, const void *src, size_t n);
void __aeabi_memmove(void *dst, const void *src, size_t n);
void __aeabi_memmove4(void *dst, const void *src, size_t n);
void __aeabi_memmove8(void *dst, const void *src, size_t n);
void __aeabi_memset(void *dst, size_t n, int c);
void __aeabi_memset4(void *dst, size_t n, int c);
void __aeabi_memset8(void *dst, size_t n, int c);
void __aeabi_memclr(void *dst, size_t n);
void __aeabi_memclr4(void *dst, size_t n);
void __aeabi_memclr8(void *dst, size_t n);

/**
 * @brief ARM EABI helper copying @p n bytes from @p src to @p dst.
 * @param dst Destination memory buffer.
 * @param src Source memory buffer.
 * @param n   Number of bytes to copy.
 */
void __aeabi_memcpy(void *dst, const void *src, size_t n)
{
    (void)os_memcpy(dst, src, n);
}

/** @brief ARM EABI 4-byte-aligned memcpy helper. */
void __aeabi_memcpy4(void *dst, const void *src, size_t n)
{
    (void)os_memcpy(dst, src, n);
}

/** @brief ARM EABI 8-byte-aligned memcpy helper. */
void __aeabi_memcpy8(void *dst, const void *src, size_t n)
{
    (void)os_memcpy(dst, src, n);
}

/**
 * @brief ARM EABI helper moving @p n bytes with overlap safety.
 * @param dst Destination memory buffer.
 * @param src Source memory buffer.
 * @param n   Number of bytes to move.
 */
void __aeabi_memmove(void *dst, const void *src, size_t n)
{
    (void)os_memmove(dst, src, n);
}

/** @brief ARM EABI 4-byte-aligned memmove helper. */
void __aeabi_memmove4(void *dst, const void *src, size_t n)
{
    (void)os_memmove(dst, src, n);
}

/** @brief ARM EABI 8-byte-aligned memmove helper. */
void __aeabi_memmove8(void *dst, const void *src, size_t n)
{
    (void)os_memmove(dst, src, n);
}

/**
 * @brief ARM EABI helper filling @p n bytes at @p dst with `(unsigned char)c`.
 * @param dst Destination memory buffer.
 * @param n   Number of bytes to set (note: swapped vs `memset`).
 * @param c   Fill byte value.
 */
void __aeabi_memset(void *dst, size_t n, int c)
{
    (void)os_memset(dst, c, n);
}

/** @brief ARM EABI 4-byte-aligned memset helper. */
void __aeabi_memset4(void *dst, size_t n, int c)
{
    (void)os_memset(dst, c, n);
}

/** @brief ARM EABI 8-byte-aligned memset helper. */
void __aeabi_memset8(void *dst, size_t n, int c)
{
    (void)os_memset(dst, c, n);
}

/**
 * @brief ARM EABI helper zero-filling @p n bytes at @p dst.
 * @param dst Destination memory buffer.
 * @param n   Number of bytes to clear.
 */
void __aeabi_memclr(void *dst, size_t n)
{
    (void)os_memset(dst, 0, n);
}

/** @brief ARM EABI 4-byte-aligned memclr helper. */
void __aeabi_memclr4(void *dst, size_t n)
{
    (void)os_memset(dst, 0, n);
}

/** @brief ARM EABI 8-byte-aligned memclr helper. */
void __aeabi_memclr8(void *dst, size_t n)
{
    (void)os_memset(dst, 0, n);
}
#endif
#endif
