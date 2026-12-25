#pragma bank 19
#include <gb/gb.h>
#include <gb/cgb.h>
#include <string.h>
#include "bb_screens.h"
#include "bb_gfx_data.h"
#include "bb_trail_data.h"
#include "bb_raster.h"
#include "bb_sprites.h"
#include "bb_hud.h"
#include "bb_player.h"
#include "bb_sram.h"
#include "bb_audio.h"

/* Helper in Bank 0 so it can safely SWITCH_ROM between GFX banks 1, 2, 3! */
extern void vram_load_gameplay_bank0(void);
extern void vram_load_title_bank0(void);
extern void vram_load_font_bank0(void);

static void load_bg_tile_id(uint8_t bank, uint8_t hw_tid, const uint8_t *tile_16b) {
    uint16_t dst = (hw_tid < 128U)
        ? (0x9000U + ((uint16_t)hw_tid << 4))
        : (0x8800U + ((uint16_t)(hw_tid - 128U) << 4));
    bb_vram_copy(bank, dst, tile_16b, 16U);
}

void format_time_str(uint16_t frames, char *out) {
    if (frames == 0xFFFFU) {
        out[0] = '-'; out[1] = ':'; out[2] = '-'; out[3] = '-';
        out[4] = '.'; out[5] = '-'; out[6] = '\0';
        return;
    }
    /* Calibrated to 20Hz game updates (2 frames = 0.1s) */
    uint16_t total_sec = frames / 20U;
    uint8_t  rem_f     = (uint8_t)(frames - total_sec * 20U);
    uint8_t  tenths    = (uint8_t)(rem_f >> 1);
    uint8_t  mins      = (uint8_t)(total_sec / 60U);
    uint8_t  secs      = (uint8_t)(total_sec - (uint16_t)mins * 60U);
    if (mins > 9) mins = 9;

    out[0] = (char)('0' + mins);
    out[1] = ':';
    out[2] = (char)('0' + (secs / 10U));
    out[3] = (char)('0' + (secs % 10U));
    out[4] = '.';
    out[5] = (char)('0' + tenths);
    out[6] = '\0';
}

static void format_uint_str(uint16_t v, char *out) {
    char tmp[6];
    uint8_t n = 0;
    if (v == 0) {
        out[0] = '0'; out[1] = '\0';
        return;
    }
    while (v > 0 && n < 5) {
        tmp[n++] = (char)('0' + (v % 10U));
        v /= 10U;
    }
    for (uint8_t i = 0; i < n; i++) {
        out[i] = tmp[n - 1U - i];
    }
    out[n] = '\0';
}

static void draw_title_menu(uint8_t cursor) {
    static const char *const items[3] = {
        "RACE RIVAL",
        "TIME ATTACK",
        "TRAIL PROFILE"
    };
    for (uint8_t i = 0; i < 3; i++) {
        uint8_t row = (uint8_t)(13U + i);
        ui_clear_rect(0x9800U, 0, row, 20, 1, FONT_TILE_SPACE, 5);
        if (i == cursor) {
            volatile uint8_t *cp = (volatile uint8_t *)(0x9800U + ((uint16_t)row << 5) + 2);
            __critical {
                if (LCDC_REG & LCDCF_ON) { while (STAT_REG & STATF_BUSY); }
                VBK_REG = 0; *cp = TILE_HUD_CURSOR;
                VBK_REG = 1; *cp = 6;
            }
            VBK_REG = 0;
            ui_print_map(0x9800U, 4, row, items[i], 6);
        } else {
            ui_print_map(0x9800U, 4, row, items[i], 5);
        }
    }

    char tbuf[8];
    uint16_t best = (cursor == 1) ? bb_save.best_frames_ta : bb_save.best_frames_riv;
    if (best == 0xFFFFU && bb_save.best_frames_ta != 0xFFFFU) best = bb_save.best_frames_ta;
    format_time_str(best, tbuf);

    ui_clear_rect(0x9800U, 0, 16, 20, 2, FONT_TILE_SPACE, 5);
    ui_print_map(0x9800U, 1, 16, "A:RIDE  B:GAMEBOX", 5);
    ui_print_map(0x9800U, 1, 17, "BEST ", 5);
    ui_print_map(0x9800U, 6, 17, tbuf, 6);
    ui_print_map(0x9800U, 13, 17, bb_audio_muted ? "SFX:OFF" : "SFX:ON ", 5);
}

