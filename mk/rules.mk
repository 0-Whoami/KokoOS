# Non-recursive root compilation with per-module -I isolation, kernel archive, and firmware link.

LIBC_ISYS_FLAG := $(if $(filter-out host,$(CPU_ARCH)),$(if $(filter 1,$(ENABLE_LIBC)),-isystem $(LIBC_INC_DIR),),)
POSIX_INC_FLAG := $(if $(filter 1,$(ENABLE_POSIX)),-isystem $(POSIX_INC_DIR),)

KERNEL_ARCH_INC_FLAG := -Ikernel/arch/$(CPU_ARCH)/include
KERNEL_INC_FLAGS     := -I$(CFG_INC_DIR) -Ikernel/include $(KERNEL_ARCH_INC_FLAG)
BOARD_INC_FLAGS      := -I$(CFG_INC_DIR) -I$(BOARD_INC_DIR) -Ikernel/include $(KERNEL_ARCH_INC_FLAG) -I$(OS_INC_DIR) $(LIBC_ISYS_FLAG)
OS_INC_FLAGS         := -I$(CFG_INC_DIR) -I$(OS_INC_DIR) -Ikernel/include $(KERNEL_ARCH_INC_FLAG) $(LIBC_ISYS_FLAG)
DRV_INC_FLAGS        := -I$(CFG_INC_DIR) -Ikernel/include -I$(OS_INC_DIR) -I$(BOARD_INC_DIR) $(LIBC_ISYS_FLAG)
FS_INC_FLAGS         := -I$(CFG_INC_DIR) -Ikernel/include -I$(OS_INC_DIR) $(LIBC_ISYS_FLAG)
LIBC_SELF_INC_FLAGS  := -I$(CFG_INC_DIR) -I$(LIBC_INC_DIR) -Ikernel/include -I$(OS_INC_DIR)
POSIX_SELF_INC_FLAGS := -I$(CFG_INC_DIR) -I$(POSIX_INC_DIR) -Ikernel/include -I$(OS_INC_DIR) $(LIBC_ISYS_FLAG)
APP_INC_FLAGS        := -I$(CURDIR)/$(CFG_INC_DIR) -I$(CURDIR)/kernel/include -I$(CURDIR)/$(OS_INC_DIR) $(if $(LIBC_ISYS_FLAG),-isystem $(CURDIR)/$(LIBC_INC_DIR),) $(if $(POSIX_INC_FLAG),-isystem $(CURDIR)/$(POSIX_INC_DIR),)
LDS_SEARCH_FLAG      := $(if $(LDSCRIPT),-Lboards/common,)
LDS_FILES            := $(if $(LDSCRIPT),$(LDSCRIPT) boards/common/sections_ro.ld boards/common/sections_bss.ld,)

KERNEL_C_CORE_OBJS := $(patsubst kernel/%.c,$(KERNEL_DIR)/obj/%.o,$(KERNEL_C_CORE_SRCS))
KERNEL_ARCH_C_OBJS := $(patsubst kernel/%.c,$(KERNEL_DIR)/obj/%.o,$(KERNEL_ARCH_C_SRCS))
KERNEL_ARCH_S_OBJS := $(patsubst kernel/%.S,$(KERNEL_DIR)/obj/%.o,$(KERNEL_ARCH_S_SRCS))
KERNEL_MOD_OBJS    := $(patsubst kernel/%.c,$(KERNEL_DIR)/obj/%.o,$(KERNEL_MOD_SRCS))
KERNEL_OBJS        := $(KERNEL_C_CORE_OBJS) $(KERNEL_ARCH_C_OBJS) $(KERNEL_ARCH_S_OBJS) $(KERNEL_MOD_OBJS)
KERNEL_DEPS        := $(KERNEL_OBJS:.o=.d)

