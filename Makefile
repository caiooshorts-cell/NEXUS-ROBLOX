# NEXUS STREMIO - native PS4 application, packaged with OpenOrbis.
TITLE       := NEXUS STREMIO
VERSION     := 0.31
TITLE_ID    := NXST00001
CONTENT_ID  := IV0000-NXST00001_00-NEXUSSTREMIO0001

LIBS        := -lc -lkernel -lc++ -lSceUserService -lSceVideoOut -lSceAudioOut -lScePad -lSceSysmodule -lSceNet -lSceSsl -lSceHttp -lSceAvPlayer -lSDL2 -lm
TOOLCHAIN   := $(OO_PS4_TOOLCHAIN)
PROJDIR     := $(shell basename $(CURDIR))
INTDIR      := $(PROJDIR)/x64/Debug
CDIR        := linux
CC          := clang
LD          := ld.lld
CFILES      := $(wildcard src/*.c)
OBJS        := $(patsubst src/%.c,$(INTDIR)/%.o,$(CFILES))

CFLAGS      := --target=x86_64-pc-freebsd12-elf -O2 -fPIC -funwind-tables -c -isysroot $(TOOLCHAIN) -isystem $(TOOLCHAIN)/include
LDFLAGS     := -m elf_x86_64 -pie --script $(TOOLCHAIN)/link.x --eh-frame-hdr -L$(TOOLCHAIN)/lib $(LIBS) $(TOOLCHAIN)/lib/crt1.o

.PHONY: all clean check
all: check $(CONTENT_ID).pkg

check:
	@test -n "$(OO_PS4_TOOLCHAIN)" || (echo "OO_PS4_TOOLCHAIN nao definido"; exit 1)
	@test -x "$(TOOLCHAIN)/bin/linux/create-fself" || (echo "OpenOrbis Toolchain Linux nao encontrado"; exit 1)
	@test -f "$(TOOLCHAIN)/bin/linux/PkgTool.Core" || (echo "PkgTool.Core nao encontrado"; exit 1)

$(INTDIR):
	mkdir -p $(INTDIR)

$(INTDIR)/%.o: src/%.c | $(INTDIR)
	$(CC) $(CFLAGS) -o $@ $<

eboot.bin: $(OBJS)
	$(LD) $(INTDIR)/*.o -o $(INTDIR)/$(PROJDIR).elf $(LDFLAGS)
	$(TOOLCHAIN)/bin/linux/create-fself -in=$(INTDIR)/$(PROJDIR).elf -out=$(INTDIR)/$(PROJDIR).oelf --eboot "eboot.bin" --paid 0x3800000000000011

sce_sys/param.sfo: Makefile
	mkdir -p sce_sys
	$(TOOLCHAIN)/bin/linux/PkgTool.Core sfo_new $@
	$(TOOLCHAIN)/bin/linux/PkgTool.Core sfo_setentry $@ APP_TYPE --type Integer --maxsize 4 --value 1
	$(TOOLCHAIN)/bin/linux/PkgTool.Core sfo_setentry $@ APP_VER --type Utf8 --maxsize 8 --value '$(VERSION)'
	$(TOOLCHAIN)/bin/linux/PkgTool.Core sfo_setentry $@ ATTRIBUTE --type Integer --maxsize 4 --value 0
	$(TOOLCHAIN)/bin/linux/PkgTool.Core sfo_setentry $@ CATEGORY --type Utf8 --maxsize 4 --value 'gd'
	$(TOOLCHAIN)/bin/linux/PkgTool.Core sfo_setentry $@ CONTENT_ID --type Utf8 --maxsize 48 --value '$(CONTENT_ID)'
	$(TOOLCHAIN)/bin/linux/PkgTool.Core sfo_setentry $@ DOWNLOAD_DATA_SIZE --type Integer --maxsize 4 --value 0
	$(TOOLCHAIN)/bin/linux/PkgTool.Core sfo_setentry $@ SYSTEM_VER --type Integer --maxsize 4 --value 0
	$(TOOLCHAIN)/bin/linux/PkgTool.Core sfo_setentry $@ TITLE --type Utf8 --maxsize 128 --value '$(TITLE)'
	$(TOOLCHAIN)/bin/linux/PkgTool.Core sfo_setentry $@ TITLE_ID --type Utf8 --maxsize 12 --value '$(TITLE_ID)'
	$(TOOLCHAIN)/bin/linux/PkgTool.Core sfo_setentry $@ VERSION --type Utf8 --maxsize 8 --value '$(VERSION)'

RUNTIME_FILES := sce_sys/about/right.sprx sce_module/libc.prx sce_module/libSceFios2.prx

pkg.gp4: eboot.bin sce_sys/param.sfo sce_sys/icon0.png $(RUNTIME_FILES)
	$(TOOLCHAIN)/bin/linux/create-gp4 -out $@ --content-id=$(CONTENT_ID) --files "$^"

$(CONTENT_ID).pkg: pkg.gp4
	$(TOOLCHAIN)/bin/linux/PkgTool.Core pkg_build $< .

clean:
	rm -rf $(PROJDIR)/x64 eboot.bin pkg.gp4 $(CONTENT_ID).pkg sce_sys/param.sfo