uint8_t screen_run_title(void) BANKED {
    vram_load_title_bank0();
    bb_audio_set_song(SONG_TITLE);

    uint8_t cursor = 0;
    draw_title_menu(cursor);

    uint8_t prev_keys = joypad();
    uint8_t tick = 0;

    while (1) {
        bb_wait_vbl();
        bb_audio_tick();
        sprites_render_title_hero(tick++);

        uint8_t keys = joypad();
        uint8_t pressed = keys & (uint8_t)~prev_keys;
        prev_keys = keys;

        if (pressed & J_UP) {
            cursor = (cursor == 0) ? 2 : (cursor - 1U);
            draw_title_menu(cursor);
            bb_audio_play_sfx(SFX_MENU);
        } else if (pressed & J_DOWN) {
            cursor = (cursor == 2) ? 0 : (cursor + 1U);
            draw_title_menu(cursor);
            bb_audio_play_sfx(SFX_MENU);
        } else if (pressed & J_SELECT) {
            bb_audio_toggle_mute();
            draw_title_menu(cursor);
        } else if (pressed & J_B) {
            bb_audio_play_sfx(SFX_MENU);
            return TITLE_ACT_EXIT;
        } else if (pressed & (J_A | J_START)) {
            bb_audio_play_sfx(SFX_GO);
            return cursor;
        }
    }
}

void screen_run_trail_info(void) BANKED {
    vram_load_font_bank0();

    ui_clear_rect(0x9800U, 0, 0, 20, 18, FONT_TILE_SPACE, 5);
    ui_print_map(0x9800U, 1, 0, "*BAD BLOOD*  BLACK", 6);
    ui_print_map(0x9800U, 1, 1, "EAGLE MTN COQ, BC", 5);

    static uint8_t graph_tile[16];
    for (uint8_t gy = 0; gy < 4; gy++) {
        for (uint8_t gx = 0; gx < 8; gx++) {
            for (uint8_t py = 0; py < 8; py++) {
                uint8_t y = (uint8_t)((gy << 3) + py);
                uint8_t lo = 0, hi = 0;
                for (uint8_t px = 0; px < 8; px++) {
                    uint8_t x = (uint8_t)((gx << 3) + px);
                    uint8_t prof_y = trail_profile_y[x];
                    uint8_t col = 0;

                    if (y == prof_y || y == prof_y + 1U) {
                        col = (x >= 49U && x <= 59U) ? 3U : 2U;
                    } else if (y > prof_y) {
                        col = ((x + y) & 1U) ? 1U : 0U;
                    } else if (py == 7 && (x & 3U) == 0U) {
                        col = 1U;
                    }

                    uint8_t bit = (uint8_t)(7U - px);
                    if (col & 1U) lo |= (uint8_t)(1U << bit);
                    if (col & 2U) hi |= (uint8_t)(1U << bit);
                }
                graph_tile[py << 1]      = lo;
                graph_tile[(py << 1) + 1] = hi;
            }
            uint8_t tid = (uint8_t)(64U + (gy << 3) + gx);
            load_bg_tile_id(0, tid, graph_tile);
            uint16_t map_off = 0x9800U + ((uint16_t)(3U + gy) << 5) + (uint16_t)(6U + gx);
            VBK_REG = 0; *((uint8_t *)map_off) = tid;
            VBK_REG = 1; *((uint8_t *)map_off) = 7;
        }
    }
    VBK_REG = 0;

    ui_print_map(0x9800U, 1, 3, "1645", 5);
    ui_print_map(0x9800U, 1, 6, "1260", 5);
    ui_print_map(0x9800U, 14, 6, "-47%", 1);

    ui_print_map(0x9800U, 1, 8,  "LEN:1991FT  -385FT", 5);
    ui_print_map(0x9800U, 1, 9,  "AVG:-19%  MAX:-47%", 6);

    ui_print_map(0x9800U, 1, 11, "--- CONTROLS ---", 6);
    ui_print_map(0x9800U, 1, 12, "A/B : ALT PEDAL!", 6);
    ui_print_map(0x9800U, 1, 13, "UP  : JUMP/BOOST", 5);
    ui_print_map(0x9800U, 1, 14, "DOWN: BRAKE/SKID", 5);
    ui_print_map(0x9800U, 1, 15, "L/R : CARVE BERM", 5);
    ui_print_map(0x9800U, 1, 16, "AIR A/B: WHIP!", 1);
    ui_print_map(0x9800U, 2, 17, "PRESS A OR B...", 6);

    SCX_REG = 0;
    SCY_REG = 0;
    LCDC_REG = LCDCF_ON | LCDCF_BG9800 | LCDCF_BG8800 | LCDCF_OBJ16 | LCDCF_BGON;

    uint8_t prev_keys = joypad();
    while (1) {
        bb_wait_vbl();
        bb_audio_tick();
        uint8_t keys = joypad();
        uint8_t pressed = keys & (uint8_t)~prev_keys;
        prev_keys = keys;
        if (pressed & (J_A | J_B | J_START)) {
            bb_audio_play_sfx(SFX_MENU);
            return;
        }
    }
}

