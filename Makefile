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

# Mbed TLS with TF-PSA-Crypto, and the Mozilla CA bundle as curl publishes it,
# pinned by version and checksum (docs/adr/0007-modern-tls-with-mbed-tls.md).
# `make vendor` fetches them into tools/vendor/, which git ignores.
VENDOR           ?= tools/vendor
MBEDTLS_VERSION  := 4.1.2
MBEDTLS_SHA256   := 392215e5e4846df04e2f4c4516079303bd73edde837d8f3e68fb4d4d7ddf0126
MBEDTLS_URL      := https://github.com/Mbed-TLS/mbedtls/releases/download/mbedtls-$(MBEDTLS_VERSION)/mbedtls-$(MBEDTLS_VERSION).tar.bz2
MBEDTLS          := $(VENDOR)/mbedtls-$(MBEDTLS_VERSION)
CA_BUNDLE_DATE   := 2026-12-03
CA_BUNDLE_TIME   := 1796256000
CA_BUNDLE_SHA256 := e356a5219f234da64b8589947e3a6f1ed9fc0906358c8d354d804bf3c0ff2f12
CA_BUNDLE_URL    := https://curl.se/ca/cacert-$(CA_BUNDLE_DATE).pem
CA_BUNDLE        := $(VENDOR)/cacert-$(CA_BUNDLE_DATE).pem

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

DEFINES     := -DKAPS_VERSION=\"$(VERSION)\" -DKAPS_CA_BUNDLE_TIME=$(CA_BUNDLE_TIME)
DEV_FLAGS   := $(if $(filter 1,$(DEV)),-DKAPS_DEV)
# Mbed TLS's public headers and Kaps's changes to its configuration.
MBED_FLAGS  := -I$(MBEDTLS)/include -I$(MBEDTLS)/tf-psa-crypto/include \
               -I$(MBEDTLS)/tf-psa-crypto/drivers/builtin/include -Ilib/mbedtls-config \
               -DMBEDTLS_USER_CONFIG_FILE=\"kaps_mbedtls_config.h\" \
               -DTF_PSA_CRYPTO_USER_CONFIG_FILE=\"kaps_crypto_config.h\"
# The folders Mbed TLS's own sources include from, as its Makefiles list them.
MBED_T      := $(MBEDTLS)/tf-psa-crypto
MBED_PRIVATE := -I$(MBEDTLS)/library -I$(MBED_T)/core -I$(MBED_T)/drivers/builtin/src -I$(MBED_T)/dispatch \
               -I$(MBED_T)/extras -I$(MBED_T)/platform -I$(MBED_T)/utilities \
               -I$(MBED_T)/drivers/everest/include -I$(MBED_T)/drivers/everest/include/tf-psa-crypto/private/everest \
               -I$(MBED_T)/drivers/everest/include/tf-psa-crypto/private/everest/kremlib \
               -I$(MBED_T)/drivers/p256-m -I$(MBED_T)/drivers/p256-m/p256-m/include \
               -I$(MBED_T)/drivers/p256-m/p256-m/include/p256-m -I$(MBED_T)/drivers/p256-m/p256-m_driver_interface
IOS_ARCH    := -target armv6-apple-ios$(MIN_IOS) -isysroot $(SDK) -Os
IOS_CFLAGS  := $(IOS_ARCH) -fno-objc-arc -Wall -Ilib/kaps $(DEFINES) $(DEV_FLAGS) $(MBED_FLAGS) -MMD -MP
# armv6 has no divide instruction: libgcc_s.1 (in the iPod's shared cache)
# supplies __udivsi3 and friends, as older Xcode linked it.
IOS_LDFLAGS := -arch armv6 -iphoneos_version_min $(MIN_IOS) -syslibroot $(SDK)
HOST_CFLAGS := -Wall -Werror -Ilib/kaps $(DEFINES) $(MBED_FLAGS)

LIB_MODULES := version redirect nav slots clock power brightness \
               buf json url neterr http tls https config services \
               weather_codes weather openmeteo forecast_text wallpapers city_scene \
               chat_queue chat_protocol chat_store \
               mqtt websocket summon mqtt_session \
               solar_dial world_clock meetings
LIB_SRC     := $(patsubst %,lib/kaps/%.c,$(LIB_MODULES))
HOST_TESTS  := $(patsubst %,$(BUILD)/host/%_test,$(LIB_MODULES))

