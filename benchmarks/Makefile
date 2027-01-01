# Build the network-only edition with devkitPro 3ds-dev.
ifeq ($(strip $(DEVKITPRO)),)
$(error Set DEVKITPRO or run inside devkitpro/devkitarm)
endif
DEVKITARM ?= $(DEVKITPRO)/devkitARM
CC := $(DEVKITARM)/bin/arm-none-eabi-gcc
TOOLS := $(DEVKITPRO)/tools/bin
CTRU := $(DEVKITPRO)/libctru
ARCH := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
BUILD_ID ?= $(shell git rev-parse --short=12 HEAD 2>/dev/null || echo local)
CPPFLAGS := -Iinclude -isystem $(CTRU)/include -D__3DS__ -DBENCH_BUILD=\"$(BUILD_ID)\"
CFLAGS := $(ARCH) -std=gnu11 -O2 -g -mword-relocations -ffunction-sections -fdata-sections -Wall -Wextra -Werror=implicit-function-declaration
LDFLAGS := $(ARCH) -specs=3dsx.specs -Wl,--gc-sections -L$(CTRU)/lib
LDLIBS := -lctru -lm
OUT := build/o3ds-bench
SOURCES := $(sort $(wildcard source/*.c))

.PHONY: all clean FORCE
all: $(OUT).3dsx

build:
	mkdir -p build

$(OUT).elf: FORCE $(SOURCES) $(wildcard include/*.h) Makefile | build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SOURCES) $(LDFLAGS) $(LDLIBS) -o $@

$(OUT).smdh: Makefile | build
	$(TOOLS)/smdhtool --create "Old 3DS Lab v0.2 Wi-Fi" "LAN throughput and loss" "O3DS port team" $(CTRU)/default_icon.png $@

$(OUT).3dsx: $(OUT).elf $(OUT).smdh
	$(TOOLS)/3dsxtool $< $@ --smdh=$(OUT).smdh

clean:
	rm -f $(OUT).3dsx $(OUT).elf $(OUT).smdh
