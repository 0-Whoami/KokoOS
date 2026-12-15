/**
 * @file include/stdio.h
 * @brief Minimal formatted string output and standard I/O interface.
 */

#ifndef OS_STDIO_H
#define OS_STDIO_H

#include <stdarg.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#if defined(__GNUC__) || defined(__clang__)
#define OS_PRINTF_ATTR(fmt_idx, arg_idx) __attribute__((format(printf, fmt_idx, arg_idx)))
#else
#define OS_PRINTF_ATTR(fmt_idx, arg_idx)
#endif

int os_vsnprintf(char *buf, size_t size, const char *fmt, va_list args);
int os_snprintf(char *buf, size_t size, const char *fmt, ...) OS_PRINTF_ATTR(3, 4);
int os_printf(const char *fmt, ...) OS_PRINTF_ATTR(1, 2);
int os_puts(const char *s);

#define vsnprintf os_vsnprintf
#define snprintf  os_snprintf
#define printf    os_printf
#define puts      os_puts

#ifdef __cplusplus
}
#endif

#endif /* OS_STDIO_H */
