#ifndef STDLIB_H
#define STDLIB_H

#include <stddef.h>

long os_strtol(const char *str, char **endptr, int base);

#define strtol os_strtol

#endif /* STDLIB_H */