COMP_OBJS      := $(patsubst %,$(OBJ_DIR)/%.o,$(basename $(COMP_C_SRCS)))
OS_LIB         := $(OS_BUILD_DIR)/libos.a
LIBC_STR_OBJ   := $(if $(filter 1,$(ENABLE_LIBC)),$(filter $(OBJ_DIR)/lib/libc/src/string.o,$(COMP_OBJS)),)
LIBC_ARCHIVE   := $(if $(LIBC_STR_OBJ),$(OS_BUILD_DIR)/liblibc.a,)
LINK_COMP_OBJS := $(filter-out $(LIBC_STR_OBJ),$(COMP_OBJS))
DEPS           := $(COMP_OBJS:.o=.d) $(KERNEL_DEPS)
APP_OBJECTS    := $(foreach a,$(ALL_APP_IDS),$(APP_OUT_BASE)/apps/$(a)/app_$(a).o)
ifneq ($(strip $(APP_OBJECTS)),)
LINK_APP_OBJS  := -Wl,--whole-archive $(APP_OBJECTS) -Wl,--no-whole-archive
endif

$(KERNEL_ARCH_C_OBJS): $(KERNEL_DIR)/obj/%.o: kernel/%.c $(CFG_INC_DIR)/config.h $(OS_BUILD_DIR)/.build.sig
	@$(call MKDIR_P,$(dir $@))
	@echo "  CC  $<"
	@$(CC) $(HAL_CFLAGS) -frandom-seed=$< $(KERNEL_INC_FLAGS) -MMD -MP -c $< -o $@

$(filter-out $(KERNEL_ARCH_C_OBJS),$(KERNEL_C_CORE_OBJS) $(KERNEL_MOD_OBJS)): $(KERNEL_DIR)/obj/%.o: kernel/%.c $(CFG_INC_DIR)/config.h $(OS_BUILD_DIR)/.build.sig
	@$(call MKDIR_P,$(dir $@))
	@echo "  CC  $<"
	@$(CC) $(CFLAGS) -frandom-seed=$< $(KERNEL_INC_FLAGS) -MMD -MP -c $< -o $@

$(KERNEL_ARCH_S_OBJS): $(KERNEL_DIR)/obj/%.o: kernel/%.S $(CFG_INC_DIR)/config.h $(OS_BUILD_DIR)/.build.sig
	@$(call MKDIR_P,$(dir $@))
	@echo "  AS  $<"
	@$(AS) $(ASFLAGS) $(KERNEL_INC_FLAGS) -MMD -MP -c $< -o $@

$(KERNEL_LIB): $(KERNEL_OBJS)
	@$(call MKDIR_P,$(dir $@))
	@rm -f $@
	@$(AR) rcs $@ $^

$(OS_LIB): $(OS_BUILD_DIR)/.build.sig $(COMP_OBJS)
	@$(call MKDIR_P,$(dir $@))
	@rm -f $@
	@$(AR) rcs $@ $(COMP_OBJS)

$(OBJ_DIR)/boards/%:    EXTRA_INC := $(BOARD_INC_FLAGS)
$(OBJ_DIR)/os/%:        EXTRA_INC := $(OS_INC_FLAGS)
$(OBJ_DIR)/drivers/%:   EXTRA_INC := $(DRV_INC_FLAGS)
$(OBJ_DIR)/fs/%:        EXTRA_INC := $(FS_INC_FLAGS)
$(OBJ_DIR)/lib/libc/%:  EXTRA_INC := $(LIBC_SELF_INC_FLAGS)
$(OBJ_DIR)/lib/posix/%: EXTRA_INC := $(POSIX_SELF_INC_FLAGS)

$(OBJ_DIR)/lib/libc/src/string.o: lib/libc/src/string.c $(CFG_INC_DIR)/config.h $(OS_BUILD_DIR)/.build.sig
	@$(call MKDIR_P,$(dir $@))
	@echo "  CC  $<"
	@$(CC) $(CFLAGS) -fno-lto -frandom-seed=$< $(LIBC_STR_CFLAGS) $(LIBC_SELF_INC_FLAGS) -MMD -MP -c $< -o $@

