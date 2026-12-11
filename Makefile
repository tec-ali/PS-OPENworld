# PS4 build (OpenOrbis toolchain).
#   export OO_PS4_TOOLCHAIN=/path/to/OpenOrbisSDK
#   make
# Produces IV0000-OPWB00001_00-OPENWORLDBROWSER.pkg

TITLE       := OpenWorld Browser
VERSION := 01.10
TITLE_ID    := OPWB00001
CONTENT_ID  := IV0000-OPWB00001_00-OPENWORLDBROWSER

TOOLCHAIN   := $(OO_PS4_TOOLCHAIN)
BUILD       := build
PKGDIR      := $(BUILD)/pkg

UNAME_S     := $(shell uname -s)
ifeq ($(UNAME_S),Darwin)
CXX         := /usr/local/opt/llvm/bin/clang++
LD          := /usr/local/opt/llvm/bin/ld.lld
CDIR        := macos
else
CXX         := clang++
LD          := ld.lld
CDIR        := linux
endif
TOOLS       := $(TOOLCHAIN)/bin/$(CDIR)
PKGTOOL     := DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1 $(TOOLS)/PkgTool.Core
# Only used with SDKs that have no create-fself (see eboot.bin rule).
MAKE_FSELF  ?= python3 $(TOOLCHAIN)/scripts/make_fself.py

LIBS        := -lc -lkernel -lc++ -lSDL2 -lSceVideoOut -lSceAudioOut -lScePad -lSceUserService \
               -lSceSysmodule -lSceFreeType -lSceNet -lSceSsl -lSceHttp -lSceImeDialog \
               -lSceCommonDialog -lSceSystemService

CXXFLAGS    := --target=x86_64-pc-freebsd12-elf -fPIC -funwind-tables -std=gnu++17 -O2 -D__PS4__ \
               -isysroot $(TOOLCHAIN) -isystem $(TOOLCHAIN)/include/c++/v1 -isystem $(TOOLCHAIN)/include \
               -Wno-unused-command-line-argument
LDFLAGS     := -m elf_x86_64 -pie --script $(TOOLCHAIN)/link.x --eh-frame-hdr -L$(TOOLCHAIN)/lib

SRCS        := $(filter-out src/platform_pc.cpp,$(wildcard src/*.cpp))
OBJS        := $(patsubst src/%.cpp,$(BUILD)/obj/%.o,$(SRCS))

ASSETS      := $(wildcard assets/fonts/*)
PKG_FILES   := eboot.bin sce_sys/param.sfo sce_sys/icon0.png sce_sys/pic0.png sce_sys/pic1.png \
               sce_sys/about/right.sprx sce_module/libc.prx sce_module/libSceFios2.prx $(ASSETS)

.PHONY: all clean check-toolchain

all: check-toolchain $(CONTENT_ID).pkg

check-toolchain:
	@test -n "$(TOOLCHAIN)" || (echo "Set OO_PS4_TOOLCHAIN to the OpenOrbis SDK directory" && false)

$(BUILD)/obj/%.o: src/%.cpp $(wildcard src/*.h)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(BUILD)/openworld.elf: $(OBJS)
	$(LD) $(OBJS) -o $@ $(LDFLAGS) $(LIBS) $(TOOLCHAIN)/lib/crt1.o

# Newer SDK releases ship create-fself, older ones (e.g. the Docker image)
# ship create-eboot + scripts/make_fself.py.
$(PKGDIR)/eboot.bin: $(BUILD)/openworld.elf
	@mkdir -p $(PKGDIR)
	if [ -x $(TOOLS)/create-fself ]; then \
		$(TOOLS)/create-fself -in=$< -out=$(BUILD)/openworld.oelf --eboot $@ --paid 0x3800000000000011; \
	else \
		$(TOOLS)/create-eboot -in=$< -out=$(BUILD)/openworld.oelf --paid 0x3800000000000011 && \
		$(MAKE_FSELF) --paid 0x3800000000000011 $(BUILD)/openworld.oelf $@; \
	fi

$(PKGDIR)/sce_sys/param.sfo: Makefile
	@mkdir -p $(dir $@)
	rm -f $@
	$(PKGTOOL) sfo_new $@
	$(PKGTOOL) sfo_setentry $@ APP_TYPE --type Integer --maxsize 4 --value 1
	$(PKGTOOL) sfo_setentry $@ APP_VER --type Utf8 --maxsize 8 --value '$(VERSION)'
	$(PKGTOOL) sfo_setentry $@ ATTRIBUTE --type Integer --maxsize 4 --value 0
	$(PKGTOOL) sfo_setentry $@ CATEGORY --type Utf8 --maxsize 4 --value 'gd'
	$(PKGTOOL) sfo_setentry $@ CONTENT_ID --type Utf8 --maxsize 48 --value '$(CONTENT_ID)'
	$(PKGTOOL) sfo_setentry $@ DOWNLOAD_DATA_SIZE --type Integer --maxsize 4 --value 0
	$(PKGTOOL) sfo_setentry $@ SYSTEM_VER --type Integer --maxsize 4 --value 0
	$(PKGTOOL) sfo_setentry $@ TITLE --type Utf8 --maxsize 128 --value '$(TITLE)'
	$(PKGTOOL) sfo_setentry $@ TITLE_ID --type Utf8 --maxsize 12 --value '$(TITLE_ID)'
	$(PKGTOOL) sfo_setentry $@ VERSION --type Utf8 --maxsize 8 --value '$(VERSION)'

$(PKGDIR)/sce_sys/%.png: sce_sys/%.png
	@mkdir -p $(dir $@)
	cp $< $@

$(PKGDIR)/sce_sys/about/right.sprx:
	@mkdir -p $(dir $@)
	cp $(TOOLCHAIN)/bin/data/right.sprx $@

$(PKGDIR)/sce_module/%.prx:
	@mkdir -p $(dir $@)
	cp $(TOOLCHAIN)/bin/data/modules/$*.prx $@

$(PKGDIR)/assets/%: assets/%
	@mkdir -p $(dir $@)
	cp $< $@

$(PKGDIR)/pkg.gp4: $(addprefix $(PKGDIR)/,$(PKG_FILES)) tools/make_gp4.py
	python3 tools/make_gp4.py $(CONTENT_ID) $@ $(PKG_FILES)

$(CONTENT_ID).pkg: $(PKGDIR)/pkg.gp4
	cd $(PKGDIR) && $(PKGTOOL) pkg_build pkg.gp4 $(CURDIR)

clean:
	rm -rf $(BUILD) $(CONTENT_ID).pkg
