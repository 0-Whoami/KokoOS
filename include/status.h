/**
 * @file include/status.h
 * @brief Public OS and kernel status/error codes.
 */

#ifndef OS_STATUS_H
#define OS_STATUS_H

#define OS_OK        0
#define OS_EPERM     1
#define OS_ENOENT    2
#define OS_EIO       5
#define OS_EBADF     9
#define OS_EAGAIN    11
#define OS_ENOMEM    12
#define OS_EACCES    13
#define OS_EBUSY     16
#define OS_ENODEV    19
#define OS_EINVAL    22
#define OS_EMFILE    24
#define OS_ENOTTY    25
#define OS_ENOSYS    38
#define OS_EOVERFLOW 75
#define OS_ETIMEDOUT 110

#endif /* OS_STATUS_H */