ifneq ($(LIBC_ARCHIVE),)
$(LIBC_ARCHIVE): $(LIBC_STR_OBJ)
	@$(call MKDIR_P,$(dir $@))
	@rm -f $@
	@$(AR) rcs $@ $^
endif

$(filter-out $(OBJ_DIR)/lib/libc/src/string.o,$(COMP_OBJS)): $(OBJ_DIR)/%.o: %.c $(CFG_INC_DIR)/config.h $(OS_BUILD_DIR)/.build.sig
	@$(call MKDIR_P,$(dir $@))
	@echo "  CC  $<"
	@$(CC) $(CFLAGS) -frandom-seed=$< $(EXTRA_INC) -MMD -MP -c $< -o $@

components-build: $(KERNEL_LIB) $(COMP_OBJS) $(LIBC_ARCHIVE)

# --- Direct declarative app.mk build rules (zero sub-make; strict per-app -I isolation) ---
define APP_MANIFEST_RULE
_AD_$(1)     := $(abspath $(APP_DIR_$(1)))
_AO_$(1)     := $(abspath $(APP_OUT_BASE)/apps/$(1))
_AC_SRCS_$(1):= $(filter %.c,$(APP_SRCS_$(1)))
_AX_SRCS_$(1):= $(filter %.cpp,$(APP_SRCS_$(1)))
_AS_SRCS_$(1):= $(filter %.S,$(APP_SRCS_$(1)))
_AC_OBJS_$(1):= $$(patsubst %.c,$$(_AO_$(1))/%.c.o,$$(_AC_SRCS_$(1)))
_AX_OBJS_$(1):= $$(patsubst %.cpp,$$(_AO_$(1))/%.cpp.o,$$(_AX_SRCS_$(1)))
_AS_OBJS_$(1):= $$(patsubst %.S,$$(_AO_$(1))/%.S.o,$$(_AS_SRCS_$(1)))
_A_OBJS_$(1) := $$(_AC_OBJS_$(1)) $$(_AX_OBJS_$(1)) $$(_AS_OBJS_$(1))

_A_LIBC_$(1)  := $(if $(filter-out host,$(CPU_ARCH)),$(if $(filter 1,$(ENABLE_LIBC)),$(if $(filter libc,$(APP_REQUIRES_$(1))),-isystem $(LIBC_INC_DIR),),),)
_A_POSIX_$(1) := $(if $(filter 1,$(ENABLE_POSIX)),$(if $(filter posix,$(APP_REQUIRES_$(1))),-isystem $(POSIX_INC_DIR),),)
_A_INC_$(1)   := -I$(CFG_INC_DIR) -Ikernel/include -I$(OS_INC_DIR) $$(_A_LIBC_$(1)) $$(_A_POSIX_$(1))
_A_LINK_$(1)  := build/.app_src_$(APP_NAME_$(1))
_A_PMAP_$(1)   = -ffile-prefix-map=$$(_A_LINK_$(1))=.
_A_SIG_$(1)    = $$(APP_CFLAGS_$(1))|$$(APP_CPPFLAGS_$(1))|$$(CC)|$$(CXX)|$$(AS)|$$(AR)|$$(CFLAGS)|$$(CXXFLAGS)|$$(ASFLAGS)|$$(_A_INC_$(1))

ifneq ($(strip $(DO_CONFIG_SYNC)),)
_A_PREV_$(1) := $$(if $$(wildcard $$(_AO_$(1))/.app-flags),$$(file < $$(_AO_$(1))/.app-flags),)
ifneq ($$(_A_SIG_$(1)),$$(_A_PREV_$(1)))
$$(shell mkdir -p $$(_AO_$(1)))
$$(file >$$(_AO_$(1))/.app-flags,$$(_A_SIG_$(1)))
endif
endif

$$(_AO_$(1))/.app-flags:
	@$(call MKDIR_P,$$(dir $$@))
	@printf '%s\n' '$$(_A_SIG_$(1))' > $$@

