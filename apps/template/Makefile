APP_NAME   ?= $(notdir $(CURDIR))
STANDALONE ?= 1

C_SRCS   := $(shell find src -type f -name '*.c' 2>/dev/null)
CPP_SRCS := $(shell find src -type f -name '*.cpp' 2>/dev/null)
ASM_SRCS := $(shell find src -type f -name '*.S' 2>/dev/null)

ifeq ($(STANDALONE),0)
# Integrated OS build
CC       := $(TARGET_CC)
CXX      := $(TARGET_CXX)
AS       := $(TARGET_AS)
AR       := $(TARGET_AR)
INC_FLAG := $(if $(SDK_FLAGS),$(SDK_FLAGS),-I$(SDK_INCLUDE))
OUT_DIR  := $(APP_OUT)

OBJS := $(patsubst %.c,$(OUT_DIR)/%.o,$(C_SRCS)) \
        $(patsubst %.cpp,$(OUT_DIR)/%.o,$(CPP_SRCS)) \
        $(patsubst %.S,$(OUT_DIR)/%.o,$(ASM_SRCS))

.PHONY: all clean
all: $(APP_ARCHIVE)

$(OUT_DIR)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(TARGET_CFLAGS) -MMD -MP $(INC_FLAG) -c $< -o $@

$(OUT_DIR)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(TARGET_CXXFLAGS) -MMD -MP $(INC_FLAG) -c $< -o $@

$(OUT_DIR)/%.o: %.S
	@mkdir -p $(dir $@)
	$(AS) $(TARGET_ASFLAGS) -MMD -MP $(INC_FLAG) -c $< -o $@

$(APP_ARCHIVE): $(OBJS)
	@mkdir -p $(dir $@)
	@rm -f $@
	$(AR) rcs $@ $^

clean:
	rm -rf $(OUT_DIR)

-include $(OBJS:.o=.d)
else
# Standalone host build (after cloning template independently)
CC       ?= gcc
CXX      ?= g++
AS       ?= gcc
CFLAGS   ?= -std=c2x -O2 -Wall -Wextra -Werror
CXXFLAGS ?= -std=c++2b -O2 -Wall -Wextra -Werror -fno-exceptions -fno-rtti
INC_DIR  ?= sdk/include
OUT_DIR  := build

OBJS := $(patsubst %.c,$(OUT_DIR)/%.o,$(C_SRCS)) \
        $(patsubst %.cpp,$(OUT_DIR)/%.o,$(CPP_SRCS)) \
        $(patsubst %.S,$(OUT_DIR)/%.o,$(ASM_SRCS)) \
        $(OUT_DIR)/standalone.o

.PHONY: all run clean
all: $(OUT_DIR)/$(APP_NAME)

$(OUT_DIR)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -MMD -MP -I$(INC_DIR) -c $< -o $@

$(OUT_DIR)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -MMD -MP -I$(INC_DIR) -c $< -o $@

$(OUT_DIR)/%.o: %.S
	@mkdir -p $(dir $@)
	$(AS) -x assembler-with-cpp -MMD -MP -I$(INC_DIR) -c $< -o $@

$(OUT_DIR)/standalone.o: sdk/standalone.c
	@mkdir -p $(dir $@)
	$(CC) -std=c2x -O2 -Wall -Wextra -Werror -c $< -o $@

$(OUT_DIR)/$(APP_NAME): $(OBJS)
	$(CC) $^ -o $@

run: all
	./$(OUT_DIR)/$(APP_NAME)

clean:
	rm -rf $(OUT_DIR)

-include $(OBJS:.o=.d)
endif
