/**
 * @file usr/include/stdio.h
 * @brief Formatted string output and standard I/O wrappers.
 */

#ifndef STDIO_H
#define STDIO_H

#include <stdarg.h>
#include <stddef.h>

/**
 * @brief Formats a string into a bounded buffer using a `va_list`.
 *
 * Supports `%c`, `%s` (`NULL` renders as `"(null)"`, decimal width with space padding),
 * `%d`, `%i`, `%u`, `%x`, `%X` (optional `'0'` pad and decimal width), `%p`, and `%%`.
 * Unrecognized specifiers are emitted literally as `'%'` followed by the character.
 * Always NUL-terminates `buf` when `buf != NULL` and `size > 0`.
 *
 * @param buf  Destination buffer, or `NULL` (with `size == 0`) to measure length only.
 * @param size Maximum bytes to write into `buf`, including the trailing NUL byte.
 * @param fmt  NUL-terminated format string.
 * @param args Variable argument list matching `fmt`.
 * @return Total number of characters that would have been written (excluding NUL)
 *         if `size` were unlimited; values `>= (int)size` indicate truncation.
 * @note When `ENABLE_PRINTF_64` is non-zero, `%l` and `%ll` length modifiers are
 *       supported for `%d`, `%i`, `%u`, `%x`, and `%X`. When `ENABLE_PRINTF_64 == 0`,
 *       32-bit `int` / `unsigned int` arguments are assumed and `'l'` is not parsed.
 */
int os_vsnprintf(char *buf, size_t size, const char *fmt, va_list args);

/**
 * @brief Formats a string into a bounded buffer.
 *
 * @param buf  Destination buffer, or `NULL` (with `size == 0`) to measure length only.
 * @param size Maximum bytes to write into `buf`, including the trailing NUL byte.
 * @param fmt  NUL-terminated format string.
 * @param ...  Format arguments matching `fmt`.
 * @return Total formatted length (excluding NUL) as returned by os_vsnprintf().
 * @note Gated for 64-bit `%l`/`%ll` modifiers by `ENABLE_PRINTF_64`.
 */
int os_snprintf(char *buf, size_t size, const char *fmt, ...);

/**
 * @brief Formats and writes a string to `STDOUT_FILENO`.
 *
 * Formats into a 256-byte internal stack buffer via os_vsnprintf() and writes
 * up to 255 bytes to `STDOUT_FILENO` using sys_write().
 *
 * @param fmt NUL-terminated format string.
 * @param ... Format arguments matching `fmt`.
 * @return Full formatted character count (excluding NUL) from os_vsnprintf(),
 *         even if written output was truncated at 255 bytes.
 * @note Gated for 64-bit `%l`/`%ll` modifiers by `ENABLE_PRINTF_64`.
 */
int os_printf(const char *fmt, ...);

/**
 * @brief Writes a string followed by a newline to `STDOUT_FILENO`.
 *
 * Equivalent to `os_printf("%s\n", s)`.
 *
 * @param s NUL-terminated string to output (or `NULL` to print `"(null)\n"`).
 * @return Total formatted character count including the trailing newline,
 *         subject to os_printf()'s 255-byte output cap.
 */
int os_puts(const char *s);

/** @brief Standard alias for os_vsnprintf(). */
#define vsnprintf os_vsnprintf
/** @brief Standard alias for os_snprintf(). */
#define snprintf  os_snprintf
/** @brief Standard alias for os_printf(). */
#define printf    os_printf
/** @brief Standard alias for os_puts(). */
#define puts      os_puts

#endif /* STDIO_H */
