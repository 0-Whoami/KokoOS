/**
 * @file lib/posix/include/errno.h
 * @brief Header-only POSIX errno compatibility mapping onto KokoOS per-task errno (`LIBS=posix`).
 */

#ifndef POSIX_ERRNO_H
#define POSIX_ERRNO_H

#include <kernel/config.h>
#include <kernel/status.h>
#include <kernel/task.h>

#if !ENABLE_TASK_ERRNO
#error "POSIX <errno.h> requires KERNEL_MODULES+=task_errno (ENABLE_TASK_ERRNO=1)"
#endif

/** @brief Thread-local POSIX `errno` lvalue backed directly by KokoOS task_errno_ptr(). */
#define errno (*task_errno_ptr())

#endif /* POSIX_ERRNO_H */
