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
# DEV=1 builds in developer aids such as the screenshot listener. Leave it off
# for everyday installs.
DEV          ?= 0

# cctools-port, pinned: the ld64 that still links armv6 (docs/adr/0005-armv6-toolchain.md).
CCTOOLS_REPO   := https://github.com/tpoechtrager/cctools-port.git
CCTOOLS_COMMIT := 7c795a0577400813459beed403ac1399197cd9a5
IOS_LD         := $(TOOLCHAIN)/bin/arm-apple-darwin11-ld

# DEV=1 builds go to their own folder, so the two kinds never mix.
BUILD   ?= $(if $(filter 1,$(DEV)),build/dev,build)
OBJ     := $(BUILD)/obj
APP     := $(BUILD)/Kaps.app
TWEAK   := $(BUILD)/KapsTweak.dylib
FILTER  := $(BUILD)/KapsTweak.plist
NOTIFY  := $(BUILD)/kaps-notify
APP_DIR := /var/kaps/Kaps.app
# The tweak also lives on the data partition; Substrate's folder links to it.
TWEAK_DIR     := /var/kaps/tweak
SUBSTRATE_DIR := /Library/MobileSubstrate/DynamicLibraries

DEFINES     := -DKAPS_VERSION=\"$(VERSION)\"
DEV_FLAGS   := $(if $(filter 1,$(DEV)),-DKAPS_DEV)
IOS_CFLAGS  := -target armv6-apple-ios$(MIN_IOS) -isysroot $(SDK) -fno-objc-arc -Os -Wall -Ilib/kaps $(DEFINES) $(DEV_FLAGS) -MMD -MP
IOS_LDFLAGS := -arch armv6 -iphoneos_version_min $(MIN_IOS) -syslibroot $(SDK)
HOST_CFLAGS := -Wall -Werror -Ilib/kaps $(DEFINES)

LIB_MODULES := version redirect nav slots clock power brightness
LIB_SRC     := $(patsubst %,lib/kaps/%.c,$(LIB_MODULES))
HOST_TESTS  := $(patsubst %,$(BUILD)/host/%_test,$(LIB_MODULES))
APP_SRC   := app/main.m app/KapsAppDelegate.m app/KapsShellController.m app/KapsHomeView.m \
             app/KapsPlaceholderView.m app/KapsAppPages.m app/KapsSystemController.m \
             app/KapsSettingsController.m app/KapsPowerController.m app/KapsPower.m \
             app/KapsLightSensor.m app/KapsScreenshot.m $(LIB_SRC)
TWEAK_SRC := tweak/KapsTweak.m lib/kaps/redirect.c
APP_OBJ   := $(patsubst %,$(OBJ)/ios/%.o,$(APP_SRC))
TWEAK_OBJ := $(patsubst %,$(OBJ)/ios/%.o,$(TWEAK_SRC))
NOTIFY_OBJ := $(OBJ)/ios/tools/kaps-notify/kaps-notify.c.o

.PHONY: build doctor sdk toolchain test install uninstall screenshot clean dev-marker
.DEFAULT_GOAL := build

build: doctor $(APP)/Kaps dev-marker $(APP)/Info.plist $(APP)/Wallpaper.png $(TWEAK) $(FILTER) $(NOTIFY)

# --- iPod (armv6) -------------------------------------------------------

# A DEV=1 bundle carries a DevTools file, so make screenshot can tell what is installed.
dev-marker: $(APP)/Kaps
	if [ "$(DEV)" = 1 ]; then touch $(APP)/DevTools; else rm -f $(APP)/DevTools; fi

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

$(APP)/Wallpaper.png: app/Wallpaper.png
	mkdir -p $(dir $@)
	cp $< $@

$(TWEAK): $(TWEAK_OBJ)
	mkdir -p $(dir $@)
	$(IOS_LD) $(IOS_LDFLAGS) -dylib -install_name $(SUBSTRATE_DIR)/KapsTweak.dylib \
	  $^ -lSystem -lobjc -framework Foundation -framework CoreFoundation -framework UIKit -o $@
	$(LDID) -S $@
	echo "built   $@"

