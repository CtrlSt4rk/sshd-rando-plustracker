ifeq ($(strip $(DEVKITPRO)),)
$(error "Please set DEVKITPRO in your environment. export DEVKITPRO=/opt/devkitpro")
endif

TOPDIR ?= $(CURDIR)

include $(DEVKITPRO)/libnx/switch_rules

APP_TITLE       := SSHD Randomizer
APP_AUTHOR      := sshd-rando
APP_VERSION     := 0.1.0

TARGET          := sshd-rando
BUILD           := build
SOURCES         := source
INCLUDES        := include
DATA            := data

ARCH            := -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft
CFLAGS          := -g -Wall -O2 -ffunction-sections -fdata-sections $(ARCH) -D__SWITCH__
CXXFLAGS        := $(CFLAGS) -std=c++23 -fno-rtti -fno-exceptions -fno-unwind-tables -fno-asynchronous-unwind-tables
LDFLAGS         := -specs=$(DEVKITPRO)/libnx/switch.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map) -Wl,--gc-sections
LIBS            := -lnx

# Optional embedded CPython support (from nx-python/switch-libpython portlib).
# Enable with: make WITH_SWITCH_PYTHON=1
ifeq ($(WITH_SWITCH_PYTHON),1)
PYTHON_VERSION  ?= 3.12
PYTHON_PREFIX   ?= $(PORTLIBS_PREFIX)
CFLAGS          += -DWITH_SWITCH_PYTHON -I$(PYTHON_PREFIX)/include/python$(PYTHON_VERSION)
CXXFLAGS        += -DWITH_SWITCH_PYTHON -I$(PYTHON_PREFIX)/include/python$(PYTHON_VERSION)
LIBS            := -lpython$(PYTHON_VERSION) -lm -lz -lnx
endif

# Optional nxdumptool NCA/BKTR auto-extract backend.
# Enable with: make WITH_NXDT=1 NXDT_DIR=/path/to/nxdumptool
ifeq ($(WITH_NXDT),1)
NXDT_DIR        ?= $(TOPDIR)/lib/nxdumptool
CFLAGS          += -DWITH_NXDT -I$(NXDT_DIR)/include
CXXFLAGS        += -DWITH_NXDT -I$(NXDT_DIR)/include
endif

export OUTPUT    := $(TOPDIR)/$(TARGET)
export TOPDIR
export VPATH     := $(foreach dir,$(SOURCES),$(CURDIR)/$(dir)) \
                    $(foreach dir,$(DATA),$(CURDIR)/$(dir))
export DEPSDIR   := $(CURDIR)/$(BUILD)

CFILES           := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
CPPFILES         := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))

export LD        := $(CXX)
export OFILES    := $(CPPFILES:.cpp=.o) $(CFILES:.c=.o)
export INCLUDE   := $(foreach dir,$(INCLUDES),-I$(CURDIR)/$(dir)) \
                    -I$(PORTLIBS_PREFIX)/include \
                    -I$(LIBNX)/include \
                    -I$(CURDIR)/$(BUILD)
export LIBPATHS  := -L$(PORTLIBS_PREFIX)/lib -L$(LIBNX)/lib

.PHONY: $(BUILD) clean all

all: $(BUILD)

$(BUILD):
	@[ -d $@ ] || mkdir -p $@
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile.build

clean:
	@echo clean ...
	@rm -fr $(BUILD) $(TARGET).nro $(TARGET).elf $(TARGET).nacp
