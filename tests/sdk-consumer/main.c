/**
 * @file tests/sdk-consumer/main.c
 * @brief External SDK consumer smoke application built solely against an unpacked SDK archive.
 */

#include <kernel/status.h>
#include <os/app.h>
#include <os/spsc.h>
#include <os/task.h>
#include <stdio.h>

int sdk_cpp_consumer(void);

#if ENABLE_SYNC
#include <os/sync.h>
static os_mutex_t g_sdk_mtx;
#endif

SPSC_DEFINE(sdk_q_t, uint32_t, 4);

static int sdk_consumer_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    if (sdk_cpp_consumer() != 0) {
        return 3;
    }

    sdk_q_t  q = SPSC_INIT;
    uint32_t v = 0u;
    spsc_reset(&q);
    if (spsc_push(&q, 42u) != 0 || spsc_pop(&q, &v) != 0 || v != 42u) {
        return 1;
    }

#if ENABLE_SYNC
    if (os_mutex_lock(&g_sdk_mtx) != EOK || os_mutex_unlock(&g_sdk_mtx) != EOK) {
        return 2;
    }
#endif

#if ENABLE_LIBC
    printf("[sdk-consumer] OK (prio=%d)\n", (int)DEFAULT_STACK_SIZE > 0 ? 1 : 0);
#endif
    return 0;
}

APP_DEFINE("sdk-consumer", sdk_consumer_main, APP_ROLE_ONESHOT | APP_ROLE_APP, 8, DEFAULT_STACK_SIZE);