# Mbed TLS's sources, listed once it has been fetched. The list is a makefile
# that make builds (fetching Mbed TLS first) and then reads, for the goals that
# compile code.
MBED_LIST := $(BUILD)/mbedtls-sources.mk
ifneq ($(filter build test install reload all $(BUILD)/%,$(or $(MAKECMDGOALS),build)),)
-include $(MBED_LIST)
endif
MBED_IOS_OBJ  := $(patsubst %,$(OBJ)/ios/mbedtls/%.o,$(MBED_SRC))
MBED_HOST_OBJ := $(patsubst %,$(BUILD)/host/mbedtls/%.o,$(MBED_SRC))
HOST_LIBS     := $(BUILD)/host/libkaps.a $(BUILD)/host/libmbed.a
FETCH         := $(BUILD)/kaps-fetch
APP_SRC   := app/main.m app/KapsAppDelegate.m app/KapsShellController.m app/KapsHomeView.m \
             app/KapsPlaceholderView.m app/KapsAppPages.m app/KapsSystemController.m \
             app/KapsSettingsController.m app/KapsPowerController.m app/KapsPower.m \
             app/KapsLightSensor.m app/KapsScreenshot.m app/KapsServices.m app/KapsHTTPS.m \
             app/KapsNetworkService.m app/KapsNetworkController.m app/KapsWeatherService.m \
             app/KapsWeatherController.m app/KapsChatService.m app/KapsChatView.m \
             app/KapsSummonService.m app/KapsSummonLink.m app/KapsSummonView.m \
             app/KapsGlanceService.m app/KapsGlanceView.m app/KapsSolarDialView.m app/KapsCityPicker.m \
             app/KapsMeetingView.m \
             app/KapsWallpapers.m app/KapsCityWallpaper.m $(LIB_SRC)
# Each wallpaper's own pictures, copied into the app as they are.
WALLPAPER_FILES := $(shell find app/wallpapers -type f 2>/dev/null)
APP_WALLPAPERS  := $(patsubst app/%,$(APP)/%,$(WALLPAPER_FILES))
# The Glance page's pictures, copied the same way.
GLANCE_FILES := $(shell find app/glance -type f 2>/dev/null)
APP_GLANCE   := $(patsubst app/%,$(APP)/%,$(GLANCE_FILES))
FETCH_SRC := tools/kaps-fetch/kaps-fetch.c $(LIB_SRC)
TWEAK_SRC := tweak/KapsTweak.m lib/kaps/redirect.c
APP_OBJ   := $(patsubst %,$(OBJ)/ios/%.o,$(APP_SRC))
TWEAK_OBJ := $(patsubst %,$(OBJ)/ios/%.o,$(TWEAK_SRC))
NOTIFY_OBJ := $(OBJ)/ios/tools/kaps-notify/kaps-notify.c.o
FETCH_OBJ  := $(patsubst %,$(OBJ)/ios/%.o,$(FETCH_SRC))

.PHONY: build doctor sdk toolchain vendor test install reload uninstall screenshot clean dev-marker companion-test companion-install
.DEFAULT_GOAL := build

build: vendor doctor $(APP)/Kaps dev-marker $(APP)/Info.plist $(APP)/Icon.png $(APP)/Wallpaper.png $(APP_WALLPAPERS) $(APP_GLANCE) $(APP)/cacert.pem $(TWEAK) $(FILTER) \
       $(NOTIFY) $(FETCH)

# --- iPod (armv6) -------------------------------------------------------

# A DEV=1 bundle carries a DevTools file, so make screenshot can tell what is installed.
dev-marker: $(APP)/Kaps
	if [ "$(DEV)" = 1 ]; then touch $(APP)/DevTools; else rm -f $(APP)/DevTools; fi

$(OBJ)/ios/%.o: % Makefile
	mkdir -p $(dir $@)
	$(IOS_CC) $(IOS_CFLAGS) -c $< -o $@

# Mbed TLS's own sources, compiled with its include folders and without our warnings.
$(OBJ)/ios/mbedtls/%.o: $(MBEDTLS)/% $(MBED_LIST)
	mkdir -p $(dir $@)
	$(IOS_CC) $(IOS_ARCH) $(MBED_FLAGS) $(MBED_PRIVATE) -c $< -o $@

$(APP)/Kaps: $(APP_OBJ) $(MBED_IOS_OBJ)
	mkdir -p $(dir $@)
	$(IOS_LD) $(IOS_LDFLAGS) $(SDK)/usr/lib/crt1.o $^ -lSystem -lgcc_s.1 -lobjc \
	  -framework Foundation -framework UIKit -framework CoreGraphics -framework QuartzCore -framework OpenGLES -o $@
	$(LDID) -S $@
	echo "built   $@"

