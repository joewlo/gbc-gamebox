#include <gb/gb.h>
#include <gb/cgb.h>
#include "bb_gfx_data.h"
#include "bb_raster.h"
#include "bb_sprites.h"
#include "bb_hud.h"
#include "bb_screens.h"

static void load_bg_tile_b0(uint8_t bank, uint8_t hw_tid, const uint8_t *tile_16b) {
    uint16_t dst = (hw_tid < 128U)
        ? (0x9000U + ((uint16_t)hw_tid << 4))
        : (0x8800U + ((uint16_t)(hw_tid - 128U) << 4));
    bb_vram_copy(bank, dst, tile_16b, 16U);
}

static void load_sprites_b0(void) {
    uint8_t saved = _current_bank;
    SWITCH_ROM(BANK_GFX_SPRITES);
    bb_vram_copy(0, 0x8000U, gfx_spr0_tiles, (uint16_t)GFX_SPR0_TILE_COUNT << 4);
    bb_vram_copy(1, 0x8000U, gfx_spr1_tiles, (uint16_t)GFX_SPR1_TILE_COUNT << 4);
    SWITCH_ROM(saved);
}

void screen_load_gameplay(void) {
    uint8_t saved = _current_bank;
    bb_raster_enable(0);
    bb_wait_vbl();
    DISPLAY_OFF;
    sprites_clear_all();

    set_bkg_palette(0, 8, pal_game_bg);
    set_sprite_palette(0, 8, pal_game_obj);

    SWITCH_ROM(BANK_GFX_ROAD);
    bb_vram_copy(0, 0x9000U, gfx_hud_tiles, (uint16_t)GFX_HUD_TILE_COUNT << 4);

    for (uint16_t t = 0; t < GFX_ROAD_TILE_COUNT; t++) {
        const uint8_t *tp = &gfx_road_tiles[t << 4];
        if (t < 128U) {
            load_bg_tile_b0(0, (uint8_t)(128U + t), tp);
        } else if (t < 256U) {
            load_bg_tile_b0(1, (uint8_t)(t - 128U), tp);
        } else {
            load_bg_tile_b0(1, (uint8_t)(128U + (t - 256U)), tp);
        }
    }

    for (uint16_t t = 0; t < GFX_SKY_TILE_COUNT; t++) {
        const uint8_t *tp = &gfx_sky_tiles[t << 4];
        if (t < GFX_SKY_B0_CAP) {
            load_bg_tile_b0(0, (uint8_t)(GFX_SKY_BASE_TID + t), tp);
        } else {
            uint16_t slot = (uint16_t)GFX_SKY_B1_START + (t - GFX_SKY_B0_CAP);
            if (slot < 128U) {
                load_bg_tile_b0(1, (uint8_t)slot, tp);
            } else {
                load_bg_tile_b0(1, (uint8_t)(128U + (slot - 128U)), tp);
            }
        }
    }

    bb_vram_copy(0, 0x9800U, gfx_road_map,  1024U);
    bb_vram_copy(1, 0x9800U, gfx_road_attr, 1024U);
    bb_vram_copy(0, 0x9C40U, gfx_sky_map,   448U);
    bb_vram_copy(1, 0x9C40U, gfx_sky_attr,  448U);

    load_sprites_b0();
    hud_init();

    SCX_REG = 0;
    SCY_REG = 0;
    LCDC_REG = RASTER_LCDC_HUD;
    SWITCH_ROM(saved);
}

void vram_load_title_bank0(void) {
    uint8_t saved = _current_bank;
    bb_raster_enable(0);
    bb_wait_vbl();
    DISPLAY_OFF;
    sprites_clear_all();

    set_bkg_palette(0, 8, pal_title_bg);
    set_sprite_palette(0, 8, pal_game_obj);

    SWITCH_ROM(BANK_GFX_ROAD);
    bb_vram_copy(0, 0x9000U, gfx_hud_tiles, (uint16_t)GFX_HUD_TILE_COUNT << 4);

    SWITCH_ROM(BANK_GFX_TITLE);
    for (uint16_t t = 0; t < GFX_TITLE_TILE_COUNT; t++) {
        const uint8_t *tp = &gfx_title_tiles[t << 4];
        if (t < 192U) {
            load_bg_tile_b0(0, (uint8_t)(64U + t), tp);
        } else {
            load_bg_tile_b0(1, (uint8_t)(t - 192U), tp);
        }
    }

    for (uint8_t ty = 0; ty < 11; ty++) {
        uint16_t row_dst = 0x9800U + ((uint16_t)ty << 5);
        uint16_t row_src = (uint16_t)ty * 20U;
        bb_vram_copy(0, row_dst, &gfx_title_map[row_src],  20U);
        bb_vram_copy(1, row_dst, &gfx_title_attr[row_src], 20U);
    }

    ui_clear_rect(0x9800U, 0, 11, 20, 7, FONT_TILE_SPACE, 5);
    for (uint8_t x = 0; x < 20; x++) {
        VBK_REG = 0; *((uint8_t *)(0x9800U + (11U << 5) + x)) = TILE_HUD_DIVIDER;
        VBK_REG = 1; *((uint8_t *)(0x9800U + (11U << 5) + x)) = 5;
    }
    VBK_REG = 0;
    ui_print_map(0x9800U, 3, 12, "*EAGLE MTN BC*", 6);

    load_sprites_b0();

    SCX_REG = 0;
    SCY_REG = 0;
    LCDC_REG = LCDCF_ON | LCDCF_BG9800 | LCDCF_BG8800 | LCDCF_OBJ16 | LCDCF_OBJON | LCDCF_BGON;
    SWITCH_ROM(saved);
}

void vram_load_font_bank0(void) {
    uint8_t saved = _current_bank;
    bb_raster_enable(0);
    bb_wait_vbl();
    DISPLAY_OFF;
    sprites_clear_all();

    set_bkg_palette(0, 8, pal_title_bg);
    SWITCH_ROM(BANK_GFX_ROAD);
    bb_vram_copy(0, 0x9000U, gfx_hud_tiles, (uint16_t)GFX_HUD_TILE_COUNT << 4);
    SWITCH_ROM(saved);
}
