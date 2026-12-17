/**
 * @file tests/posix_interpose_test.c
 * @brief KokoOS POSIX header-only verification: glibc coexistence + positive pthread errno signs.
 */

#include <errno.h>
#include <fcntl.h>
#include <os/app.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

extern int host_glibc_pipe_roundtrip(void);

#define CHECK_POSIX(cond)                                            \
    do {                                                             \
        if (!(cond)) {                                               \
            printf("[FAIL] %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            exit(1);                                                 \
        }                                                            \
    } while (0)

typedef struct {
    pthread_mutex_t mtx;
    int             value;
} worker_arg_t;

static void *posix_worker(void *raw)
{
    worker_arg_t *arg = (worker_arg_t *)raw;
    CHECK_POSIX(pthread_mutex_trylock(&arg->mtx) == EBUSY);
    CHECK_POSIX(pthread_mutex_lock(&arg->mtx) == 0);
    arg->value = 42;
    CHECK_POSIX(pthread_mutex_unlock(&arg->mtx) == 0);
    return (void *)(uintptr_t)0xCAFEu;
}

static int posix_test_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    CHECK_POSIX(host_glibc_pipe_roundtrip() == 0);

    CHECK_POSIX(pthread_mutex_unlock(NULL) == EPERM || pthread_mutex_unlock(NULL) == EINVAL);
    CHECK_POSIX(pthread_join(99u, NULL) == EINVAL);

    errno = 0;
    CHECK_POSIX(read(99, NULL, 0u) == -1);
    CHECK_POSIX(errno == EBADF);

    errno = 0;
    CHECK_POSIX(close(99) == -1);
    CHECK_POSIX(errno == EBADF);

    worker_arg_t arg = { .mtx = PTHREAD_MUTEX_INITIALIZER, .value = 0 };
    CHECK_POSIX(pthread_mutex_lock(&arg.mtx) == 0);
    CHECK_POSIX(pthread_mutex_trylock(&arg.mtx) == EBUSY);

    pthread_attr_t attr;
    CHECK_POSIX(pthread_attr_init(&attr) == 0);
    CHECK_POSIX(pthread_attr_setpriority(&attr, 4u) == 0);

    pthread_t th = 0u;
    CHECK_POSIX(pthread_create(&th, &attr, posix_worker, &arg) == 0);
    CHECK_POSIX(pthread_attr_destroy(&attr) == 0);
    CHECK_POSIX(pthread_mutex_unlock(&arg.mtx) == 0);

    void *ret = NULL;
    CHECK_POSIX(pthread_join(th, &ret) == 0);
    CHECK_POSIX((uintptr_t)ret == 0xCAFEu);
    CHECK_POSIX(arg.value == 42);
    CHECK_POSIX(pthread_mutex_destroy(&arg.mtx) == 0);

    printf("[posix_interpose_test] ALL TESTS PASSED\n");
    return 0;
}

APP_DEFINE("posix-test", posix_test_main, APP_ROLE_ONESHOT | APP_ROLE_APP, 8, DEFAULT_STACK_SIZE);