$(APP)/wallpapers/%: app/wallpapers/%
	mkdir -p $(dir $@)
	cp $< $@

$(APP)/glance/%: app/glance/%
	mkdir -p $(dir $@)
	cp $< $@

$(APP)/Info.plist: app/Info.plist Makefile
	mkdir -p $(dir $@)
	sed 's/@VERSION@/$(VERSION)/g' $< > $@
	plutil -lint -s $@

# The home screen icon: the logo from assets/logo.png at 57 pixels.
$(APP)/Icon.png: app/Icon.png
	mkdir -p $(dir $@)
	cp $< $@

$(APP)/Wallpaper.png: app/Wallpaper.png
	mkdir -p $(dir $@)
	cp $< $@

$(APP)/cacert.pem: $(CA_BUNDLE)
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

# kaps-fetch: one HTTPS request from the command line, for checking TLS on the iPod over SSH.
$(FETCH): $(FETCH_OBJ) $(MBED_IOS_OBJ)
	mkdir -p $(dir $@)
	$(IOS_LD) $(IOS_LDFLAGS) $(SDK)/usr/lib/crt1.o $^ -lSystem -lgcc_s.1 -o $@
	$(LDID) -S $@
	echo "built   $@"

$(FILTER): tweak/KapsTweak.plist
	mkdir -p $(dir $@)
	plutil -lint -s $<
	cp $< $@

-include $(APP_OBJ:.o=.d) $(TWEAK_OBJ:.o=.d) $(NOTIFY_OBJ:.o=.d) $(FETCH_OBJ:.o=.d)

# --- Mac (host tests) ---------------------------------------------------

# Each library module has a test in lib/kaps/tests/<module>_test.c. Tests link
# the whole library and Mbed TLS, both built for the Mac. tools/net/ runs the
# host kaps-fetch against local TLS servers.
test: $(HOST_TESTS) $(BUILD)/host/kaps-fetch $(BUILD)/host/kaps-mqtt
	@status=0; for t in $(HOST_TESTS); do $$t || status=1; done; exit $$status

$(BUILD)/host/obj/%.o: % Makefile
	mkdir -p $(dir $@)
	$(HOST_CC) $(HOST_CFLAGS) -MMD -MP -c $< -o $@

$(BUILD)/host/mbedtls/%.o: $(MBEDTLS)/% $(MBED_LIST)
	mkdir -p $(dir $@)
	$(HOST_CC) -Os $(MBED_FLAGS) $(MBED_PRIVATE) -c $< -o $@

$(BUILD)/host/libkaps.a: $(patsubst %,$(BUILD)/host/obj/%.o,$(LIB_SRC))
	rm -f $@ && ar crs $@ $^

$(BUILD)/host/libmbed.a: $(MBED_HOST_OBJ)
	rm -f $@ && ar crs $@ $^

$(BUILD)/host/%_test: lib/kaps/tests/%_test.c lib/kaps/tests/check.h $(HOST_LIBS) $(CA_BUNDLE)
	mkdir -p $(dir $@)
	$(HOST_CC) $(HOST_CFLAGS) -DKAPS_TEST_CA=\"$(CA_BUNDLE)\" $< $(HOST_LIBS) -o $@

$(BUILD)/host/kaps-fetch: $(BUILD)/host/obj/tools/kaps-fetch/kaps-fetch.c.o $(HOST_LIBS)
	$(HOST_CC) $^ -o $@

# Drives one broker connection from the command line, for tools/net/mqtt.test.mjs.
$(BUILD)/host/kaps-mqtt: $(BUILD)/host/obj/tools/net/kaps-mqtt.c.o $(HOST_LIBS)
	$(HOST_CC) $^ -o $@

-include $(patsubst %,$(BUILD)/host/obj/%.d,$(LIB_SRC) tools/net/kaps-mqtt.c tools/kaps-fetch/kaps-fetch.c)

# --- The phone app (companion/) -----------------------------------------

# Gradle needs a JDK: JAVA_HOME if it is set, else the one in Android Studio.
JAVA_HOME ?= /Applications/Android Studio.app/Contents/jbr/Contents/Home
companion-test:
	cd companion && JAVA_HOME="$(JAVA_HOME)" ./gradlew -q testDebugUnitTest

# Builds the app and puts it on the Android phone connected over USB.
companion-install:
	cd companion && JAVA_HOME="$(JAVA_HOME)" ./gradlew -q installDebug

# --- Third-party sources ------------------------------------------------

vendor: $(MBEDTLS)/.verified $(CA_BUNDLE)

