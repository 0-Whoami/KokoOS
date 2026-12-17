/**
 * @file os/os_sync.c
 * @brief Public opaque mutex/condvar adapter over kernel sync primitives (`ENABLE_SYNC`).
 */

#include <kernel/config.h>
#include <kernel/sync.h>
#include <os/sync.h>

#if ENABLE_SYNC

int os_mutex_init(os_mutex_t *m)
{
    return mutex_init(m);
}

int os_mutex_destroy(os_mutex_t *m)
{
    return mutex_destroy(m);
}

int os_mutex_lock(os_mutex_t *m)
{
    return mutex_lock(m);
}

int os_mutex_trylock(os_mutex_t *m)
{
    return mutex_trylock(m);
}

int os_mutex_unlock(os_mutex_t *m)
{
    return mutex_unlock(m);
}

#if ENABLE_CONDVAR
int os_cond_init(os_cond_t *c)
{
    return cond_init(c);
}

int os_cond_destroy(os_cond_t *c)
{
    return cond_destroy(c);
}

int os_cond_wait(os_cond_t *c, os_mutex_t *m)
{
    return cond_wait(c, m);
}

int os_cond_wait_timeout_us(os_cond_t *c, os_mutex_t *m, uint64_t timeout_us)
{
    return cond_wait_timeout_us(c, m, timeout_us);
}

int os_cond_signal(os_cond_t *c)
{
    return cond_signal(c);
}

int os_cond_broadcast(os_cond_t *c)
{
    return cond_broadcast(c);
}
#endif /* ENABLE_CONDVAR */

#endif /* ENABLE_SYNC */
