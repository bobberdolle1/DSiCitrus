#---------------------------------------------------------------------------------
# DSiCitrus Makefile
#---------------------------------------------------------------------------------
.SUFFIXES:

ifeq ($(strip $(DEVKITPRO)),)
$(error "Please set DEVKITPRO in your environment. export DEVKITPRO=<path to>devkitPro")
endif

ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment. export DEVKITARM=<path to>devkitARM")
endif

PREFIX   := $(DEVKITARM)/bin/arm-none-eabi-
CC       := $(PREFIX)gcc
CXX      := $(PREFIX)g++
LD       := $(PREFIX)gcc
NDSTOOL  := $(DEVKITPRO)/tools/bin/ndstool

TARGET   := DSiCitrus
BUILD    := build
SOURCES  := source
INCLUDES := include

ARCH     := -march=armv5te -mtune=arm946e-s -fomit-frame-pointer -ffast-math -mthumb -mthumb-interwork

CFLAGS   := $(ARCH) -g -Wall -O2 -D__NDS__ -DARM9 \
            -I$(DEVKITPRO)/libnds/include \
            -I$(DEVKITPRO)/calico/include \
            -I$(CURDIR)/include

LDFLAGS  := -specs=$(DEVKITPRO)/calico/share/ds9.specs \
            -g $(ARCH) \
            -L$(DEVKITPRO)/libnds/lib \
            -L$(DEVKITPRO)/calico/lib \
            -lnds9 -lcalico_ds9

ARM7_BIN := $(DEVKITPRO)/calico/bin/ds7_sphynx.elf

CFILES   := $(wildcard $(SOURCES)/*.c)
OBJS     := $(patsubst $(SOURCES)/%.c, $(BUILD)/%.o, $(CFILES))

.PHONY: all clean

all: $(TARGET).nds

$(TARGET).nds: $(BUILD)/$(TARGET).elf
	@echo "Building NDS ROM: $@"
	$(NDSTOOL) -c $@ -9 $< -7 $(ARM7_BIN) -h 0x200 -g DSI0 00 "$(TARGET)" -b icon.bmp "$(TARGET);LCD De-Yellowing;Vyacguru / libnds"

$(BUILD)/$(TARGET).elf: $(OBJS)
	@echo "Linking ELF: $@"
	$(LD) $^ $(LDFLAGS) -o $@

$(BUILD)/%.o: $(SOURCES)/%.c
	@mkdir -p $(BUILD)
	@echo "Compiling C: $<"
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	@rm -rf $(BUILD) $(TARGET).nds $(TARGET).elf
