CPU_ARCH := host

CC       := gcc
CXX      := g++
AS       := gcc
AR       := ar
OBJCOPY  := objcopy
LDSCRIPT := boards/host/sections.ld
OUT_BIN  := $(BUILD_DIR)/os

CFLAGS     := -std=c2x -O2 -g -Wall -Wextra -Werror -ffunction-sections -fdata-sections
CXXFLAGS   := -std=c++2b -O2 -g -Wall -Wextra -Werror -fno-exceptions -fno-rtti -ffunction-sections -fdata-sections
ASFLAGS    := -x assembler-with-cpp -g
LDFLAGS    := -Wl,--gc-sections
HAL_CFLAGS := -std=c2x -O2 -g -Wall -Wextra -Werror -D_GNU_SOURCE

TARGET_HOST             ?= 1
TARGET_ARMV7EM          ?= 0
TICK_HZ                 ?= 1000
MAX_TASKS               ?= 32
MAX_PRIORITIES          ?= 32
MAX_FILES               ?= 16
DEFAULT_STACK_SIZE      ?= 65536
SCHED_ROUND_ROBIN       ?= 1
MUTEX_PRIORITY_INHERIT  ?= 1
ENABLE_APP_HOOKS        ?= 1
ENABLE_SLEEP_HOOKS      ?= 1
ENABLE_EVENTS           ?= 1
HAS_FPU                 ?= 0
HAS_DMA                 ?= 0
HAS_DSP                 ?= 0
HAS_CRC                 ?= 0