uint8_t screen_run_results(uint8_t is_new_record) BANKED {
    vram_load_font_bank0();

    ui_clear_rect(0x9800U, 0, 0, 20, 18, FONT_TILE_SPACE, 5);

    if (g_player.mode == MODE_RIVAL) {
        uint8_t won = (g_player.track_pos >= g_player.rival_pos) ? 1 : 0;
        ui_print_map(0x9800U, 2, 1, won ? "*YOU BEAT RIVAL!*" : "*RIVAL FINISHED*", won ? 6 : 1);
    } else {
        ui_print_map(0x9800U, 1, 1, "*BAD BLOOD FINISH*", 6);
    }
    ui_print_map(0x9800U, 2, 2, "EAGLE MTN - EBD", 5);

    char tbuf[8], nbuf[8];
    format_time_str(g_player.run_frames, tbuf);
    ui_print_map(0x9800U, 2, 4, "TIME  :", 5);
    ui_print_map(0x9800U, 10, 4, tbuf, 6);

    if (is_new_record) {
        ui_print_map(0x9800U, 4, 5, "!NEW RECORD!", 1);
    } else {
        uint16_t best = (g_player.mode == MODE_RIVAL) ? bb_save.best_frames_riv : bb_save.best_frames_ta;
        format_time_str(best, tbuf);
        ui_print_map(0x9800U, 2, 5, "BEST  :", 5);
        ui_print_map(0x9800U, 10, 5, tbuf, 5);
    }

    format_uint_str(g_player.top_speed_kmh, nbuf);
    ui_print_map(0x9800U, 2, 7, "TOP SPD:", 5);
    ui_print_map(0x9800U, 11, 7, nbuf, 5);
    ui_print_map(0x9800U, 14, 7, "KMH", 5);

    format_uint_str(g_player.tricks_stomped, nbuf);
    ui_print_map(0x9800U, 2, 8, "TRICKS :", 5);
    ui_print_map(0x9800U, 11, 8, nbuf, 5);

    format_uint_str(g_player.crashes, nbuf);
    ui_print_map(0x9800U, 2, 9, "CRASHES:", 5);
    ui_print_map(0x9800U, 11, 9, nbuf, 5);

    /* Biggest air of the run + total vertical drop: the elevation stats */
    {
        uint8_t tenths = (uint8_t)(g_player.max_air_frames / 6U);
        nbuf[0] = (char)('0' + (tenths / 10U));
        nbuf[1] = '.';
        nbuf[2] = (char)('0' + (tenths % 10U));
        nbuf[3] = 'S';
        nbuf[4] = '\0';
        ui_print_map(0x9800U, 2, 10, "MAX AIR:", 5);
        ui_print_map(0x9800U, 11, 10, nbuf, 5);
    }

    const char *rank = "C - TRAIL CRUISER";
    uint8_t rank_pal = 5;
    if (g_player.run_frames <= 1100U && g_player.crashes == 0) {
        rank = "S - SHRED LEGEND!";
        rank_pal = 6;
    } else if (g_player.run_frames <= 1350U && g_player.crashes <= 1) {
        rank = "A - BLACK DIAMOND";
        rank_pal = 6;
    } else if (g_player.run_frames <= 1650U) {
        rank = "B - LOCAL ENDURO";
        rank_pal = 5;
    }
    ui_print_map(0x9800U, 2, 11, "RANK:", 5);
    ui_print_map(0x9800U, 2, 12, rank, rank_pal);

    format_uint_str((uint16_t)(trail_segments[0].elevation_ft -
                               trail_segments[TRAIL_FINISH_SEG].elevation_ft), nbuf);
    ui_print_map(0x9800U, 2, 13, "DROP   :", 5);
    ui_print_map(0x9800U, 11, 13, nbuf, 5);
    ui_print_map(0x9800U, 15, 13, "FT", 5);

    ui_print_map(0x9800U, 2, 15, "A: RIDE AGAIN", 6);
    ui_print_map(0x9800U, 2, 16, "B: TITLE SCREEN", 5);

    SCX_REG = 0;
    SCY_REG = 0;
    LCDC_REG = LCDCF_ON | LCDCF_BG9800 | LCDCF_BG8800 | LCDCF_OBJ16 | LCDCF_BGON;

    bb_audio_set_song(SONG_TITLE);
    uint8_t prev_keys = joypad();
    while (1) {
        bb_wait_vbl();
        bb_audio_tick();
        uint8_t keys = joypad();
        uint8_t pressed = keys & (uint8_t)~prev_keys;
        prev_keys = keys;
        if (pressed & (J_A | J_START)) {
            bb_audio_play_sfx(SFX_GO);
            return 1;
        }
        if (pressed & J_B) {
            bb_audio_play_sfx(SFX_MENU);
            return 0;
        }
    }
}
