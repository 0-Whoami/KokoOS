LIBS_VALID := libc

LIB_SRCS_libc := lib/libc/src/stdio.c lib/libc/src/stdlib.c lib/libc/src/string.c
LIBC_INC_DIR  := lib/libc/include

LIBC_REQUIRES := kernel os
LIBC_KEYS     := ENABLE_LIBC ENABLE_PRINTF_64 ENABLE_PRINTF_HEX ENABLE_PRINTF_WIDTH PRINTF_BUF_SIZE
