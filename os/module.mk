OS_VALID_SERVICES := hooks app_spawn posix

OS_CORE_SRCS := os/src/boot.c
OS_SYNC_SRCS := os/src/sync.c
OS_APPS_SRCS := os/src/apps.c

OS_INC_DIR  := os/include
OS_REQUIRES := kernel

OS_KEYS := ENABLE_HOOKS ENABLE_APP_SPAWN MAX_SPAWN_SLOTS ENABLE_POSIX
