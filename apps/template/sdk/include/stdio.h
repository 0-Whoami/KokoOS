#ifndef STDIO_H
#define STDIO_H

#include <stdarg.h>
#include <stddef.h>

int os_vsnprintf(char *buf, size_t size, const char *fmt, va_list args);
int os_snprintf(char *buf, size_t size, const char *fmt, ...);
int os_printf(const char *fmt, ...);
int os_puts(const char *s);

#define vsnprintf os_vsnprintf
#define snprintf  os_snprintf
#define printf    os_printf
#define puts      os_puts

#endif /* STDIO_H */
