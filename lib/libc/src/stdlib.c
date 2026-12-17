/**
 * @file lib/libc/src/stdlib.c
 * @brief Minimal standard library conversion routines for KokoOS.
 */

#include "stdlib.h"

long os_strtol(const char *str, char **endptr, int base)
{
    const char *p = str;
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') {
        p++;
    }

    int neg = 0;
    if (*p == '-') {
        neg = 1;
        p++;
    } else if (*p == '+') {
        p++;
    }

    /* Auto-detect base 16 (`0x`/`0X`), base 8 (leading `'0'`), or base 10. */
    if ((base == 0 || base == 16) && p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) {
        base = 16;
        p += 2;
    } else if (base == 0) {
        base = (p[0] == '0') ? 8 : 10;
    }

    unsigned long val = 0;
    while (*p != '\0') {
        unsigned char c = (unsigned char)*p;
        int digit;
        /* Fold ASCII hex letters to lowercase via bit 5 before digit range check. */
        if (c >= '0' && c <= '9') {
            digit = c - '0';
        } else if ((c | 0x20u) >= 'a' && (c | 0x20u) <= 'f') {
            digit = (int)(c | 0x20u) - 'a' + 10;
        } else {
            break;
        }
        if (digit >= base) {
            break;
        }
        val = val * (unsigned long)base + (unsigned long)digit;
        p++;
    }

    if (endptr) {
        *endptr = (char *)p;
    }
    /* Minimal implementation: does not clamp on signed overflow. */
    return neg ? -(long)val : (long)val;
}