# Relative source symlink under build/ keeps cwd at OS root and paths identical for byte-identical LTO ELFs.
$$(_AO_$(1))/.src-link:
	@$(call MKDIR_P,build $$(_AO_$(1)))
	@ln -sfn $$(_AD_$(1)) $$(_A_LINK_$(1))
	@touch $$@

$$(_AC_OBJS_$(1)): $$(_AO_$(1))/%.c.o: $$(_AD_$(1))/%.c $(CFG_INC_DIR)/config.h $(OS_BUILD_DIR)/.build.sig $$(_AO_$(1))/.app-flags $$(_AO_$(1))/.src-link
	@$(call MKDIR_P,$$(dir $$@))
	@echo "  CC  $(1)/$$*.c"
	@$(CC) $(CFLAGS) $$(_A_PMAP_$(1)) -frandom-seed=$(APP_NAME_$(1))/$$*.c $$(APP_CFLAGS_$(1)) -MMD -MP -MF $$(@:.o=.d).tmp $$(_A_INC_$(1)) -c $$(_A_LINK_$(1))/$$*.c -o $$@ && sed 's|$$(_A_LINK_$(1))/|$$(_AD_$(1))/|g' $$(@:.o=.d).tmp > $$(@:.o=.d) && rm -f $$(@:.o=.d).tmp

$$(_AX_OBJS_$(1)): $$(_AO_$(1))/%.cpp.o: $$(_AD_$(1))/%.cpp $(CFG_INC_DIR)/config.h $(OS_BUILD_DIR)/.build.sig $$(_AO_$(1))/.app-flags $$(_AO_$(1))/.src-link
	@$(call MKDIR_P,$$(dir $$@))
	@echo "  CXX $(1)/$$*.cpp"
	@$(CXX) $(CXXFLAGS) $$(_A_PMAP_$(1)) -frandom-seed=$(APP_NAME_$(1))/$$*.cpp $$(APP_CFLAGS_$(1)) $$(APP_CPPFLAGS_$(1)) -MMD -MP -MF $$(@:.o=.d).tmp $$(_A_INC_$(1)) -c $$(_A_LINK_$(1))/$$*.cpp -o $$@ && sed 's|$$(_A_LINK_$(1))/|$$(_AD_$(1))/|g' $$(@:.o=.d).tmp > $$(@:.o=.d) && rm -f $$(@:.o=.d).tmp

$$(_AS_OBJS_$(1)): $$(_AO_$(1))/%.S.o: $$(_AD_$(1))/%.S $(CFG_INC_DIR)/config.h $(OS_BUILD_DIR)/.build.sig $$(_AO_$(1))/.app-flags $$(_AO_$(1))/.src-link
	@$(call MKDIR_P,$$(dir $$@))
	@echo "  AS  $(1)/$$*.S"
	@$(AS) $(ASFLAGS) $(if $(filter clang,$(TOOLCHAIN)),-fdebug-prefix-map=,-Wa,--debug-prefix-map=)$$(_A_LINK_$(1))=. -MMD -MP -MF $$(@:.o=.d).tmp $$(_A_INC_$(1)) -c $$(_A_LINK_$(1))/$$*.S -o $$@ && sed 's|$$(_A_LINK_$(1))/|$$(_AD_$(1))/|g' $$(@:.o=.d).tmp > $$(@:.o=.d) && rm -f $$(@:.o=.d).tmp

# Thin archive preserves LTO bitcode without ld -r; link wraps APP_OBJECTS with --whole-archive.
$(APP_OUT_BASE)/apps/$(1)/app_$(1).o: $$(_A_OBJS_$(1))
	@$(call MKDIR_P,$$(dir $$@))
	@rm -f $$@
	@$(AR) rcsT $$@ $$(_A_OBJS_$(1))

DEPS += $$(_A_OBJS_$(1):.o=.d)
endef

