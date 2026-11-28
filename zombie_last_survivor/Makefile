TARGET = zombie_last_survivor

OBJS = \
	src/main.o \
	src/core/time.o \
	src/psp/callbacks.o \
	src/psp/vram.o \
	src/psp/input.o \
	src/psp/save_system.o \
	src/audio/audio_system.o \
	src/graphics/mesh_builder.o \
	src/graphics/renderer3d.o \
	src/physics/collision.o \
	src/world/items.o \
	src/world/world_map.o \
	src/game/game_engine.o

INCDIR = include
CFLAGS = -O2 -G0 -Wall -Wextra -ffast-math -fsingle-precision-constant
CXXFLAGS = $(CFLAGS) -std=c++17 -fno-exceptions -fno-rtti
ASFLAGS = $(CFLAGS)

LIBDIR =
LDFLAGS =
LIBS = -lpspgum -lpspgu -lpspaudio -lpspctrl -lpsprtc -lpsppower -lstdc++ -lm

BUILD_PRX = 1
PSP_FW_VERSION = 660
EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = ZOMBIE: LAST SURVIVOR

PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak

# ============================================================================
# Target Pembuatan File ISO PSP (.iso) untuk PPSSPP & PSP CFW
# ============================================================================
ISO_DIR = build/iso_root
ISO_SYSDIR = $(ISO_DIR)/PSP_GAME/SYSDIR
ISO_OUT = build/zombie_last_survivor.iso
DISC_ID = ZLSU00001

.PHONY: iso clean-iso

iso: $(TARGET).prx
	@mkdir -p $(ISO_SYSDIR)
	@echo "[ISO] Menyalin EBOOT.BIN & BOOT.BIN..."
	@cp $(TARGET).prx $(ISO_SYSDIR)/EBOOT.BIN
	@cp $(TARGET).prx $(ISO_SYSDIR)/BOOT.BIN
	@echo "[ISO] Membuat PARAM.SFO (UMD Game)..."
	@if command -v mksfoex >/dev/null 2>&1; then \
		mksfoex -s CATEGORY=UG -s DISC_ID=$(DISC_ID) -s DISC_VERSION=1.00 -s PSP_SYSTEM_VER=6.60 "ZOMBIE: LAST SURVIVOR" $(ISO_DIR)/PSP_GAME/PARAM.SFO; \
	else \
		mksfo "ZOMBIE: LAST SURVIVOR" $(ISO_DIR)/PSP_GAME/PARAM.SFO; \
	fi
	@echo "[ISO] Membuat UMD_DATA.BIN..."
	@printf 'ZLSU-00001|0000000000000000|0001|G' > $(ISO_DIR)/UMD_DATA.BIN
	@truncate -s 96 $(ISO_DIR)/UMD_DATA.BIN
	@echo "[ISO] Membangun $(ISO_OUT)..."
	@if command -v mkisofs >/dev/null 2>&1; then \
		mkisofs -iso-level 4 -xa -A "PSP GAME" -V "$(DISC_ID)" -sysid "PSP GAME" -volset "$(DISC_ID)" -p "PSPSDK" -publisher "ZOMBIE LAST SURVIVOR" -o $(ISO_OUT) $(ISO_DIR); \
	elif command -v genisoimage >/dev/null 2>&1; then \
		genisoimage -iso-level 4 -xa -A "PSP GAME" -V "$(DISC_ID)" -sysid "PSP GAME" -volset "$(DISC_ID)" -p "PSPSDK" -publisher "ZOMBIE LAST SURVIVOR" -o $(ISO_OUT) $(ISO_DIR); \
	elif command -v xorriso >/dev/null 2>&1; then \
		xorriso -as mkisofs -iso-level 4 -A "PSP GAME" -V "$(DISC_ID)" -sysid "PSP GAME" -o $(ISO_OUT) $(ISO_DIR); \
	else \
		echo "ERROR: mkisofs, genisoimage, atau xorriso tidak ditemukan!"; exit 1; \
	fi
	@echo "[ISO] Selesai: $(ISO_OUT)"

clean-iso:
	rm -rf build
