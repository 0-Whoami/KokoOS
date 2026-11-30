/*
 * Minimal host shim for standalone compilation outside the full OS repo.
 * Not compiled when building the app into the OS image.
 */
#define _DEFAULT_SOURCE
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int standalone_errno;

int *errno_location(void)
{
    return &standalone_errno;
}

int sys_open(const char *path, int flags)
{
    (void)path;
    (void)flags;
    return 3;
}

long sys_read(int fd, void *buf, size_t count)
{
    return (long)read(fd, buf, count);
}

long sys_write(int fd, const void *buf, size_t count)
{
    if (fd > 2) {
        fd = 1;
    }
    return (long)write(fd, buf, count);
}

int sys_close(int fd)
{
    (void)fd;
    return 0;
}

int sys_ioctl(int fd, unsigned long request, void *arg)
{
    (void)fd;
    (void)request;
    (void)arg;
    return 0;
}

unsigned int sys_sleep(unsigned int seconds)
{
    return sleep(seconds);
}

int sys_usleep(uint32_t usec)
{
    return usleep(usec);
}

int os_vsnprintf(char *buf, size_t size, const char *fmt, va_list args)
{
    return vsnprintf(buf, size, fmt, args);
}

int os_snprintf(char *buf, size_t size, const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    int rc = vsnprintf(buf, size, fmt, args);
    va_end(args);
    return rc;
}

int os_printf(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    int rc = vprintf(fmt, args);
    va_end(args);
    return rc;
}

int os_puts(const char *s)
{
    return puts(s);
}

void *os_memcpy(void *dst, const void *src, size_t n) { return memcpy(dst, src, n); }
void *os_memset(void *dst, int c, size_t n) { return memset(dst, c, n); }
void *os_memmove(void *dst, const void *src, size_t n) { return memmove(dst, src, n); }
int   os_memcmp(const void *a, const void *b, size_t n) { return memcmp(a, b, n); }
size_t os_strlen(const char *s) { return strlen(s); }
int   os_strcmp(const char *a, const char *b) { return strcmp(a, b); }
int   os_strncmp(const char *a, const char *b, size_t n) { return strncmp(a, b, n); }
char *os_strchr(const char *s, int c) { return strchr(s, c); }

/* Minimal standalone stubs for app_list / app_spawn / pthread_join */
struct app_entry;
size_t app_list(const struct app_entry **out, size_t max_count)
{
    (void)out;
    (void)max_count;
    return 1u;
}

int app_spawn(const char *name, int argc, char **argv, uint16_t *out_thread)
{
    (void)name;
    (void)argc;
    (void)argv;
    if (out_thread) {
        *out_thread = 0;
    }
    return -1;
}

int pthread_join(uint16_t thread, void **retval)
{
    (void)thread;
    (void)retval;
    return 0;
}

int app_broadcast_event(uint32_t event, void *data)
{
    (void)event;
    (void)data;
    return 0;
}