$(NOTIFY): $(NOTIFY_OBJ)
	mkdir -p $(dir $@)
	$(IOS_LD) $(IOS_LDFLAGS) $(SDK)/usr/lib/crt1.o $^ -lSystem -o $@
	$(LDID) -S $@
	echo "built   $@"

$(FILTER): tweak/KapsTweak.plist
	mkdir -p $(dir $@)
	plutil -lint -s $<
	cp $< $@

-include $(APP_OBJ:.o=.d) $(TWEAK_OBJ:.o=.d) $(NOTIFY_OBJ:.o=.d)

# --- Mac (host tests) ---------------------------------------------------

# Each library module has a test in lib/kaps/tests/<module>_test.c.
test: $(HOST_TESTS)
	@status=0; for t in $(HOST_TESTS); do $$t || status=1; done; exit $$status

$(BUILD)/host/%_test: lib/kaps/%.c lib/kaps/%.h lib/kaps/tests/%_test.c lib/kaps/tests/check.h Makefile
	mkdir -p $(dir $@)
	$(HOST_CC) $(HOST_CFLAGS) lib/kaps/$*.c lib/kaps/tests/$*_test.c -o $@

# --- Install over SSH ---------------------------------------------------

# The system partition is full, so the app lives on the data partition and
# /Applications links to it (docs/adr/0005-armv6-toolchain.md).
install: build
	if [ -n "$(TUNNEL_PORT)" ] && ! nc -z 127.0.0.1 $(TUNNEL_PORT) 2>/dev/null; then \
	  echo "starting USB tunnel on port $(TUNNEL_PORT)"; \
	  (iproxy $(TUNNEL_PORT):22 >/dev/null 2>&1 &); sleep 1; \
	fi
	ssh $(IPOD) 'rm -rf $(APP_DIR) $(TWEAK_DIR) && mkdir -p $(dir $(APP_DIR)) $(TWEAK_DIR)'
	scp -O -q -r $(APP) $(IPOD):$(dir $(APP_DIR))
	scp -O -q $(TWEAK) $(FILTER) $(IPOD):$(TWEAK_DIR)/
	ssh $(IPOD) 'mkdir -p /var/kaps/bin' && scp -O -q $(NOTIFY) $(IPOD):/var/kaps/bin/
	ssh $(IPOD) 'ln -sfn $(APP_DIR) /Applications/Kaps.app && \
	  ln -sfn $(TWEAK_DIR)/KapsTweak.dylib $(SUBSTRATE_DIR)/KapsTweak.dylib && \
	  ln -sfn $(TWEAK_DIR)/KapsTweak.plist $(SUBSTRATE_DIR)/KapsTweak.plist && \
	  su mobile -c uicache && sbreload'
	echo "installed Kaps $(VERSION) on $(IPOD); SpringBoard restarted"

# Asks Kaps (which must be in front, from make install DEV=1) for a screenshot
# and copies it to build/. The picture stays out of the USB-shared Media folder.
screenshot:
	ssh $(IPOD) 'test -f /var/kaps/Kaps.app/DevTools' || \
	  { echo "Kaps on the iPod has no screenshot listener: run make install DEV=1 first"; exit 1; }
	ssh $(IPOD) '/var/kaps/bin/kaps-notify dev.kaps.screenshot && sleep 2'
	mkdir -p $(BUILD)
	scp -O -q $(IPOD):/var/mobile/Library/Caches/kaps-screenshot.png $(BUILD)/screenshot.png
	echo "saved   $(BUILD)/screenshot.png"

# Removes Kaps and its tweak from the iPod and restarts SpringBoard to stock.
uninstall:
	ssh $(IPOD) 'rm -f $(SUBSTRATE_DIR)/KapsTweak.dylib $(SUBSTRATE_DIR)/KapsTweak.plist /Applications/Kaps.app && \
	  rm -rf /var/kaps && su mobile -c uicache && sbreload'
	echo "removed Kaps from $(IPOD)"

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
