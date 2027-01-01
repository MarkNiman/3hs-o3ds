# SPDX-License-Identifier: GPL-3.0-only
# Standalone homebrew build. Requires devkitARM, libctru, 3ds-tools and 3ds-curl.
ifeq ($(strip $(DEVKITPRO)),)
$(error Set DEVKITPRO to your devkitPro installation)
endif
include $(DEVKITPRO)/devkitARM/base_tools

TARGET := 3hs-direct
BUILD := build
PORTLIBS := $(DEVKITPRO)/portlibs/3ds
CTRULIB := $(DEVKITPRO)/libctru
ROMFS := net/romfs
ICON := ../cia_stuff/icon.png

CXXSRC := main.cc qr/scan.cc net/net.cc
CSRC := qr/quirc/decode.c qr/quirc/identify.c qr/quirc/quirc.c qr/quirc/version_db.c
OBJECTS := $(addprefix $(BUILD)/,$(CXXSRC:.cc=.o) $(CSRC:.c=.o))

ARCH := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CPPFLAGS := -D_3DS -D__3DS__ -DCURL_STATICLIB -I../include \
            -isystem $(CTRULIB)/include -isystem $(PORTLIBS)/include -MMD -MP
COMMON := $(ARCH) -O2 -Wall -mword-relocations -ffunction-sections -fdata-sections
CFLAGS := $(COMMON) -std=gnu11
CXXFLAGS := $(COMMON) -std=gnu++17 -Wextra -fno-exceptions -fno-rtti
LDFLAGS := $(ARCH) -specs=3dsx.specs -Wl,--gc-sections,-Map,$(BUILD)/$(TARGET).map \
           -L$(PORTLIBS)/lib -L$(CTRULIB)/lib
LDLIBS := -lcurl -lmbedtls -lmbedx509 -lmbedcrypto -lz -lctru -lm

.DELETE_ON_ERROR:
.PHONY: all clean
all: $(TARGET).3dsx

$(TARGET).3dsx: $(BUILD)/$(TARGET).elf $(BUILD)/$(TARGET).smdh \
                 $(ROMFS)/cacert.pem $(ROMFS)/MPL-2.0.txt Makefile
	3dsxtool $< $@ --smdh=$(BUILD)/$(TARGET).smdh --romfs=$(ROMFS)

$(BUILD)/$(TARGET).smdh: $(ICON) Makefile
	@mkdir -p $(@D)
	smdhtool --create "3hs Direct" "O3DS HTTPS downloader v0.1" "O3DS fork" $< $@

# main.cc owns libctru's __stacksize__ override.
$(BUILD)/$(TARGET).elf: $(OBJECTS) Makefile
	$(CXX) $(LDFLAGS) $(OBJECTS) $(LDLIBS) -o $@

$(BUILD)/%.o: %.cc Makefile
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

$(BUILD)/%.o: %.c Makefile
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

clean:
	rm -rf $(BUILD) $(TARGET).3dsx

-include $(OBJECTS:.o=.d)
