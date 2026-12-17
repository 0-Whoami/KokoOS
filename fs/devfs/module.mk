FS_VALID := devfs

FS_SRCS_devfs := fs/devfs/src/devfs.c

FS_REQUIRES := kernel os
FS_KEYS     := ENABLE_DEVFS MAX_FILES
