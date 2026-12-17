/**
 * @file include/posix/errno.h
 * @brief Optional POSIX errno compatibility header (`OS_SERVICES=posix`).
 */

#ifndef POSIX_ERRNO_H
#define POSIX_ERRNO_H

#include <kernel/status.h>

#ifdef __cplusplus
extern "C" {
#endif

int *os_posix_errno_location(void);
#define errno (*os_posix_errno_location())

#ifdef __cplusplus
}
#endif

#endif /* POSIX_ERRNO_H */
