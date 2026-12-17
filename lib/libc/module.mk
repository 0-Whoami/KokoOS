LIBS_VALID := libc

LIB_SRCS_libc := lib/libc/stdio.c lib/libc/stdlib.c lib/libc/string.c

LIBC_REQUIRES :=
LIBC_KEYS     := ENABLE_LIBC ENABLE_PRINTF_64 PRINTF_BUF_SIZE
