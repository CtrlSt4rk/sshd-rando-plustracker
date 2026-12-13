ifeq ($(strip $(DEVKITPRO)),)
$(error "Please set DEVKITPRO in your environment. export DEVKITPRO=/opt/devkitpro")
endif

TOPDIR ?= $(CURDIR)

include $(DEVKITPRO)/libnx/switch_rules

APP_TITLE       := SSHD Tracker
APP_AUTHOR      := sshd-rando
APP_VERSION     := 0.1.0

TARGET          := sshd-tracker
BUILD           := build
SOURCES         := source
INCLUDES        := include
DATA            := data

LIBULTRAHAND_DIR ?= $(TOPDIR)/lib/libultrahand
ifeq ($(wildcard $(LIBULTRAHAND_DIR)/ultrahand.mk),)
$(error "libultrahand not found at $(LIBULTRAHAND_DIR). Clone https://github.com/ppkantorski/libultrahand into switch_overlay/lib/libultrahand")
endif
include $(LIBULTRAHAND_DIR)/ultrahand.mk

ARCH            := -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft
CFLAGS          := -g -Wall -O3 -ffunction-sections -fdata-sections $(ARCH) -D__SWITCH__
CXXFLAGS        := $(CFLAGS) -std=c++23 -fno-exceptions -fno-rtti -fno-unwind-tables -fno-asynchronous-unwind-tables -ffast-math
ASFLAGS         := -g $(ARCH)
LDFLAGS         := -specs=$(DEVKITPRO)/libnx/switch.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map) -Wl,--gc-sections -Wl,--as-needed

LIBS            := -lcurl -lz -lminizip -lmbedtls -lmbedx509 -lmbedcrypto -lnx

export OUTPUT    := $(TOPDIR)/$(TARGET)
export TOPDIR
export VPATH     := $(foreach dir,$(SOURCES),$(CURDIR)/$(dir)) \
                    $(foreach dir,$(DATA),$(CURDIR)/$(dir))

export DEPSDIR   := $(CURDIR)/$(BUILD)

CFILES           := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
CPPFILES         := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))
SFILES           := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.s)))

export LD        := $(CXX)
export OFILES    := $(CPPFILES:.cpp=.o) $(CFILES:.c=.o) $(SFILES:.s=.o)
export INCLUDE   := $(foreach dir,$(INCLUDES),-I$(CURDIR)/$(dir)) \
                    $(foreach dir,$(LIBDIRS),-I$(dir)/include) \
                    -I$(CURDIR)/$(BUILD)

export LIBPATHS  := $(foreach dir,$(LIBDIRS),-L$(dir)/lib)

.PHONY: $(BUILD) clean all

all: $(BUILD)

$(BUILD):
	@[ -d $@ ] || mkdir -p $@
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile.build

clean:
	@echo clean ...
	@rm -fr $(BUILD) $(TARGET).ovl $(TARGET).elf $(TARGET).nacp
