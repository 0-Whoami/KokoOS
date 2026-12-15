/**
 * @file include/posix/errno.h
 * @brief Optional POSIX errno compatibility header (`OS_SERVICES=posix`).
 */

#ifndef POSIX_ERRNO_H
#define POSIX_ERRNO_H

#include "status.h"

#ifdef __cplusplus
extern "C" {
#endif

#define EPERM     OS_EPERM
#define ENOENT    OS_ENOENT
#define EIO       OS_EIO
#define EBADF     OS_EBADF
#define EAGAIN    OS_EAGAIN
#define ENOMEM    OS_ENOMEM
#define EACCES    OS_EACCES
#define EBUSY     OS_EBUSY
#define ENODEV    OS_ENODEV
#define EINVAL    OS_EINVAL
#define EMFILE    OS_EMFILE
#define ENOTTY    OS_ENOTTY
#define ENOSYS    OS_ENOSYS
#define EOVERFLOW OS_EOVERFLOW
#define ETIMEDOUT OS_ETIMEDOUT

int *os_posix_errno_location(void);
#define errno (*os_posix_errno_location())

#ifdef __cplusplus
}
#endif

#endif /* POSIX_ERRNO_H */
