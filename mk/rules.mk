# Non-recursive root compilation with per-module -I isolation, kernel archive, and firmware link.

LIBC_ISYS_FLAG := $(if $(filter-out host,$(CPU_ARCH)),$(if $(filter 1,$(ENABLE_LIBC)),-isystem $(CURDIR)/$(LIBC_INC_DIR),),)
POSIX_INC_FLAG := $(if $(filter 1,$(ENABLE_POSIX)),-isystem $(CURDIR)/$(POSIX_INC_DIR),)

KERNEL_ARCH_INC_FLAG := -I$(CURDIR)/kernel/arch/$(CPU_ARCH)/include
KERNEL_INC_FLAGS     := -I$(CURDIR)/$(CFG_INC_DIR) -I$(CURDIR)/kernel/include $(KERNEL_ARCH_INC_FLAG)
BOARD_INC_FLAGS      := -I$(CURDIR)/$(CFG_INC_DIR) -I$(CURDIR)/$(BOARD_INC_DIR) -I$(CURDIR)/kernel/include $(KERNEL_ARCH_INC_FLAG) -I$(CURDIR)/$(OS_INC_DIR) $(LIBC_ISYS_FLAG)
OS_INC_FLAGS         := -I$(CURDIR)/$(CFG_INC_DIR) -I$(CURDIR)/$(OS_INC_DIR) -I$(CURDIR)/kernel/include $(KERNEL_ARCH_INC_FLAG) $(LIBC_ISYS_FLAG)
DRV_INC_FLAGS        := -I$(CURDIR)/$(CFG_INC_DIR) -I$(CURDIR)/kernel/include -I$(CURDIR)/$(OS_INC_DIR) -I$(CURDIR)/$(BOARD_INC_DIR) $(LIBC_ISYS_FLAG)
FS_INC_FLAGS         := -I$(CURDIR)/$(CFG_INC_DIR) -I$(CURDIR)/kernel/include -I$(CURDIR)/$(OS_INC_DIR) $(LIBC_ISYS_FLAG)
LIBC_SELF_INC_FLAGS  := -I$(CURDIR)/$(CFG_INC_DIR) -I$(CURDIR)/$(LIBC_INC_DIR) -I$(CURDIR)/kernel/include -I$(CURDIR)/$(OS_INC_DIR)
POSIX_SELF_INC_FLAGS := -I$(CURDIR)/$(CFG_INC_DIR) -I$(CURDIR)/$(POSIX_INC_DIR) -I$(CURDIR)/kernel/include -I$(CURDIR)/$(OS_INC_DIR) $(LIBC_ISYS_FLAG)
APP_INC_FLAGS        := -I$(CURDIR)/$(CFG_INC_DIR) -I$(CURDIR)/kernel/include -I$(CURDIR)/$(OS_INC_DIR) $(LIBC_ISYS_FLAG) $(POSIX_INC_FLAG)
LDS_SEARCH_FLAG      := $(if $(LDSCRIPT),-L$(CURDIR)/boards/common,)
LDS_FILES            := $(if $(LDSCRIPT),$(LDSCRIPT) boards/common/sections_ro.ld boards/common/sections_bss.ld,)

KERNEL_C_CORE_OBJS := $(patsubst kernel/%.c,$(KERNEL_DIR)/obj/%.o,$(KERNEL_C_CORE_SRCS))
KERNEL_ARCH_C_OBJS := $(patsubst kernel/%.c,$(KERNEL_DIR)/obj/%.o,$(KERNEL_ARCH_C_SRCS))
KERNEL_ARCH_S_OBJS := $(patsubst kernel/%.S,$(KERNEL_DIR)/obj/%.o,$(KERNEL_ARCH_S_SRCS))
KERNEL_MOD_OBJS    := $(patsubst kernel/%.c,$(KERNEL_DIR)/obj/%.o,$(KERNEL_MOD_SRCS))
KERNEL_OBJS        := $(KERNEL_C_CORE_OBJS) $(KERNEL_ARCH_C_OBJS) $(KERNEL_ARCH_S_OBJS) $(KERNEL_MOD_OBJS)
KERNEL_DEPS        := $(KERNEL_OBJS:.o=.d)

