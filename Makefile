GBDK_HOME ?= $(HOME)/.local/gbdk
LCC       := $(GBDK_HOME)/bin/lcc
PYTHON    := $(HOME)/.local/playtest/bin/python

BUILD_DIR := build
ROM       := $(BUILD_DIR)/lumina.gbc

# -Wm-yc      = Game Boy Color compatible (vivid CGB palettes + DMG fallback)
# -Wm-yt0x1B  = MBC5+RAM+BATTERY (8 KB save-battery SRAM for GBC & ModRetro Chromatic)
# -Wm-yo8     = 128 KB ROM (8 banks: Bank 0 core, Bank 1 render, Bank 2 assets, Bank 3 songs)
# -Wm-ya1     = 8 KB SRAM (1 RAM bank)
CFLAGS    := -Wa-l -Wl-m -Wl-j -Wm-yc -Wm-yn"JOESBOX" -Wm-yt0x1B -Wm-yo8 -Wm-ya1

SRCS      := src/main.c src/bank0.c src/game.c src/tetris.c src/g2048.c src/columns.c src/audio.c src/sram.c src/render.c src/tiles_data.c src/songs_data.c
GEN_FILES := src/tiles.h src/tiles_data.c src/songs.h src/songs_data.c

.PHONY: all assets clean test play chromatic

all: $(ROM)

assets: $(GEN_FILES)

src/tiles.h src/tiles_data.c: tools/gen_assets.py
	python3 tools/gen_assets.py

src/songs.h src/songs_data.c: tools/gen_songs.py
	python3 tools/gen_songs.py

$(ROM): $(GEN_FILES) $(SRCS) src/game.h src/tetris.h src/g2048.h src/columns.h src/audio.h src/sram.h src/bank0.h src/render.h
	@mkdir -p $(BUILD_DIR)
	$(LCC) $(CFLAGS) -o $(ROM) $(SRCS)

test: $(ROM)
	$(PYTHON) tests/playtest.py $(ROM)

play: $(ROM)
	open -a SameBoy $(ROM)

chromatic: $(ROM)
	@mkdir -p $(BUILD_DIR)/saves
	chromatic-cli live-demo --yes --save-dir $(BUILD_DIR)/saves $(ROM)

clean:
	rm -rf $(BUILD_DIR) $(GEN_FILES)
