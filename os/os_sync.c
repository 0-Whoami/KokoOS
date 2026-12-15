/**
 * @file os/os_sync.c
 * @brief Public opaque mutex/condvar adapter over kernel sync primitives (`ENABLE_SYNC`).
 */

#include "arch.h"
#include "kernel_sync.h"
#include "os_config.h"
#include "sync.h"

#if ENABLE_SYNC

_Static_assert(sizeof(mutex_t) <= sizeof(((os_mutex_t *)0)->storage),
               "os_mutex_t storage too small for kernel mutex_t");
_Static_assert(_Alignof(mutex_t) <= _Alignof(os_mutex_t),
               "os_mutex_t alignment insufficient for kernel mutex_t");

static mutex_t *ensure_mutex_init(os_mutex_t *m)
{
    mutex_t *km = (mutex_t *)(void *)m->storage;
    if (!m->initialized) {
        uint32_t key = arch_irq_lock();
        if (!m->initialized) {
            (void)mutex_init(km);
            m->initialized = 1u;
        }
        arch_irq_unlock(key);
    }
    return km;
}

int os_mutex_init(os_mutex_t *m)
{
    if (!m) {
        return OS_EINVAL;
    }
    int rc = mutex_init((mutex_t *)(void *)m->storage);
    if (rc == K_OK) {
        m->initialized = 1u;
    }
    return rc;
}

int os_mutex_destroy(os_mutex_t *m)
{
    if (!m) {
        return OS_EINVAL;
    }
    if (!m->initialized) {
        return OS_OK;
    }
    int rc = mutex_destroy((mutex_t *)(void *)m->storage);
    if (rc == K_OK) {
        m->initialized = 0u;
    }
    return rc;
}

int os_mutex_lock(os_mutex_t *m)
{
    if (!m) {
        return OS_EINVAL;
    }
    return mutex_lock(ensure_mutex_init(m));
}

int os_mutex_trylock(os_mutex_t *m)
{
    if (!m) {
        return OS_EINVAL;
    }
    return mutex_trylock(ensure_mutex_init(m));
}

int os_mutex_unlock(os_mutex_t *m)
{
    if (!m) {
        return OS_EINVAL;
    }
    if (!m->initialized) {
        return OS_EPERM;
    }
    return mutex_unlock((mutex_t *)(void *)m->storage);
}

#if ENABLE_CONDVAR
_Static_assert(sizeof(cond_t) <= sizeof(((os_cond_t *)0)->storage),
               "os_cond_t storage too small for kernel cond_t");
_Static_assert(_Alignof(cond_t) <= _Alignof(os_cond_t),
               "os_cond_t alignment insufficient for kernel cond_t");

static cond_t *ensure_cond_init(os_cond_t *c)
{
    cond_t *kc = (cond_t *)(void *)c->storage;
    if (!c->initialized) {
        uint32_t key = arch_irq_lock();
        if (!c->initialized) {
            (void)cond_init(kc);
            c->initialized = 1u;
        }
        arch_irq_unlock(key);
    }
    return kc;
}

int os_cond_init(os_cond_t *c)
{
    if (!c) {
        return OS_EINVAL;
    }
    int rc = cond_init((cond_t *)(void *)c->storage);
    if (rc == K_OK) {
        c->initialized = 1u;
    }
    return rc;
}

int os_cond_destroy(os_cond_t *c)
{
    if (!c) {
        return OS_EINVAL;
    }
    if (!c->initialized) {
        return OS_OK;
    }
    int rc = cond_destroy((cond_t *)(void *)c->storage);
    if (rc == K_OK) {
        c->initialized = 0u;
    }
    return rc;
}

int os_cond_wait(os_cond_t *c, os_mutex_t *m)
{
    if (!c || !m) {
        return OS_EINVAL;
    }
    return cond_wait(ensure_cond_init(c), ensure_mutex_init(m));
}

int os_cond_wait_timeout_us(os_cond_t *c, os_mutex_t *m, uint64_t timeout_us)
{
    if (!c || !m) {
        return OS_EINVAL;
    }
    return cond_wait_timeout_us(ensure_cond_init(c), ensure_mutex_init(m), timeout_us);
}

int os_cond_signal(os_cond_t *c)
{
    if (!c) {
        return OS_EINVAL;
    }
    return cond_signal(ensure_cond_init(c));
}

int os_cond_broadcast(os_cond_t *c)
{
    if (!c) {
        return OS_EINVAL;
    }
    return cond_broadcast(ensure_cond_init(c));
}
#endif /* ENABLE_CONDVAR */

#endif /* ENABLE_SYNC */