# --- Legacy Makefile-only app fallback ---
define APP_LEGACY_RULE
$(APP_OUT_BASE)/apps/$(1)/app_$(1).o: export TARGET_CC       := $(CC)
$(APP_OUT_BASE)/apps/$(1)/app_$(1).o: export TARGET_CXX      := $(CXX)
$(APP_OUT_BASE)/apps/$(1)/app_$(1).o: export TARGET_AS       := $(AS)
$(APP_OUT_BASE)/apps/$(1)/app_$(1).o: export TARGET_LD       := $(LD)
$(APP_OUT_BASE)/apps/$(1)/app_$(1).o: export TARGET_AR       := $(AR)
$(APP_OUT_BASE)/apps/$(1)/app_$(1).o: export TARGET_CFLAGS   := $(CFLAGS)
$(APP_OUT_BASE)/apps/$(1)/app_$(1).o: export TARGET_CXXFLAGS := $(CXXFLAGS)
$(APP_OUT_BASE)/apps/$(1)/app_$(1).o: export TARGET_ASFLAGS  := $(ASFLAGS)
$(APP_OUT_BASE)/apps/$(1)/app_$(1).o: export SDK_FLAGS       := $(APP_INC_FLAGS)
$(APP_OUT_BASE)/apps/$(1)/app_$(1).o: export APP_OUT         := $(abspath $(APP_OUT_BASE)/apps/$(1))
$(APP_OUT_BASE)/apps/$(1)/app_$(1).o: export APP_OBJECT      := $(abspath $(APP_OUT_BASE)/apps/$(1)/app_$(1).o)
$(APP_OUT_BASE)/apps/$(1)/app_$(1).o: export APP_NAME        := $(1)
$(APP_OUT_BASE)/apps/$(1)/app_$(1).o: export APP_CFLAGS      := $(if $(filter example,$(1)),$(if $(filter 1,$(EXAMPLE_BENCHMARK)),-DEXAMPLE_BENCHMARK=1,$(if $(filter 1,$(EXAMPLE_TESTS)),-DEXAMPLE_TESTS=1,$(if $(filter 1,$(EXAMPLE_QEMU_TESTS)),-DEXAMPLE_QEMU_TESTS=1,))),)
$(APP_OUT_BASE)/apps/$(1)/app_$(1).o: $(CFG_INC_DIR)/config.h $(OS_BUILD_DIR)/.build.sig $(wildcard os/include/os/*.h kernel/include/kernel/*.h) $(wildcard apps/$(1)/Makefile apps/$(1)/src/*.c apps/$(1)/src/*.cpp apps/$(1)/src/*.h apps/$(1)/src/*.S apps/$(1)/tests/*.c apps/$(1)/tests/*.cpp apps/$(1)/benchmark/*.c apps/$(1)/benchmark/*.h apps/$(1)/benchmark/ports/kokoos/*.c)
	@$(call MKDIR_P,$$(dir $$@))
	@echo "  APP  $(1)"
	@+$(MAKE) --no-print-directory -C apps/$(1)
endef

$(foreach a,$(ALL_APP_IDS),$(if $(filter 1,$(APP_HAS_MANIFEST_$(a))),$(eval $(call APP_MANIFEST_RULE,$(a))),$(eval $(call APP_LEGACY_RULE,$(a)))))

apps-build: $(APP_OBJECTS)

$(OUT_BIN): $(OS_BUILD_DIR)/.build.sig $(LINK_COMP_OBJS) $(APP_OBJECTS) $(KERNEL_LIB) $(LIBC_ARCHIVE) $(LDS_FILES)
	@$(call MKDIR_P,$(dir $@))
	@echo "  LD  $@"
	@$(CC) $(LDFLAGS) -frandom-seed=$(notdir $@) $(LDS_SEARCH_FLAG) $(if $(LDSCRIPT),-T$(LDSCRIPT),) $(LINK_COMP_OBJS) $(LINK_APP_OBJS) $(KERNEL_LIB) $(LIBC_ARCHIVE) $(LDLIBS) -o $@
ifneq ($(CPU_ARCH),host)
	@$(OBJCOPY) -O binary $@ $(dir $@)os.bin
endif

-include $(DEPS)
