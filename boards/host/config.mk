CPU_ARCH       := host
CROSS_COMPILE  ?=
LLVM_TRIPLE    ?=
ARCH_CPU_FLAGS :=
LDSCRIPT       := boards/host/sections.ld
OUT_BIN        := $(BUILD_DIR)/os$(HOST_EXE_EXT)

include boards/common/toolchain.mk

TARGET_HOST             ?= 1
TARGET_ARMV7EM          ?= 0
TICK_HZ                 ?= 1000
MAX_TASKS               ?= 32
MAX_DYNAMIC_TASKS       ?= 8
MAX_PRIORITIES          ?= 32
MAX_FILES               ?= 16
DEFAULT_STACK_SIZE      ?= 65536
IDLE_STACK_SIZE         ?= 8192
SCHED_ROUND_ROBIN       ?= 1
MUTEX_PRIORITY_INHERIT  ?= 1
ENABLE_APP_HOOKS        ?= 1
ENABLE_SLEEP_HOOKS      ?= 1
ENABLE_EVENTS           ?= 1
ENABLE_PRINTF_64        ?= 1
ENABLE_TASK_JOIN        ?= 1
ENABLE_TASK_ERRNO       ?= 1
ENABLE_CONDVAR          ?= 1
ENABLE_STACK_GUARD      ?= 0
MAX_SPAWN_SLOTS         ?= 4
HAS_FPU                 ?= 0
HAS_MPU                 ?= 0
HAS_DMA                 ?= 0
HAS_DSP                 ?= 0
HAS_CRC                 ?= 0
KERNEL_IRQ_PRIO         ?= 0x80