COMP_OBJS      := $(patsubst %,$(OBJ_DIR)/%.o,$(basename $(COMP_C_SRCS)))
LIBC_STR_OBJ   := $(if $(filter 1,$(ENABLE_LIBC)),$(filter $(OBJ_DIR)/lib/libc/src/string.o,$(COMP_OBJS)),)
LIBC_ARCHIVE   := $(if $(LIBC_STR_OBJ),$(BUILD_DIR)/liblibc.a,)
LINK_COMP_OBJS := $(filter-out $(LIBC_STR_OBJ),$(COMP_OBJS))
DEPS           := $(COMP_OBJS:.o=.d) $(KERNEL_DEPS)
APP_OBJECTS    := $(foreach a,$(APPS),$(BUILD_DIR)/apps/$(a)/app_$(a).o)
ifneq ($(strip $(APP_OBJECTS)),)
LINK_APP_OBJS  := -Wl,--whole-archive $(APP_OBJECTS) -Wl,--no-whole-archive
endif

$(KERNEL_ARCH_C_OBJS): $(KERNEL_DIR)/obj/%.o: kernel/%.c $(CFG_INC_DIR)/config.h $(BUILD_DIR)/.build.sig
	@$(call MKDIR_P,$(dir $@))
	@echo "  CC  $<"
	@$(CC) $(HAL_CFLAGS) $(KERNEL_INC_FLAGS) -MMD -MP -c $< -o $@

$(filter-out $(KERNEL_ARCH_C_OBJS),$(KERNEL_C_CORE_OBJS) $(KERNEL_MOD_OBJS)): $(KERNEL_DIR)/obj/%.o: kernel/%.c $(CFG_INC_DIR)/config.h $(BUILD_DIR)/.build.sig
	@$(call MKDIR_P,$(dir $@))
	@echo "  CC  $<"
	@$(CC) $(CFLAGS) $(KERNEL_INC_FLAGS) -MMD -MP -c $< -o $@

$(KERNEL_ARCH_S_OBJS): $(KERNEL_DIR)/obj/%.o: kernel/%.S $(CFG_INC_DIR)/config.h $(BUILD_DIR)/.build.sig
	@$(call MKDIR_P,$(dir $@))
	@echo "  AS  $<"
	@$(AS) $(ASFLAGS) $(KERNEL_INC_FLAGS) -MMD -MP -c $< -o $@

$(KERNEL_LIB): $(KERNEL_OBJS)
	@$(call MKDIR_P,$(dir $@))
	@rm -f $@
	@$(AR) rcs $@ $^

$(OBJ_DIR)/boards/%:    EXTRA_INC := $(BOARD_INC_FLAGS)
$(OBJ_DIR)/os/%:        EXTRA_INC := $(OS_INC_FLAGS)
$(OBJ_DIR)/drivers/%:   EXTRA_INC := $(DRV_INC_FLAGS)
$(OBJ_DIR)/fs/%:        EXTRA_INC := $(FS_INC_FLAGS)
$(OBJ_DIR)/lib/libc/%:  EXTRA_INC := $(LIBC_SELF_INC_FLAGS)
$(OBJ_DIR)/lib/posix/%: EXTRA_INC := $(POSIX_SELF_INC_FLAGS)

$(OBJ_DIR)/lib/libc/src/string.o: lib/libc/src/string.c $(CFG_INC_DIR)/config.h $(BUILD_DIR)/.build.sig
	@$(call MKDIR_P,$(dir $@))
	@echo "  CC  $<"
	@$(CC) $(CFLAGS) -fno-lto $(LIBC_STR_CFLAGS) $(LIBC_SELF_INC_FLAGS) -MMD -MP -c $< -o $@

