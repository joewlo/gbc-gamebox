GBDK_HOME ?= $(HOME)/.local/gbdk
LCC       := $(GBDK_HOME)/bin/lcc
ROMUSAGE  := $(GBDK_HOME)/bin/romusage
PYTHON    := $(HOME)/.local/playtest/bin/python

BUILD_DIR := build
ROM       := $(BUILD_DIR)/lumina.gbc

# 512 KB (32 banks) Unified 6-in-1 GBC ROM:
#   -Wm-yc      = Game Boy Color native (8.388 MHz double-speed + vivid CGB palettes)
#   -Wm-yt0x1B  = MBC5+RAM+BATTERY (8 KB battery SRAM partitioned across all 3 suites)
#   -Wm-yo32    = 512 KB ROM (32 banks: 0 core, 1..7 Gamebox, 8..14 Rally 60, 15..22 Bad Blood)
#   -Wm-ya1     = 8 KB SRAM (0xA000 Gamebox, 0xA400 Rally 60, 0xA600 Bad Blood)
CFLAGS_BASE  := -Wa-l
CFLAGS_SPEED := -Wa-l -Wf--opt-code-speed
CFLAGS_SIZE  := -Wa-l -Wf--opt-code-size
LDFLAGS      := -Wl-m -Wl-j -Wm-yc -Wm-yn"JOESBOX" -Wm-yt0x1B -Wm-yo32 -Wm-ya1

GEN_FILES := src/tiles.h src/tiles_data.c src/songs.h src/songs_data.c

# Hot 60fps engines compiled for maximum speed
SPEED_SRCS := \
	src/render.c \
	src/rally/r60_rally.c \
	src/rally/r60_render.c \
	src/badblood/bb_engine3d.c \
	src/badblood/bb_sprites.c \
	src/badblood/bb_raster.c \
	src/badblood/bb_player.c

# Bank 0 core, menus, puzzle logic & data banks compiled compactly
SIZE_SRCS := \
	src/main.c \
	src/bank0.c \
	src/game.c \
	src/tetris.c \
	src/g2048.c \
	src/columns.c \
	src/audio.c \
	src/sram.c \
	src/tiles_data.c \
	src/songs_data.c \
	src/rally/r60_bank0.c \
	src/rally/r60_audio.c \
	src/rally/r60_sram.c \
	src/rally/r60_main.c \
	src/rally/r60_assets_common.c \
	src/rally/r60_stage0_data.c \
	src/rally/r60_stage1_data.c \
	src/rally/r60_stage2_data.c \
	src/rally/r60_tracks_data.c \
	src/rally/r60_cars_data.c \
	src/badblood/bb_main.c \
	src/badblood/bb_vram_loader.c \
	src/badblood/bb_trail_data.c \
	src/badblood/bb_hud.c \
	src/badblood/bb_audio.c \
	src/badblood/bb_sram.c \
	src/badblood/bb_screens.c \
	src/badblood/bb_gfx_palettes.c \
	src/badblood/bb_gfx_road.c \
	src/badblood/bb_gfx_sprites.c \
	src/badblood/bb_gfx_title.c

ASM_SRCS := \
	src/master_isr.s \
	src/rally/r60_raster_asm.s \
	src/badblood/bb_raster_isr.s

OBJS := \
	$(patsubst src/%.c,$(BUILD_DIR)/%.o,$(SPEED_SRCS)) \
	$(patsubst src/%.c,$(BUILD_DIR)/%.o,$(SIZE_SRCS)) \
	$(patsubst src/%.s,$(BUILD_DIR)/%.o,$(ASM_SRCS))

HDRS := $(wildcard src/*.h src/rally/*.h src/badblood/*.h)

.PHONY: all assets clean test play chromatic

all: $(ROM)

assets: $(GEN_FILES)

src/tiles.h src/tiles_data.c: tools/gen_assets.py
	python3 tools/gen_assets.py

src/songs.h src/songs_data.c: tools/gen_songs.py
	python3 tools/gen_songs.py

$(patsubst src/%.c,$(BUILD_DIR)/%.o,$(SPEED_SRCS)): $(BUILD_DIR)/%.o: src/%.c $(HDRS)
	@mkdir -p $(dir $@)
	$(LCC) $(CFLAGS_SPEED) -c -o $@ $<

$(patsubst src/%.c,$(BUILD_DIR)/%.o,$(SIZE_SRCS)): $(BUILD_DIR)/%.o: src/%.c $(HDRS)
	@mkdir -p $(dir $@)
	$(LCC) $(CFLAGS_SIZE) -c -o $@ $<

$(patsubst src/%.s,$(BUILD_DIR)/%.o,$(ASM_SRCS)): $(BUILD_DIR)/%.o: src/%.s
	@mkdir -p $(dir $@)
	$(LCC) $(CFLAGS_BASE) -c -o $@ $<

$(ROM): $(GEN_FILES) $(OBJS)
	@mkdir -p $(BUILD_DIR)
	$(LCC) $(LDFLAGS) -o $(ROM) $(OBJS)
	@$(ROMUSAGE) $(BUILD_DIR)/lumina.noi -a

test: $(ROM)
	$(PYTHON) tests/playtest_6in1.py $(ROM)

play: $(ROM)
	open -a SameBoy $(ROM)

chromatic: $(ROM)
	@mkdir -p $(BUILD_DIR)/saves
	chromatic-cli live-demo --yes --save-dir $(BUILD_DIR)/saves $(ROM)

clean:
	rm -rf $(BUILD_DIR)