$(MBEDTLS)/.verified:
	mkdir -p $(VENDOR)
	curl -fsSL -o $(VENDOR)/mbedtls-$(MBEDTLS_VERSION).tar.bz2 $(MBEDTLS_URL)
	echo "$(MBEDTLS_SHA256)  $(VENDOR)/mbedtls-$(MBEDTLS_VERSION).tar.bz2" | shasum -a 256 -c -s || \
	  { echo "Mbed TLS $(MBEDTLS_VERSION) does not match its pinned checksum"; rm -f $(VENDOR)/mbedtls-$(MBEDTLS_VERSION).tar.bz2; exit 1; }
	rm -rf $(MBEDTLS) && tar -xjf $(VENDOR)/mbedtls-$(MBEDTLS_VERSION).tar.bz2 -C $(VENDOR)
	rm -f $(VENDOR)/mbedtls-$(MBEDTLS_VERSION).tar.bz2
	touch $@
	echo "fetched Mbed TLS $(MBEDTLS_VERSION)"

$(CA_BUNDLE):
	mkdir -p $(VENDOR)
	curl -fsSL -o $@.part $(CA_BUNDLE_URL)
	echo "$(CA_BUNDLE_SHA256)  $@.part" | shasum -a 256 -c -s || \
	  { echo "the CA bundle does not match its pinned checksum"; rm -f $@.part; exit 1; }
	mv $@.part $@
	echo "fetched CA bundle $(CA_BUNDLE_DATE)"

# The source list Mbed TLS's own Makefiles build, minus the server-only and
# test parts that the configuration turns off anyway.
$(MBED_LIST): $(MBEDTLS)/.verified Makefile
	mkdir -p $(dir $@)
	cd $(MBEDTLS) && printf 'MBED_SRC := %s\n' "$$(ls library/*.c tf-psa-crypto/core/*.c \
	  tf-psa-crypto/drivers/builtin/src/*.c tf-psa-crypto/extras/*.c tf-psa-crypto/platform/*.c \
	  tf-psa-crypto/utilities/*.c tf-psa-crypto/drivers/everest/library/x25519.c \
	  tf-psa-crypto/drivers/everest/library/Hacl_Curve25519_joined.c \
	  tf-psa-crypto/drivers/p256-m/p256-m_driver_entrypoints.c tf-psa-crypto/drivers/p256-m/p256-m/p256-m.c | tr '\n' ' ')" \
	  > $(abspath $@)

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
	ssh $(IPOD) 'mkdir -p /var/kaps/bin' && scp -O -q $(NOTIFY) $(FETCH) $(IPOD):/var/kaps/bin/
	ssh $(IPOD) 'ln -sfn $(APP_DIR) /Applications/Kaps.app && \
	  ln -sfn $(TWEAK_DIR)/KapsTweak.dylib $(SUBSTRATE_DIR)/KapsTweak.dylib && \
	  ln -sfn $(TWEAK_DIR)/KapsTweak.plist $(SUBSTRATE_DIR)/KapsTweak.plist && \
	  su mobile -c uicache && sbreload'
	echo "installed Kaps $(VERSION) on $(IPOD); SpringBoard restarted"

# Puts a new build of the app on the iPod and brings it back to the front
# without restarting SpringBoard, so the iPod stays unlocked. It needs a
# developer tweak already installed (make install DEV=1), which listens for
# dev.kaps.open. Use make install when the tweak or Info.plist changed.
reload: build
	ssh $(IPOD) 'test -f /var/kaps/Kaps.app/DevTools' || \
	  { echo "Kaps on the iPod is not a developer build: run make install DEV=1 first"; exit 1; }
	ssh $(IPOD) 'killall Kaps 2>/dev/null; rm -rf $(APP_DIR)'
	scp -O -q -r $(APP) $(IPOD):$(dir $(APP_DIR))
	scp -O -q $(NOTIFY) $(IPOD):/var/kaps/bin/
	ssh $(IPOD) '/var/kaps/bin/kaps-notify dev.kaps.open'
	echo "reloaded Kaps $(VERSION) on $(IPOD)"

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
	if [ -f "$(MBEDTLS)/.verified" ] && [ -f "$(CA_BUNDLE)" ]; then echo "ok      Mbed TLS $(MBEDTLS_VERSION) and CA bundle $(CA_BUNDLE_DATE)"; \
	else echo "missing Mbed TLS $(MBEDTLS_VERSION) or CA bundle $(CA_BUNDLE_DATE) in $(VENDOR)"; \
	  echo "        Fetch them (pinned by checksum): make vendor"; status=1; fi; \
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
