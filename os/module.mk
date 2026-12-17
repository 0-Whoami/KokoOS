OS_VALID_SERVICES := hooks app_spawn posix

OS_CORE_SRCS  := os/boot.c
OS_SYNC_SRCS  := os/os_sync.c
OS_APPS_SRCS  := os/app_runtime.c
OS_POSIX_SRCS := os/posix/posix_pthread.c os/posix/posix_io.c

OS_REQUIRES := kernel

OS_KEYS := ENABLE_HOOKS ENABLE_APP_SPAWN MAX_SPAWN_SLOTS ENABLE_POSIX
