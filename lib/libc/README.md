# Minimal Freestanding C Library (`lib/libc/`)

Compact freestanding C primitives (`stdio`, `stdlib`, `string`) compiled into `liblibc.a` (with `string.c` compiled `-fno-lto` and linked after `libkernel.a`) when `LIBS` includes `libc`.

On ARM (`CPU_ARCH != host`), `lib/libc/include` is supplied via `-isystem` and `lib/libc/src/string.c` exports standard `memcpy`, `memset`, `memmove`, `memcmp`, `strlen`, `strcmp`, `strncmp`, `strchr` symbol aliases plus `#if defined(__arm__)` `__aeabi_memcpy{,4,8}`, `__aeabi_memmove{,4,8}`, `__aeabi_memset{,4,8}`, and `__aeabi_memclr{,4,8}` runtime helpers so compiler-emitted freestanding calls resolve without Newlib (under both GCC and Clang/LLD). On `host`, KokoOS `os_*` functions coexist safely alongside host glibc.

## Files

- `lib/libc/module.mk` — Component manifest (`LIBS_VALID := libc`, exports `LIBC_KEYS`).
- `lib/libc/include/stdio.h`, `lib/libc/src/stdio.c` — `os_vsnprintf()`, `os_snprintf()`, `os_printf()`, streaming `os_puts()` (zero stack line buffer; batched literal `out_span()`, optional weak `io_write` when `ENABLE_DEVFS=0`).
- `lib/libc/include/stdlib.h`, `lib/libc/src/stdlib.c` — `os_atoi()`, `os_strtol()`, `os_abs()` (no dynamic heap allocator).
- `lib/libc/include/string.h`, `lib/libc/src/string.c` — Word-aligned `os_memcpy()`, `os_memset()`, `os_memmove()`, `os_memcmp()`, string scanners, ARM standard aliases, and `#if defined(__arm__)` `__aeabi_*` helpers.
- `lib/libc/tests/test_printf.c` — Host golden tests verifying formatting, truncation counts, and streaming `os_puts()` write ordering (`make test`).

## `CONFIG_KEYS`

`ENABLE_LIBC`, `ENABLE_PRINTF_64`, `ENABLE_PRINTF_HEX`, `ENABLE_PRINTF_WIDTH`, `PRINTF_BUF_SIZE`.
