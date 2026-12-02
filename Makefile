.DEFAULT_GOAL := all
ifeq ($(strip $(DEVKITPRO)),)
$(error DEVKITPRO is not set; install devkitPro switch-dev)
endif
include $(DEVKITPRO)/libnx/switch_rules
GPU ?= 0
ifeq ($(GPU),1)
TARGET := FogNX-GPU
BUILD := build-gpu
DEFINES := -DFOG_GPU=1
else
TARGET := FogNX
BUILD := build
endif
SOURCES := source
APP_TITLE := $(TARGET)
APP_AUTHOR := FogNX contributors
APP_VERSION := 0.5.0
ARCH := -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE
CFLAGS = -g -Wall -Wextra -O2 -ffunction-sections -MMD -MP $(ARCH) $(DEFINES) $(INCLUDE)
LDFLAGS = -specs=$(DEVKITPRO)/libnx/switch.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map)
LIBS := -lnx -lm
LIBDIRS := $(PORTLIBS) $(LIBNX)
ifeq ($(GPU),1)
SDL_CONFIG := $(DEVKITPRO)/portlibs/switch/bin/sdl2-config
CFLAGS += $(shell $(SDL_CONFIG) --cflags)
LIBS := $(shell $(SDL_CONFIG) --static-libs) -lnx -lm
endif
ifneq ($(BUILD),$(notdir $(CURDIR)))
export OUTPUT := $(CURDIR)/$(TARGET)
export VPATH := $(foreach dir,$(SOURCES),$(CURDIR)/$(dir))
export DEPSDIR := $(CURDIR)/$(BUILD)
CFILES := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
export OFILES := $(CFILES:.c=.o)
export INCLUDE := $(foreach dir,$(LIBDIRS),-I$(dir)/include) -I$(CURDIR)/source
export LIBPATHS := $(foreach dir,$(LIBDIRS),-L$(dir)/lib)
export LD := $(CC)
export NROFLAGS := --nacp=$(CURDIR)/$(TARGET).nacp
export PROJECT_MAKEFILE := $(CURDIR)/Makefile
.PHONY: all $(BUILD) clean
all: $(BUILD)
$(BUILD):
	@mkdir -p $@
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile GPU=$(GPU)
clean:
	rm -rf build build-gpu FogNX*.nro FogNX*.nacp FogNX*.elf
else
all: $(OUTPUT).nro
$(OUTPUT).nro: $(OUTPUT).elf $(OUTPUT).nacp
$(OUTPUT).elf: $(OFILES)
$(OFILES): $(PROJECT_MAKEFILE)
$(OUTPUT).nacp: $(PROJECT_MAKEFILE)
	nacptool --create "$(APP_TITLE)" "$(APP_AUTHOR)" "$(APP_VERSION)" $@
-include $(DEPSDIR)/*.d
endif
