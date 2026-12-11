TARGET        ?= host
WITH_TEMPLATE ?= 0

ifeq ($(ARCH),arm)
TARGET := armv7em_qemu
endif

# --- Host OS portability (Linux, macOS, WSL/MSYS2/Git-Bash, native Windows cmd) ---
ifeq ($(OS),Windows_NT)
HOST_EXE_EXT := .exe
ifneq ($(findstring sh,$(SHELL)),)
HOST_POSIX := 1
else
HOST_POSIX := 0
endif
else
HOST_EXE_EXT :=
HOST_POSIX   := 1
endif

rwildcard = $(foreach d,$(wildcard $(1:=/*)),$(call rwildcard,$d,$2) $(filter $(subst *,%,$2),$d))

ifeq ($(HOST_POSIX),1)
MKDIR_P    = mkdir -p $(1)
RM_RF      = rm -rf $(1)
CP_DIR     = cp -r $(1)/. $(2)/
CP_FILE    = cp $(1) $(2)
CMP_UPDATE = cmp -s $(1) $(2) || mv $(1) $(2); rm -f $(1)
RUN_CMD    = ./$(1)
else
WINPATH    = $(subst /,\,$(patsubst %/,%,$(1)))
MKDIR_P    = if not exist "$(call WINPATH,$(1))" mkdir "$(call WINPATH,$(1))"
RM_RF      = $(foreach p,$(1),if exist "$(call WINPATH,$(p))" rmdir /s /q "$(call WINPATH,$(p))" &) exit /b 0
CP_DIR     = xcopy /e /i /y /q "$(call WINPATH,$(1))" "$(call WINPATH,$(2))" >nul
CP_FILE    = copy /y "$(call WINPATH,$(1))" "$(call WINPATH,$(2))" >nul
CMP_UPDATE = (fc /b "$(call WINPATH,$(1))" "$(call WINPATH,$(2))" >nul 2>&1 || move /y "$(call WINPATH,$(1))" "$(call WINPATH,$(2))" >nul) & if exist "$(call WINPATH,$(1))" del /f /q "$(call WINPATH,$(1))"
RUN_CMD    = "$(call WINPATH,$(1))"
endif

BUILD_DIR   := build/$(TARGET)
CFG_INC_DIR := $(BUILD_DIR)/config_include
OBJ_DIR     := $(BUILD_DIR)/obj
INC_FLAGS   := -I$(CURDIR)/$(CFG_INC_DIR) -I$(CURDIR)/kernel/include -I$(CURDIR)/usr/include
KRN_FLAGS   := -I$(CURDIR)/$(CFG_INC_DIR) -I$(CURDIR)/kernel/include

include boards/$(TARGET)/config.mk

CONFIG_KEYS := \
	TARGET_HOST TARGET_ARMV7EM TICK_HZ MAX_TASKS MAX_DYNAMIC_TASKS MAX_PRIORITIES MAX_FILES \
	DEFAULT_STACK_SIZE IDLE_STACK_SIZE SCHED_ROUND_ROBIN SCHED_RR_TICKS MUTEX_PRIORITY_INHERIT \
	ENABLE_APP_HOOKS ENABLE_SLEEP_HOOKS ENABLE_EVENTS ENABLE_PRINTF_64 PRINTF_BUF_SIZE \
	ENABLE_TASK_JOIN ENABLE_TASK_ERRNO ENABLE_CONDVAR ENABLE_STACK_GUARD MAX_SPAWN_SLOTS \
	ENABLE_FD_ACCESS_CHECK CRC32_FAST HAS_FPU HAS_MPU HAS_DMA HAS_DSP HAS_CRC KERNEL_IRQ_PRIO

define CONFIG_CONTENT
#ifndef CONFIG_H
#define CONFIG_H

/* Auto-generated compile-time constants. Do not edit by hand. */
$(foreach k,$(CONFIG_KEYS),#define $(k) $($(k))
)
#endif /* CONFIG_H */
endef

# --- Sources (pure GNU Make recursion, zero `find` dependency) ---
ARCH_SRCS   := $(wildcard kernel/arch/$(CPU_ARCH)/*.c kernel/arch/$(CPU_ARCH)/*.S kernel/arch/$(CPU_ARCH)/*.s)
KERNEL_SRCS := $(ARCH_SRCS) $(wildcard kernel/src/*.c)
OS_DIRS     := lib/libc fs drivers
OS_SRCS     := $(wildcard boards/$(TARGET)/startup.c) \
               $(foreach d,$(OS_DIRS),$(call rwildcard,$(d),*.c *.cpp *.S))
INIT_SRC    := init/main.c

KERNEL_OBJS := $(patsubst %,$(OBJ_DIR)/%.o,$(basename $(KERNEL_SRCS)))
OS_OBJS     := $(patsubst %,$(OBJ_DIR)/%.o,$(basename $(OS_SRCS)))
INIT_OBJ    := $(OBJ_DIR)/init/main.o

HAL_SRCS   := $(if $(filter host,$(CPU_ARCH)),$(ARCH_SRCS) $(filter %_host.c,$(OS_SRCS)),)
HAL_OBJS   := $(patsubst %,$(OBJ_DIR)/%.o,$(basename $(HAL_SRCS)))
STD_C_SRCS := $(filter-out $(HAL_SRCS),$(filter %.c,$(KERNEL_SRCS) $(OS_SRCS) $(INIT_SRC)))
STD_C_OBJS := $(patsubst %,$(OBJ_DIR)/%.o,$(basename $(STD_C_SRCS)))
CPP_SRCS   := $(filter %.cpp,$(OS_SRCS))
CPP_OBJS   := $(patsubst %,$(OBJ_DIR)/%.o,$(basename $(CPP_SRCS)))
ASM_SRCS   := $(filter %.S,$(KERNEL_SRCS) $(OS_SRCS))
ASM_OBJS   := $(patsubst %,$(OBJ_DIR)/%.o,$(basename $(ASM_SRCS)))

KERNEL_LIB := $(BUILD_DIR)/libkernel.a
OS_LIB     := $(BUILD_DIR)/libos.a
TEST_BIN     := $(BUILD_DIR)/test_kernel$(HOST_EXE_EXT)
BENCH_BIN    := $(BUILD_DIR)/bench_kernel$(HOST_EXE_EXT)
BENCH_OS_BIN := $(BUILD_DIR)/bench_os$(HOST_EXE_EXT)

# --- App discovery ---
ALL_APP_DIRS := $(patsubst apps/%/,%,$(dir $(wildcard apps/*/)))
ifeq ($(WITH_TEMPLATE),1)
APP_NAMES := $(ALL_APP_DIRS)
else
APP_NAMES := $(filter-out template,$(ALL_APP_DIRS))
endif
ifdef APPS
APP_NAMES := $(APPS)
endif

BUILD_APPS   := $(foreach a,$(APP_NAMES),$(if $(wildcard apps/$(a)/Makefile apps/$(a)/build.sh apps/$(a)/build.py),$(a),))
SKIPPED_APPS := $(filter-out $(BUILD_APPS),$(APP_NAMES))
APP_ARCHIVES := $(foreach a,$(BUILD_APPS),$(BUILD_DIR)/apps/$(a)/libapp_$(a).a)

DEPS := $(KERNEL_OBJS:.o=.d) $(OS_OBJS:.o=.d) $(INIT_OBJ:.o=.d)

define CC_ENTRY
{"directory":"$(CURDIR)","command":"$(1) $(2) -c $(CURDIR)/$(3) -o $(CURDIR)/$(4)","file":"$(CURDIR)/$(3)"}
endef

COMMA := ,
TEMPLATE_C_SRCS   := $(call rwildcard,apps/template/src,*.c)
TEMPLATE_CPP_SRCS := $(call rwildcard,apps/template/src,*.cpp)

.PHONY: all test bench run sync-sdk size stack-usage docs web clean FORCE

all: $(OUT_BIN) compile_commands.json

FORCE:

compile_commands.json: boards/$(TARGET)/config.mk Makefile FORCE
	$(file >$@.tmp,[)
	$(file >>$@.tmp,$(call CC_ENTRY,$(CC),$(CFLAGS) $(INC_FLAGS),$(INIT_SRC),$(INIT_OBJ)))
	$(foreach s,$(HAL_SRCS),$(file >>$@.tmp,$(COMMA)$(call CC_ENTRY,$(CC),$(HAL_CFLAGS) -I$(CURDIR)/$(CFG_INC_DIR),$(s),$(OBJ_DIR)/$(basename $(s)).o)))
	$(foreach s,$(filter kernel/%,$(STD_C_SRCS)),$(file >>$@.tmp,$(COMMA)$(call CC_ENTRY,$(CC),$(CFLAGS) $(KRN_FLAGS),$(s),$(OBJ_DIR)/$(basename $(s)).o)))
	$(foreach s,$(filter-out $(INIT_SRC) kernel/%,$(STD_C_SRCS)),$(file >>$@.tmp,$(COMMA)$(call CC_ENTRY,$(CC),$(CFLAGS) $(INC_FLAGS),$(s),$(OBJ_DIR)/$(basename $(s)).o)))
	$(foreach s,$(CPP_SRCS),$(file >>$@.tmp,$(COMMA)$(call CC_ENTRY,$(CXX),$(CXXFLAGS) $(INC_FLAGS),$(s),$(OBJ_DIR)/$(basename $(s)).o)))
	$(file >>$@.tmp,$(COMMA)$(call CC_ENTRY,$(CC),$(CFLAGS) $(KRN_FLAGS),kernel/tests/test_kernel.c,$(OBJ_DIR)/kernel/tests/test_kernel.o))
	$(foreach s,$(TEMPLATE_C_SRCS),$(file >>$@.tmp,$(COMMA)$(call CC_ENTRY,$(CC),$(CFLAGS) $(INC_FLAGS),$(s),$(BUILD_DIR)/apps/template/$(basename $(patsubst apps/template/%,%,$(s))).o)))
	$(foreach s,$(TEMPLATE_CPP_SRCS),$(file >>$@.tmp,$(COMMA)$(call CC_ENTRY,$(CXX),$(CXXFLAGS) $(INC_FLAGS),$(s),$(BUILD_DIR)/apps/template/$(basename $(patsubst apps/template/%,%,$(s))).o)))
	$(file >>$@.tmp,])
	@$(call CMP_UPDATE,$@.tmp,$@)

$(CFG_INC_DIR)/config.h: boards/$(TARGET)/config.mk FORCE
	$(if $(wildcard $(CFG_INC_DIR)/.),,$(shell $(call MKDIR_P,$(CFG_INC_DIR))))$(file >$@.tmp,$(CONFIG_CONTENT))
	@$(call CMP_UPDATE,$@.tmp,$@)
	$(if $(wildcard boards/$(TARGET)/prepare.py),@python3 boards/$(TARGET)/prepare.py $(BUILD_DIR),)

# Compile rules (host HAL files see only config.h; kernel sees kernel/include; OS sees kernel + usr/include)
$(HAL_OBJS): $(OBJ_DIR)/%.o: %.c $(CFG_INC_DIR)/config.h
	@$(call MKDIR_P,$(dir $@))
	@echo "  CC  $<"
	@$(CC) $(HAL_CFLAGS) -MMD -MP -I$(CFG_INC_DIR) -c $< -o $@

$(filter $(OBJ_DIR)/kernel/%,$(STD_C_OBJS)): $(OBJ_DIR)/%.o: %.c $(CFG_INC_DIR)/config.h
	@$(call MKDIR_P,$(dir $@))
	@echo "  CC  $<"
	@$(CC) $(CFLAGS) -MMD -MP $(KRN_FLAGS) -c $< -o $@

$(OBJ_DIR)/lib/libc/string.o: lib/libc/string.c $(CFG_INC_DIR)/config.h
	@$(call MKDIR_P,$(dir $@))
	@echo "  CC  $<"
	@$(CC) $(CFLAGS) $(LIBC_STR_CFLAGS) -MMD -MP $(INC_FLAGS) -c $< -o $@

$(filter-out $(OBJ_DIR)/kernel/% $(OBJ_DIR)/lib/libc/string.o,$(STD_C_OBJS)): $(OBJ_DIR)/%.o: %.c $(CFG_INC_DIR)/config.h
	@$(call MKDIR_P,$(dir $@))
	@echo "  CC  $<"
	@$(CC) $(CFLAGS) -MMD -MP $(INC_FLAGS) -c $< -o $@

$(CPP_OBJS): $(OBJ_DIR)/%.o: %.cpp $(CFG_INC_DIR)/config.h
	@$(call MKDIR_P,$(dir $@))
	@echo "  CXX $<"
	@$(CXX) $(CXXFLAGS) -MMD -MP $(INC_FLAGS) -c $< -o $@

$(ASM_OBJS): $(OBJ_DIR)/%.o: %.S $(CFG_INC_DIR)/config.h
	@$(call MKDIR_P,$(dir $@))
	@echo "  AS  $<"
	@$(AS) $(ASFLAGS) -MMD -MP $(INC_FLAGS) -c $< -o $@

$(KERNEL_LIB): $(KERNEL_OBJS)
	@$(call MKDIR_P,$(dir $@))
	@$(AR) rcs $@ $^

$(OS_LIB): $(OS_OBJS)
	@$(call MKDIR_P,$(dir $@))
	@$(AR) rcs $@ $^

define APP_RULE
$(BUILD_DIR)/apps/$(1)/libapp_$(1).a: export TARGET_CC       := $(CC)
$(BUILD_DIR)/apps/$(1)/libapp_$(1).a: export TARGET_CXX      := $(CXX)
$(BUILD_DIR)/apps/$(1)/libapp_$(1).a: export TARGET_AS       := $(AS)
$(BUILD_DIR)/apps/$(1)/libapp_$(1).a: export TARGET_AR       := $(AR)
$(BUILD_DIR)/apps/$(1)/libapp_$(1).a: export TARGET_NM       := $(NM)
$(BUILD_DIR)/apps/$(1)/libapp_$(1).a: export TARGET_OBJCOPY  := $(OBJCOPY)
$(BUILD_DIR)/apps/$(1)/libapp_$(1).a: export TARGET_SIZE     := $(SIZE)
$(BUILD_DIR)/apps/$(1)/libapp_$(1).a: export TARGET_CFLAGS   := $(filter-out -flto,$(CFLAGS))
$(BUILD_DIR)/apps/$(1)/libapp_$(1).a: export TARGET_CXXFLAGS := $(filter-out -flto,$(CXXFLAGS))
$(BUILD_DIR)/apps/$(1)/libapp_$(1).a: export TARGET_ASFLAGS  := $(ASFLAGS)
$(BUILD_DIR)/apps/$(1)/libapp_$(1).a: export SDK_FLAGS       := $(INC_FLAGS)
$(BUILD_DIR)/apps/$(1)/libapp_$(1).a: export APP_OUT         := $(CURDIR)/$(BUILD_DIR)/apps/$(1)
$(BUILD_DIR)/apps/$(1)/libapp_$(1).a: export APP_ARCHIVE     := $(CURDIR)/$(BUILD_DIR)/apps/$(1)/libapp_$(1).a
$(BUILD_DIR)/apps/$(1)/libapp_$(1).a: export APP_NAME        := $(1)
$(BUILD_DIR)/apps/$(1)/libapp_$(1).a: export STANDALONE      := 0
$(BUILD_DIR)/apps/$(1)/libapp_$(1).a: $(CFG_INC_DIR)/config.h FORCE
	@$(call MKDIR_P,$$(dir $$@))
	@echo "  APP  $(1)"
	@$(if $(wildcard apps/$(1)/Makefile),$(MAKE) -s -C apps/$(1),$(if $(wildcard apps/$(1)/build.sh),bash apps/$(1)/build.sh,python3 apps/$(1)/build.py))
	@$(OBJCOPY) --redefine-sym main=app_$(1)_main "$$@"
endef
$(foreach a,$(BUILD_APPS),$(eval $(call APP_RULE,$(a))))

$(OUT_BIN): $(INIT_OBJ) $(OS_LIB) $(KERNEL_LIB) $(APP_ARCHIVES)
	@$(foreach a,$(SKIPPED_APPS),echo "  SKIP apps/$(a) (no compile script)";)
	@echo "  LD  $@"
	@$(CC) $(LDFLAGS) $(if $(LDSCRIPT),-T$(LDSCRIPT),) $(INIT_OBJ) \
		-Wl,--whole-archive $(APP_ARCHIVES) $(OS_LIB) -Wl,--no-whole-archive \
		$(KERNEL_LIB) -o $@
ifneq ($(CPU_ARCH),host)
	@$(OBJCOPY) -O binary $@ $(BUILD_DIR)/os.bin
endif

test: $(KERNEL_LIB) $(CFG_INC_DIR)/config.h compile_commands.json
	@echo "  TEST $(TEST_BIN)"
	@$(CC) $(CFLAGS) $(KRN_FLAGS) kernel/tests/test_kernel.c \
		$(KERNEL_LIB) $(LDFLAGS) -o $(TEST_BIN)
	@$(call RUN_CMD,$(TEST_BIN))

bench: $(KERNEL_LIB) $(OS_LIB) $(CFG_INC_DIR)/config.h
	@echo "  BENCH $(BENCH_BIN)"
	@$(CC) $(CFLAGS) $(KRN_FLAGS) kernel/tests/bench_kernel.c \
		$(KERNEL_LIB) $(LDFLAGS) -o $(BENCH_BIN)
	@echo "  BENCH $(BENCH_OS_BIN)"
	@$(CC) $(CFLAGS) $(INC_FLAGS) -c tools/bench_os.c -o $(OBJ_DIR)/bench_os.o
	@$(CC) $(LDFLAGS) $(if $(LDSCRIPT),-T$(LDSCRIPT),) $(OBJ_DIR)/bench_os.o \
		-Wl,--whole-archive $(OS_LIB) -Wl,--no-whole-archive \
		$(KERNEL_LIB) -o $(BENCH_OS_BIN)
ifneq ($(CPU_ARCH),host)
	$(error "make bench execution is only supported on host target")
endif
	@$(call RUN_CMD,$(BENCH_BIN))
	@$(call RUN_CMD,$(BENCH_OS_BIN))

run: all
ifneq ($(CPU_ARCH),host)
	$(error "make run is only supported on host target")
endif
	@$(call RUN_CMD,$(OUT_BIN))

sync-sdk: $(CFG_INC_DIR)/config.h
	@$(call RM_RF,apps/template/sdk/include)
	@$(call MKDIR_P,apps/template/sdk/include)
	@$(call CP_DIR,kernel/include,apps/template/sdk/include)
	@$(call CP_DIR,usr/include,apps/template/sdk/include)
	@$(call CP_FILE,$(CFG_INC_DIR)/config.h,apps/template/sdk/include/config.h)
	@echo "  SDK synced -> apps/template/sdk/include"

size: $(KERNEL_LIB) $(OS_LIB) $(INIT_OBJ)
	@$(SIZE) $(KERNEL_LIB) $(OS_LIB) $(INIT_OBJ)
	$(if $(wildcard $(OUT_BIN)),@$(SIZE) $(OUT_BIN),)

SU_DIR   := $(BUILD_DIR)/stack_usage
SU_FLAGS := -fstack-usage -fcallgraph-info=su
SU_HAL_OBJS := $(patsubst %,$(SU_DIR)/%.o,$(basename $(HAL_SRCS)))
SU_KRN_OBJS := $(patsubst %,$(SU_DIR)/%.o,$(basename $(filter kernel/%,$(STD_C_SRCS))))
SU_OS_OBJS  := $(patsubst %,$(SU_DIR)/%.o,$(basename $(filter-out kernel/%,$(STD_C_SRCS))))
SU_APP_OBJS := $(if $(filter 1,$(WITH_TEMPLATE)),$(patsubst %,$(SU_DIR)/%.o,$(basename $(TEMPLATE_C_SRCS))),)

$(SU_HAL_OBJS): $(SU_DIR)/%.o: %.c $(CFG_INC_DIR)/config.h
	@$(call MKDIR_P,$(dir $@))
	@$(CC) $(HAL_CFLAGS) $(SU_FLAGS) -I$(CFG_INC_DIR) -c $< -o $@

$(SU_KRN_OBJS): $(SU_DIR)/%.o: %.c $(CFG_INC_DIR)/config.h
	@$(call MKDIR_P,$(dir $@))
	@$(CC) $(CFLAGS) $(SU_FLAGS) $(KRN_FLAGS) -c $< -o $@

$(SU_OS_OBJS) $(SU_APP_OBJS): $(SU_DIR)/%.o: %.c $(CFG_INC_DIR)/config.h
	@$(call MKDIR_P,$(dir $@))
	@$(CC) $(CFLAGS) $(SU_FLAGS) $(INC_FLAGS) -c $< -o $@

stack-usage: $(SU_HAL_OBJS) $(SU_KRN_OBJS) $(SU_OS_OBJS) $(SU_APP_OBJS)
	@python3 tools/stack_usage.py $(SU_DIR) --target $(TARGET)

docs:
	@$(call MKDIR_P,build/docs)
	doxygen Doxyfile
	@echo "  DOCS -> build/docs/html/index.html"

web:
	python3 web/build.py
	@echo "  WEB -> web/dist/index.html"

clean:
	@$(call RM_RF,build compile_commands.json)
	@echo "  CLEAN build/"

-include $(DEPS)
