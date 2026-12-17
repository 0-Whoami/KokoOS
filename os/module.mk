OS_VALID_SERVICES := app_hooks sleep_hooks events app_spawn posix

OS_CORE_SRCS  := os/boot.c
OS_SYNC_SRCS  := os/os_sync.c
OS_APPS_SRCS  := os/app_runtime.c
OS_POSIX_SRCS := os/posix/posix_pthread.c os/posix/posix_io.c

OS_REQUIRES := kernel

OS_KEYS := \
	ENABLE_APP_HOOKS ENABLE_SLEEP_HOOKS ENABLE_EVENTS ENABLE_APP_SPAWN ENABLE_POSIX