ifneq ($(LIBC_ARCHIVE),)
$(LIBC_ARCHIVE): $(LIBC_STR_OBJ)
	@$(call MKDIR_P,$(dir $@))
	@rm -f $@
	@$(AR) rcs $@ $^
endif

$(filter-out $(OBJ_DIR)/lib/libc/src/string.o,$(COMP_OBJS)): $(OBJ_DIR)/%.o: %.c $(CFG_INC_DIR)/config.h $(BUILD_DIR)/.build.sig
	@$(call MKDIR_P,$(dir $@))
	@echo "  CC  $<"
	@$(CC) $(CFLAGS) $(EXTRA_INC) -MMD -MP -c $< -o $@

components-build: $(KERNEL_LIB) $(COMP_OBJS) $(LIBC_ARCHIVE)

define APP_RULE
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export TARGET_CC       := $(CC)
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export TARGET_CXX      := $(CXX)
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export TARGET_AS       := $(AS)
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export TARGET_LD       := $(LD)
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export TARGET_AR       := $(AR)
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export TARGET_CFLAGS   := $(CFLAGS)
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export TARGET_CXXFLAGS := $(CXXFLAGS)
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export TARGET_ASFLAGS  := $(ASFLAGS)
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export SDK_FLAGS       := $(APP_INC_FLAGS)
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export APP_OUT         := $(CURDIR)/$(BUILD_DIR)/apps/$(1)
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export APP_OBJECT      := $(CURDIR)/$(BUILD_DIR)/apps/$(1)/app_$(1).o
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export APP_NAME        := $(1)
$(BUILD_DIR)/apps/$(1)/app_$(1).o: export APP_CFLAGS      := $(if $(filter example,$(1)),$(if $(filter 1,$(EXAMPLE_BENCHMARK)),-DEXAMPLE_BENCHMARK=1,$(if $(filter 1,$(EXAMPLE_TESTS)),-DEXAMPLE_TESTS=1,$(if $(filter 1,$(EXAMPLE_QEMU_TESTS)),-DEXAMPLE_QEMU_TESTS=1,))),)
$(BUILD_DIR)/apps/$(1)/app_$(1).o: $(CFG_INC_DIR)/config.h $(BUILD_DIR)/.build.sig $(wildcard os/include/os/*.h kernel/include/kernel/*.h) $(wildcard apps/$(1)/Makefile apps/$(1)/src/*.c apps/$(1)/src/*.cpp apps/$(1)/src/*.h apps/$(1)/src/*.S apps/$(1)/tests/*.c apps/$(1)/tests/*.cpp apps/$(1)/benchmark/*.c apps/$(1)/benchmark/*.h apps/$(1)/benchmark/ports/kokoos/*.c)
	@$(call MKDIR_P,$$(dir $$@))
	@echo "  APP  $(1)"
	@+$(MAKE) --no-print-directory -C apps/$(1)
endef
$(foreach a,$(APPS),$(eval $(call APP_RULE,$(a))))

apps-build: $(APP_OBJECTS)

$(OUT_BIN): $(BUILD_DIR)/.build.sig $(LINK_COMP_OBJS) $(APP_OBJECTS) $(KERNEL_LIB) $(LIBC_ARCHIVE) $(LDS_FILES)
	@echo "  LD  $@"
	@$(CC) $(LDFLAGS) $(LDS_SEARCH_FLAG) $(if $(LDSCRIPT),-T$(LDSCRIPT),) $(LINK_COMP_OBJS) $(LINK_APP_OBJS) $(KERNEL_LIB) $(LIBC_ARCHIVE) $(LDLIBS) -o $@
ifneq ($(CPU_ARCH),host)
	@$(OBJCOPY) -O binary $@ $(BUILD_DIR)/os.bin
endif

-include $(DEPS)
