# Kaps: build and install for the iPod touch 2G (armv6, iOS 4.2.1).
# Setup and usage: docs/wiki/building-and-installing.md.

VERSION := 0.1.0
MIN_IOS := 4.2

# Paths and tools. Override them in toolchain.local.mk (git-ignored) or on the
# command line, for example: make build SDK=/path/to/iPhoneOS5.1.sdk
-include toolchain.local.mk
SDK          ?= tools/sdk/iPhoneOS5.1.sdk
TOOLCHAIN    ?= tools/sdk/toolchain
XCODE_DMG    ?= tools/sdk/Xcode_4.4.1.dmg
IOS_CC       ?= xcrun clang
HOST_CC      ?= cc
LDID         ?= ldid
IPOD         ?= kaps-ipod
# Local port of the USB tunnel the kaps-ipod SSH alias uses. Empty: no tunnel.
TUNNEL_PORT  ?= 2222

# cctools-port, pinned: the ld64 that still links armv6 (docs/adr/0005-armv6-toolchain.md).
CCTOOLS_REPO   := https://github.com/tpoechtrager/cctools-port.git
CCTOOLS_COMMIT := 7c795a0577400813459beed403ac1399197cd9a5
IOS_LD         := $(TOOLCHAIN)/bin/arm-apple-darwin11-ld

BUILD   := build
OBJ     := $(BUILD)/obj
APP     := $(BUILD)/Kaps.app
TWEAK   := $(BUILD)/KapsTweak.dylib
APP_DIR := /var/kaps/Kaps.app

DEFINES     := -DKAPS_VERSION=\"$(VERSION)\"
IOS_CFLAGS  := -target armv6-apple-ios$(MIN_IOS) -isysroot $(SDK) -fno-objc-arc -Os -Wall -Ilib/kaps $(DEFINES) -MMD -MP
IOS_LDFLAGS := -arch armv6 -iphoneos_version_min $(MIN_IOS) -syslibroot $(SDK)
HOST_CFLAGS := -Wall -Werror -Ilib/kaps $(DEFINES)

LIB_SRC   := lib/kaps/version.c
APP_SRC   := app/main.m app/KapsAppDelegate.m $(LIB_SRC)
TWEAK_SRC := tweak/kaps_tweak.c
APP_OBJ   := $(patsubst %,$(OBJ)/ios/%.o,$(APP_SRC))
TWEAK_OBJ := $(patsubst %,$(OBJ)/ios/%.o,$(TWEAK_SRC))

.PHONY: build doctor sdk toolchain test install clean
.DEFAULT_GOAL := build

build: doctor $(APP)/Kaps $(APP)/Info.plist $(TWEAK)

# --- iPod (armv6) -------------------------------------------------------

$(OBJ)/ios/%.o: % Makefile
	mkdir -p $(dir $@)
	$(IOS_CC) $(IOS_CFLAGS) -c $< -o $@

$(APP)/Kaps: $(APP_OBJ)
	mkdir -p $(dir $@)
	$(IOS_LD) $(IOS_LDFLAGS) $(SDK)/usr/lib/crt1.o $^ -lSystem -lobjc \
	  -framework Foundation -framework UIKit -framework CoreGraphics -o $@
	$(LDID) -S $@
	echo "built   $@"

$(APP)/Info.plist: app/Info.plist Makefile
	mkdir -p $(dir $@)
	sed 's/@VERSION@/$(VERSION)/g' $< > $@
	plutil -lint -s $@

$(TWEAK): $(TWEAK_OBJ)
	mkdir -p $(dir $@)
	$(IOS_LD) $(IOS_LDFLAGS) -dylib -install_name /Library/MobileSubstrate/DynamicLibraries/KapsTweak.dylib \
	  $^ -lSystem -o $@
	$(LDID) -S $@
	echo "built   $@"

-include $(APP_OBJ:.o=.d) $(TWEAK_OBJ:.o=.d)

# --- Mac (host tests) ---------------------------------------------------

test: $(BUILD)/host/version_test
	$(BUILD)/host/version_test

$(BUILD)/host/version_test: $(LIB_SRC) lib/kaps/version.h lib/kaps/tests/version_test.c Makefile
	mkdir -p $(dir $@)
	$(HOST_CC) $(HOST_CFLAGS) $(LIB_SRC) lib/kaps/tests/version_test.c -o $@

# --- Install over SSH ---------------------------------------------------

# The system partition is full, so the app lives on the data partition and
# /Applications links to it (docs/adr/0005-armv6-toolchain.md).
install: build
	if [ -n "$(TUNNEL_PORT)" ] && ! nc -z 127.0.0.1 $(TUNNEL_PORT) 2>/dev/null; then \
	  echo "starting USB tunnel on port $(TUNNEL_PORT)"; \
	  (iproxy $(TUNNEL_PORT):22 >/dev/null 2>&1 &); sleep 1; \
	fi
	ssh $(IPOD) 'rm -rf $(APP_DIR) && mkdir -p $(dir $(APP_DIR))'
	scp -O -q -r $(APP) $(IPOD):$(dir $(APP_DIR))
	ssh $(IPOD) 'ln -sfn $(APP_DIR) /Applications/Kaps.app && su mobile -c uicache'
	echo "installed Kaps $(VERSION) on $(IPOD)"

# --- Toolchain setup ----------------------------------------------------

doctor:
	status=0; \
	if [ -f "$(SDK)/usr/lib/libSystem.dylib" ]; then echo "ok      SDK $(SDK)"; \
	else echo "missing SDK $(SDK)"; \
	  echo "        Download Xcode 4.4.1 from https://developer.apple.com/download/all/ (Apple ID needed),"; \
	  echo "        save the .dmg as $(XCODE_DMG), then run: make sdk"; status=1; fi; \
	if [ -x "$(IOS_LD)" ]; then echo "ok      linker $(IOS_LD)"; \
	else echo "missing linker $(IOS_LD)"; echo "        Build it from source: make toolchain"; status=1; fi; \
	if command -v $(firstword $(IOS_CC)) >/dev/null 2>&1; then echo "ok      compiler $(IOS_CC)"; \
	else echo "missing compiler $(IOS_CC)"; echo "        Install Xcode or its Command Line Tools"; status=1; fi; \
	if command -v $(LDID) >/dev/null 2>&1; then echo "ok      signer $(LDID)"; \
	else echo "missing signer $(LDID)"; echo "        brew install ldid"; status=1; fi; \
	exit $$status

sdk:
	test -f "$(XCODE_DMG)" || { echo "missing $(XCODE_DMG): see make doctor"; exit 1; }
	mnt=$$(mktemp -d); \
	hdiutil attach -readonly -nobrowse -noautoopen -mountpoint "$$mnt" "$(XCODE_DMG)" >/dev/null && \
	ditto "$$mnt/Xcode.app/Contents/Developer/Platforms/iPhoneOS.platform/Developer/SDKs/iPhoneOS5.1.sdk" "$(SDK)"; \
	status=$$?; hdiutil detach "$$mnt" -quiet; rmdir "$$mnt"; exit $$status
	echo "extracted $(SDK)"

toolchain:
	mkdir -p $(TOOLCHAIN)/src
	test -d $(TOOLCHAIN)/src/cctools-port || git clone -q $(CCTOOLS_REPO) $(TOOLCHAIN)/src/cctools-port
	cd $(TOOLCHAIN)/src/cctools-port && git fetch -q origin && git checkout -q $(CCTOOLS_COMMIT)
	cd $(TOOLCHAIN)/src/cctools-port/cctools && ./configure -q --prefix="$(abspath $(TOOLCHAIN))" --target=arm-apple-darwin11 \
	  && $(MAKE) -s -j$$(sysctl -n hw.ncpu) && $(MAKE) -s install
	echo "built   $(IOS_LD)"

clean:
	rm -rf $(BUILD)
