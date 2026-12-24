#pragma bank 1

#include <gb/gb.h>
#include <gb/cgb.h>
#include <stdint.h>
#include <string.h>
#include "render.h"
#include "tiles.h"
#include "game.h"
#include "tetris.h"
#include "g2048.h"
#include "columns.h"
#include "audio.h"
#include "sram.h"
#include "bank0.h"

/* Blazing-fast direct shadow_OAM writes (~6x faster than 3 GBDK sprite calls!) */
#define SET_OAM(idx, sx, sy, t, p) do { \
    shadow_OAM[(idx)].y = (sy); \
    shadow_OAM[(idx)].x = (sx); \
    shadow_OAM[(idx)].tile = (t); \
    shadow_OAM[(idx)].prop = (p); \
} while (0)

#define HIDE_OAM(idx) do { \
    shadow_OAM[(idx)].y = 0; \
    shadow_OAM[(idx)].x = 0; \
} while (0)

/* Diff caches to eliminate redundant VRAM writes and keep 60fps locked! */
static uint8_t  vis_board[BOARD_H][BOARD_W];
static uint8_t  vis_tet_t[TET_H][TET_W];
static uint8_t  vis_tet_p[TET_H][TET_W];
static uint8_t  vis_2048[4][4];
static uint8_t  vis_col[COL_H][COL_W];
static uint8_t  last_eq[4];
static uint8_t  last_orb;
static uint32_t last_score;
static uint32_t last_hi;
static uint8_t  last_hud_meta_dirty;

static void reset_render_caches(void) {
    memset(vis_board, 0xFF, sizeof(vis_board));
    memset(vis_tet_t, 0xFF, sizeof(vis_tet_t));
    memset(vis_tet_p, 0xFF, sizeof(vis_tet_p));
    memset(vis_2048,  0xFF, sizeof(vis_2048));
    memset(vis_col,   0xFF, sizeof(vis_col));
    last_eq[0] = 0xFF; last_eq[1] = 0xFF; last_eq[2] = 0xFF; last_eq[3] = 0xFF;
    last_orb   = 0xFF;
    last_score = 0xFFFFFFFFUL;
    last_hi    = 0xFFFFFFFFUL;
    last_hud_meta_dirty = 1;
}

/* Fast atomic BG tile + CGB palette write: 1 STAT wait + 1 address calc (~7x faster!) */
static void put_tile(uint8_t x, uint8_t y, uint8_t tile, uint8_t pal) {
    volatile uint8_t *dst = (volatile uint8_t *)(0x9800u + ((uint16_t)y << 5) + x);
    if (_cpu == CGB_TYPE) {
        __critical {
            while (STAT_REG & STATF_BUSY);
            VBK_REG = 1;
            *dst = pal;
            VBK_REG = 0;
            *dst = tile;
        }
    } else {
        __critical {
            while (STAT_REG & STATF_BUSY);
            *dst = tile;
        }
    }
}

static uint8_t char_to_tile(char ch) {
    if (ch >= '0' && ch <= '9') return (uint8_t)(TILE_DIGIT_0 + (ch - '0'));
    if (ch >= 'A' && ch <= 'Z') return (uint8_t)(TILE_CHAR_A + (ch - 'A'));
    if (ch >= 'a' && ch <= 'z') return (uint8_t)(TILE_CHAR_A + (ch - 'a'));
    switch (ch) {
        case ':': return TILE_COLON;
        case '-': return TILE_DASH;
        case '/': return TILE_SLASH;
        case '+': return TILE_PLUS;
        case '\'': return TILE_APOS;
        case '!': return TILE_BANG;
        case '.': return TILE_DOT;
        case 'x': return TILE_MUL;
        case '>': return TILE_ARROW;
        case '*': return TILE_STAR;
        case '~': return TILE_NOTE;
        default:  return TILE_EMPTY;
    }
}

static void draw_str(uint8_t x, uint8_t y, const char *s, uint8_t pal) {
    while (*s && x < 20) {
        put_tile(x, y, char_to_tile(*s), pal);
        x++;
        s++;
    }
}

/* Fast subtraction-based decimal formatter: ZERO 32-bit hardware division! */
static const uint32_t pow10_tbl[6] = {
    100000UL, 10000UL, 1000UL, 100UL, 10UL, 1UL
};

static void draw_u32(uint8_t x, uint8_t y, uint32_t val, uint8_t digits, uint8_t pal) {
    uint8_t start = (uint8_t)(6 - digits);
    if (val > 999999UL) val = 999999UL;
    for (uint8_t i = start; i < 6; i++) {
        uint32_t p = pow10_tbl[i];
        uint8_t d = 0;
        while (val >= p) {
            val -= p;
            d++;
        }
        put_tile(x, y, (uint8_t)(TILE_DIGIT_0 + d), pal);
        x++;
    }
}

static void draw_u8_2d(uint8_t x, uint8_t y, uint8_t val, uint8_t pal) {
    if (val > 99) val = 99;
    uint8_t tens = 0;
    while (val >= 10) { val -= 10; tens++; }
    put_tile(x,     y, (uint8_t)(TILE_DIGIT_0 + tens), pal);
    put_tile(x + 1, y, (uint8_t)(TILE_DIGIT_0 + val),  pal);
}

static void draw_u8_3d(uint8_t x, uint8_t y, uint8_t val, uint8_t pal) {
    uint8_t h = 0, t = 0;
    while (val >= 100) { val -= 100; h++; }
    while (val >= 10)  { val -= 10;  t++; }
    put_tile(x,     y, (uint8_t)(TILE_DIGIT_0 + h),   pal);
    put_tile(x + 1, y, (uint8_t)(TILE_DIGIT_0 + t),   pal);
    put_tile(x + 2, y, (uint8_t)(TILE_DIGIT_0 + val), pal);
}

static void clear_screen(uint8_t tile, uint8_t pal) {
    for (uint8_t y = 0; y < 18; y++) {
        for (uint8_t x = 0; x < 20; x++) {
            put_tile(x, y, tile, pal);
        }
    }
}

static void hide_all_sprites(void) {
    for (uint8_t i = 0; i < 40; i++) {
        HIDE_OAM(i);
    }
}

static void draw_box(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t pal) {
    put_tile(x,         y,         TILE_BOX_TL, pal);
    put_tile(x + w - 1, y,         TILE_BOX_TR, pal);
    put_tile(x,         y + h - 1, TILE_BOX_BL, pal);
    put_tile(x + w - 1, y + h - 1, TILE_BOX_BR, pal);
    for (uint8_t cx = (uint8_t)(x + 1); cx < (uint8_t)(x + w - 1); cx++) {
        put_tile(cx, y,         TILE_BOX_T, pal);
        put_tile(cx, y + h - 1, TILE_BOX_B, pal);
    }
    for (uint8_t cy = (uint8_t)(y + 1); cy < (uint8_t)(y + h - 1); cy++) {
        put_tile(x,         cy, TILE_BOX_L, pal);
        put_tile(x + w - 1, cy, TILE_BOX_R, pal);
        for (uint8_t cx = (uint8_t)(x + 1); cx < (uint8_t)(x + w - 1); cx++) {
            put_tile(cx, cy, TILE_EMPTY, PAL_UI);
        }
    }
}

static void draw_cell_tile(uint8_t sx, uint8_t sy, uint8_t cell, uint8_t empty_tile) {
    uint8_t col = cell & CELL_COLOR_MASK;
    if (col == CELL_EMPTY) {
        put_tile(sx, sy, empty_tile, PAL_WELL);
        return;
    }

    uint8_t tile, pal;
    if (cell & CELL_SWEPT) {
        tile = (col == CELL_A) ? TILE_SWEPT_A : TILE_SWEPT_B;
        pal  = PAL_FLASH;
    } else if (cell & CELL_MARKED) {
        tile = (col == CELL_A) ? TILE_MARK_A : TILE_MARK_B;
        pal  = (col == CELL_A) ? PAL_MARK_A  : PAL_MARK_B;
    } else if (cell & CELL_SPECIAL) {
        tile = (col == CELL_A) ? TILE_CHAIN_A : TILE_CHAIN_B;
        pal  = (col == CELL_A) ? PAL_MARK_A   : PAL_MARK_B;
    } else {
        tile = (col == CELL_A) ? TILE_BLK_A : TILE_BLK_B;
        pal  = (col == CELL_A) ? PAL_BLK_A  : PAL_BLK_B;
    }
    put_tile(sx, sy, tile, pal);
}

/* ============================================================================
 * JOE'S GAMEBOX — 4-IN-1 TITLE SCREEN (ENDLESS + 60S + HIGH SCORES)
 * ============================================================================ */
static const char lb_titles[NUM_LBS][15] = {
    "LUMINO ENDLESS",
    "LUMINO 60 SEC ",
    "TETRIS ENDLESS",
    "TETRIS 60 SEC ",
    "2048 ENDLESS  ",
    "2048 60 SEC   ",
    "COLUMNS ENDLES",
    "COLUMNS 60 SEC",
};

static void draw_title_static(void) {
    hide_all_sprites();
    clear_screen(TILE_AMBIENT, PAL_UI);

    for (uint8_t x = 0; x < 20; x++) {
        put_tile(x, 0, TILE_SCANLINE, PAL_RAIL);
        put_tile(x, 3, TILE_SCANLINE, PAL_RAIL);
    }

    put_tile(0,  1, TILE_BLK_A,   PAL_BLK_A);
    put_tile(1,  1, TILE_BLK_B,   PAL_BLK_B);
    put_tile(18, 1, TILE_BLK_B,   PAL_BLK_B);
    put_tile(19, 1, TILE_BLK_A,   PAL_BLK_A);

    draw_str(3, 1, "JOE'S GAMEBOX",    PAL_UI);
    draw_str(2, 2, "6-IN-1 CHROMATIC", PAL_FLASH);

    /* 9-item 6-in-1 Mode Menu box (cols 1..18, rows 4..14 -> interior rows 5..13) */
    draw_box(1, 4, 18, 11, PAL_RAIL);
    draw_str(3,  5, "LUMINO     ", PAL_UI);
    draw_str(3,  6, "CUBE TETRIS", PAL_UI);
    draw_str(3,  7, "2048 PUZZLE", PAL_UI);
    draw_str(3,  8, "COLUMNS    ", PAL_UI);
    draw_str(3,  9, "DIRT RALLY ", PAL_UI);
    draw_str(15, 9, "WRC",         PAL_FLASH);
    draw_str(3, 10, "BAD BLOOD  ", PAL_UI);
    draw_str(15,10, "MTB",         PAL_FLASH);
    draw_str(3, 11, "HIGH SCORES", PAL_UI);
    draw_str(3, 12, "SKIN SELECT", PAL_UI);
    draw_str(3, 13, "JUKEBOX ~  ", PAL_UI);

    draw_str(1, 15, "SKIN:", PAL_UI);
    draw_str(1, 17, "L/R:60S  SEL:SKIN ", PAL_UI);
}

static void update_title_dynamic(void) {
    if (hud_dirty) {
        for (uint8_t i = 0; i < 9; i++) {
            put_tile(2, (uint8_t)(5 + i), (i == menu_cursor) ? TILE_ARROW : TILE_EMPTY, PAL_FLASH);
        }
        /* END / 60S badges on the 4 puzzle games */
        for (uint8_t g = 0; g < 4; g++) {
            uint8_t is60 = menu_submode[g];
            draw_str(15, (uint8_t)(5 + g), is60 ? "60S" : "END", is60 ? PAL_FLASH : PAL_RAIL);
        }

        draw_str(6, 15, cur_skin_name, PAL_RAIL);
        put_tile(18, 15, audio_muted ? TILE_MUTE_ICON : TILE_NOTE, PAL_FLASH);

        /* Contextual info line on row 16 (cols 1..15) */
        if (menu_cursor == 4) {
            draw_str(1, 16, "WRC 60FPS 3CARS", PAL_FLASH);
        } else if (menu_cursor == 5) {
            draw_str(1, 16, "EAGLE MTN 3D   ", PAL_FLASH);
        } else {
            uint8_t lb = LB_LUMINO_END;
            if      (menu_cursor == 0) lb = menu_submode[0] ? LB_LUMINO_60S  : LB_LUMINO_END;
            else if (menu_cursor == 1) lb = menu_submode[1] ? LB_TETRIS_60S  : LB_TETRIS_END;
            else if (menu_cursor == 2) lb = menu_submode[2] ? LB_2048_60S    : LB_2048_END;
            else if (menu_cursor == 3) lb = menu_submode[3] ? LB_COLUMNS_60S : LB_COLUMNS_END;
            draw_str(1, 16, "1ST ", PAL_UI);
            draw_str(5, 16, save_data.lb[lb][0].initials, PAL_FLASH);
            put_tile(8, 16, TILE_EMPTY, PAL_UI);
            draw_u32(9, 16, save_data.lb[lb][0].score, 6, PAL_RAIL);
            put_tile(15, 16, TILE_EMPTY, PAL_UI);
        }
        hud_dirty = 0;
    }

    for (uint8_t ch = 0; ch < 4; ch++) {
        uint8_t lvl = audio_ch_level[ch];
        if (lvl > 7) lvl = 7;
        if (lvl != last_eq[ch]) {
            last_eq[ch] = lvl;
            put_tile((uint8_t)(16 + ch), 16, (uint8_t)(TILE_EQ_0 + lvl), PAL_FLASH);
        }
    }

    uint8_t orb = (audio_beat_pulse >= 5) ? TILE_BEAT_LIT : TILE_BEAT_DIM;
    if (orb != last_orb) {
        last_orb = orb;
        put_tile(0,  2, orb, PAL_FLASH);
        put_tile(19, 2, orb, PAL_FLASH);
    }

    uint8_t sx = (uint8_t)(24 + audio_timeline_px + 8);
    SET_OAM(0, sx, (uint8_t)(3 * 8 + 16), SPR_TL_CAP, OPAL_TIMELINE);
}

/* ============================================================================
 * SKIN SELECT SCREEN
 * ============================================================================ */
static void draw_skin_select_static(void) {
    hide_all_sprites();
    clear_screen(TILE_AMBIENT, PAL_UI);

    for (uint8_t x = 0; x < 20; x++) {
        put_tile(x, 0,  TILE_SCANLINE, PAL_RAIL);
        put_tile(x, 16, TILE_DIVIDER,  PAL_RAIL);
    }
    draw_str(3, 1, "SELECT SKIN ~", PAL_UI);
    draw_box(1, 3, 18, 12, PAL_RAIL);

    put_tile(3, 8,  TILE_BLK_A,   PAL_BLK_A);
    put_tile(4, 8,  TILE_BLK_A,   PAL_BLK_A);
    put_tile(5, 8,  TILE_BLK_B,   PAL_BLK_B);
    put_tile(6, 8,  TILE_BLK_B,   PAL_BLK_B);

    put_tile(3, 9,  TILE_BLK_A,   PAL_BLK_A);
    put_tile(4, 9,  TILE_BLK_A,   PAL_BLK_A);
    put_tile(5, 9,  TILE_BLK_B,   PAL_BLK_B);
    put_tile(6, 9,  TILE_BLK_B,   PAL_BLK_B);

    put_tile(3, 10, TILE_MARK_A,  PAL_MARK_A);
    put_tile(4, 10, TILE_MARK_A,  PAL_MARK_A);
    put_tile(5, 10, TILE_CHAIN_B, PAL_MARK_B);
    put_tile(6, 10, TILE_BLK_B,   PAL_BLK_B);

    put_tile(3, 11, TILE_MARK_A,  PAL_MARK_A);
    put_tile(4, 11, TILE_MARK_A,  PAL_MARK_A);
    put_tile(5, 11, TILE_SWEPT_B, PAL_FLASH);
    put_tile(6, 11, TILE_SWEPT_B, PAL_FLASH);

    draw_str(9, 8,  "BPM:",  PAL_UI);
    draw_str(9, 10, "BEST:", PAL_UI);
    draw_str(1, 17, "L/R:PICK A:GO B:BK", PAL_UI);
}

static void update_skin_select_dynamic(void) {
    if (hud_dirty) {
        draw_u8_2d(3, 4, (uint8_t)(cur_skin + 1), PAL_FLASH);
        draw_str(5, 4, "/06", PAL_UI);
        draw_str(3, 5, cur_skin_name, PAL_RAIL);
        draw_str(3, 6, cur_skin_sub,  PAL_UI);
        draw_u8_3d(14, 8, cur_skin_bpm, PAL_FLASH);
        draw_u32(9, 11, save_data.skin_hi[cur_skin], 6, PAL_RAIL);
        hud_dirty = 0;
    }

    for (uint8_t ch = 0; ch < 4; ch++) {
        uint8_t lvl = audio_ch_level[ch];
        if (lvl > 7) lvl = 7;
        if (lvl != last_eq[ch]) {
            last_eq[ch] = lvl;
            put_tile((uint8_t)(13 + ch), 4, (uint8_t)(TILE_EQ_0 + lvl), PAL_FLASH);
        }
    }

    uint8_t tl_x = (uint8_t)(3 * 8 + (audio_timeline_px >> 2) + 8);
    for (uint8_t i = 0; i < 4; i++) {
        SET_OAM(i, tl_x, (uint8_t)((8 + i) * 8 + 16), SPR_TIMELINE, OPAL_TIMELINE);
    }
}

/* ============================================================================
 * JUKEBOX STUDIO SCREEN
 * ============================================================================ */
static void draw_jukebox_static(void) {
    hide_all_sprites();
    clear_screen(TILE_AMBIENT, PAL_UI);

    for (uint8_t x = 0; x < 20; x++) {
        put_tile(x, 0,  TILE_SCANLINE, PAL_RAIL);
        put_tile(x, 6,  TILE_DIVIDER,  PAL_RAIL);
        put_tile(x, 16, TILE_DIVIDER,  PAL_RAIL);
    }

    draw_str(2, 1, "~ JUKEBOX STUDIO ~", PAL_FLASH);
    draw_box(1, 2, 18, 4, PAL_RAIL);

    draw_str(2,  8, "CH1 LEAD", PAL_UI);
    draw_str(2, 10, "CH2 ARP ", PAL_UI);
    draw_str(2, 12, "CH3 BASS", PAL_UI);
    draw_str(2, 14, "CH4 DRUM", PAL_UI);
    draw_str(1, 17, "L/R:TRK A:MUT B:EX", PAL_UI);
}

static void update_jukebox_dynamic(void) {
    if (hud_dirty) {
        draw_u8_2d(2, 3, (uint8_t)(cur_skin + 1), PAL_FLASH);
        draw_str(4, 3, "/06 ", PAL_UI);
        draw_str(8, 3, cur_skin_name, PAL_RAIL);
        for (uint8_t i = 0; i < 12; i++) {
            put_tile((uint8_t)(2 + i), 4, char_to_tile(cur_skin_sub[i]), PAL_UI);
        }
        draw_u8_3d(15, 4, cur_skin_bpm, PAL_FLASH);

        for (uint8_t ch = 0; ch < 4; ch++) {
            uint8_t y = (uint8_t)(8 + ch * 2);
            put_tile(1, y, (ch == juke_ch_cursor) ? TILE_ARROW : TILE_EMPTY, PAL_FLASH);
            last_eq[ch] = 0xFF;
        }
        hud_dirty = 0;
    }

    uint8_t orb = (audio_beat_pulse >= 5) ? TILE_BEAT_LIT : TILE_BEAT_DIM;
    if (orb != last_orb) {
        last_orb = orb;
        put_tile(17, 3, orb, PAL_FLASH);
    }

    for (uint8_t ch = 0; ch < 4; ch++) {
        uint8_t y = (uint8_t)(8 + ch * 2);
        uint8_t muted = (audio_ch_mute >> ch) & 1;
        uint8_t key = muted ? 0xFE : audio_ch_level[ch];
        if (key != last_eq[ch]) {
            last_eq[ch] = key;
            if (muted) {
                draw_str(11, y, "OFF     ", PAL_WELL);
            } else {
                uint8_t lvl = key;
                for (uint8_t b = 0; b < 7; b++) {
                    if (b < lvl) {
                        put_tile((uint8_t)(11 + b), y, TILE_PROG_FULL, (b >= 5) ? PAL_FLASH : PAL_RAIL);
                    } else {
                        put_tile((uint8_t)(11 + b), y, TILE_PROG_EMPTY, PAL_WELL);
                    }
                }
                put_tile(18, y, TILE_EMPTY, PAL_UI);
            }
        }
    }

    uint8_t sx = (uint8_t)(16 + audio_timeline_px + 8);
    SET_OAM(0, sx, (uint8_t)(6 * 8 + 16), SPR_TL_CAP, OPAL_TIMELINE);
}

/* ============================================================================
 * LUMINA GAMEPLAY SCREEN
 * ============================================================================ */
static void draw_gameplay_static(void) {
    hide_all_sprites();
    clear_screen(TILE_EMPTY, PAL_UI);

    draw_str(0,  0, "SC", PAL_UI);
    draw_str(10, 0, "HI", PAL_UI);

    for (uint8_t x = 0; x < 20; x++) {
        put_tile(x, 2, TILE_SCANLINE, PAL_RAIL);
    }

    draw_str(0, 3, "NX", PAL_FLASH);
    put_tile(0, 4,  TILE_NXT_DIV, PAL_RAIL);
    put_tile(1, 4,  TILE_NXT_DIV, PAL_RAIL);
    put_tile(0, 7,  TILE_NXT_DIV, PAL_RAIL);
    put_tile(1, 7,  TILE_NXT_DIV, PAL_RAIL);
    put_tile(0, 10, TILE_NXT_DIV, PAL_RAIL);
    put_tile(1, 10, TILE_NXT_DIV, PAL_RAIL);
    put_tile(0, 13, TILE_NXT_DIV, PAL_RAIL);
    put_tile(1, 13, TILE_NXT_DIV, PAL_RAIL);

    for (uint8_t y = 3; y <= 15; y++) {
        put_tile(2,  y, TILE_RAIL_L, PAL_RAIL);
        put_tile(19, y, TILE_RAIL_R, PAL_RAIL);
    }
    for (uint8_t x = WELL_TILE_X; x < WELL_TILE_X + BOARD_W; x++) {
        put_tile(x, 15, TILE_RAIL_B, PAL_RAIL);
    }
    draw_str(10, 16, "BPM", PAL_UI);

    for (uint8_t r = 0; r < 2; r++) {
        uint8_t sy = (uint8_t)(LANE_TILE_Y + r);
        for (uint8_t c = 0; c < BOARD_W; c++) {
            put_tile((uint8_t)(WELL_TILE_X + c), sy, TILE_LANE_EMPTY, PAL_WELL);
        }
    }

    board_dirty = 1;
    hud_dirty   = 1;
    next_dirty  = 1;
}

static void redraw_board(void) {
    uint8_t *bp = &board[0][0];
    uint8_t *vp = &vis_board[0][0];
    for (uint8_t r = 0; r < BOARD_H; r++) {
        uint8_t sy = (uint8_t)(WELL_TILE_Y + r);
        for (uint8_t c = 0; c < BOARD_W; c++) {
            uint8_t cell = *bp++;
            if (*vp != cell) {
                *vp = cell;
                draw_cell_tile((uint8_t)(WELL_TILE_X + c), sy, cell, TILE_WELL_EMPTY);
            }
            vp++;
        }
    }
}

static void redraw_next_queue(void) {
    static const uint8_t qy[3] = {5, 8, 11};
    for (uint8_t q = 0; q < 3; q++) {
        uint8_t y = qy[q];
        draw_cell_tile(0, y,     next_queue[q][0], TILE_EMPTY);
        draw_cell_tile(1, y,     next_queue[q][1], TILE_EMPTY);
        draw_cell_tile(0, y + 1, next_queue[q][2], TILE_EMPTY);
        draw_cell_tile(1, y + 1, next_queue[q][3], TILE_EMPTY);
    }
}

static void redraw_hud(void) {
    static uint8_t  l_skin = 0xFF, l_lvl = 0xFF, l_scl = 0xFF, l_cmb = 0xFF, l_mut = 0xFF, l_sec = 0xFF, l_ban = 0xFF;
    static uint16_t l_tcl  = 0xFFFF;

    if (last_hud_meta_dirty) {
        l_skin = 0xFF; l_lvl = 0xFF; l_scl = 0xFF; l_cmb = 0xFF; l_mut = 0xFF; l_sec = 0xFF; l_ban = 0xFF;
        l_tcl = 0xFFFF;
        last_hud_meta_dirty = 0;
    }

    if (score != last_score) {
        last_score = score;
        draw_u32(3, 0, score, 6, PAL_UI);
    }
    if (hi_score != last_hi) {
        last_hi = hi_score;
        draw_u32(13, 0, hi_score, 6, PAL_RAIL);
    }

    if (cur_skin != l_skin) {
        l_skin = cur_skin;
        draw_str(0, 1, cur_skin_name, PAL_RAIL);
        draw_u8_3d(13, 16, cur_skin_bpm, PAL_RAIL);
        if (game_mode != MODE_CHALLENGE && banner_timer == 0) {
            draw_str(0, 17, cur_skin_sub, PAL_UI);
            draw_str(14, 17, "      ", PAL_UI);
        }
    }

    if (game_mode == MODE_TIME60) {
        uint8_t secs = (uint8_t)(time_frames / 60u);
        if (secs != l_sec) {
            l_sec = secs;
            draw_str(11, 1, "TIME:", PAL_UI);
            draw_u8_2d(16, 1, secs, (secs <= 10) ? PAL_FLASH : PAL_RAIL);
            put_tile(18, 1, char_to_tile('S'), PAL_UI);
            put_tile(19, 1, TILE_EMPTY, PAL_UI);
        }
    } else {
        if (level != l_lvl) {
            l_lvl = level;
            draw_str(11, 1, "LV", PAL_UI);
            draw_u8_2d(13, 1, level, PAL_FLASH);
        }
        if (total_cleared != l_tcl) {
            l_tcl = total_cleared;
            draw_str(16, 1, "C", PAL_UI);
            uint8_t cl = (total_cleared > 999) ? 99 : (uint8_t)(total_cleared % 100);
            draw_u8_2d(17, 1, cl, PAL_UI);
        }
        if (audio_muted != l_mut) {
            l_mut = audio_muted;
            put_tile(19, 1, audio_muted ? TILE_MUTE_ICON : TILE_NOTE, PAL_FLASH);
        }
    }

    if (combo_streak != l_cmb) {
        l_cmb = combo_streak;
        if (combo_streak > 0) {
            put_tile(17, 16, TILE_MUL, PAL_FLASH);
            put_tile(18, 16, (uint8_t)(TILE_DIGIT_0 + ((combo_streak + 1) % 10)), PAL_FLASH);
            put_tile(19, 16, TILE_BANG, PAL_FLASH);
        } else {
            draw_str(17, 16, "   ", PAL_UI);
        }
    }

    uint8_t ban_active = (banner_timer > 0) ? 1 : 0;
    /* Combined morph meter (0..16 half-steps): max(clear progress, time progress)! */
    uint8_t prog_clr = (uint8_t)((skin_cleared * 16u) / 12u);
    uint8_t prog_tm  = (uint8_t)(morph_frames / 150u); /* 2400 / 150 = 16 */
    uint8_t morph_prog = (prog_clr > prog_tm) ? prog_clr : prog_tm;
    if (morph_prog > 16) morph_prog = 16;

    if (ban_active) {
        if (l_ban != banner_seq) {
            l_ban = banner_seq;
            draw_str(0, 17, banner_text, PAL_FLASH);
        }
    } else if (l_ban != 0xFE || morph_prog != l_scl) {
        l_ban = 0xFE;
        l_scl = morph_prog;
        if (game_mode == MODE_CHALLENGE) {
            draw_str(0, 17, "MRPH ", PAL_UI);
            put_tile(5, 17, TILE_PROG_L, PAL_RAIL);
            for (uint8_t i = 0; i < 8; i++) {
                uint8_t thresh = (uint8_t)((i + 1) * 2);
                uint8_t t = TILE_PROG_EMPTY;
                if (morph_prog >= thresh)          t = TILE_PROG_FULL;
                else if (morph_prog + 1 == thresh) t = TILE_PROG_HALF;
                put_tile((uint8_t)(6 + i), 17, t, (t == TILE_PROG_EMPTY) ? PAL_WELL : PAL_FLASH);
            }
            put_tile(14, 17, TILE_PROG_R, PAL_RAIL);
            put_tile(15, 17, TILE_EMPTY, PAL_UI);
            draw_u8_2d(16, 17, skin_cleared, PAL_FLASH);
            draw_str(18, 17, "  ", PAL_UI);
        } else {
            draw_str(0, 17, cur_skin_sub, PAL_UI);
            draw_str(14, 17, "      ", PAL_UI);
        }
    }
}

static void update_gameplay_sprites_and_eq(void) {
    for (uint8_t i = 0; i < 4; i++) {
        uint8_t lvl = audio_ch_level[i];
        if (lvl > 7) lvl = 7;
        if (lvl != last_eq[i]) {
            last_eq[i] = lvl;
            uint8_t t = (uint8_t)(TILE_EQ_0 + lvl);
            put_tile((uint8_t)(1 + i * 2),     16, t, PAL_FLASH);
            put_tile((uint8_t)(1 + i * 2 + 1), 16, (lvl > 0) ? (uint8_t)(TILE_EQ_0 + (lvl - 1)) : TILE_EQ_0, PAL_RAIL);
        }
    }

    uint8_t orb = (audio_beat_pulse >= 5) ? TILE_BEAT_LIT : TILE_BEAT_DIM;
    if (orb != last_orb) {
        last_orb = orb;
        put_tile(0, 14, orb, PAL_FLASH);
        put_tile(1, 14, orb, PAL_FLASH);
    }

    /* ---- OAM 0..3: Active 2x2 Falling Block (Direct shadow_OAM!) ---- */
    uint8_t base_sx = (uint8_t)((WELL_TILE_X + active_x) * 8 + 8);
    uint8_t base_sy = (uint8_t)((WELL_TILE_Y + active_y) * 8 + 16 + active_sub_y);

    for (uint8_t i = 0; i < 4; i++) {
        uint8_t cell = active_blk[i];
        uint8_t col  = cell & CELL_COLOR_MASK;
        uint8_t tile, opal;
        if (cell & CELL_SPECIAL) {
            tile = (col == CELL_A) ? SPR_CHAIN_A : SPR_CHAIN_B;
            opal = OPAL_CHAIN;
        } else {
            tile = (col == CELL_A) ? SPR_BLK_A : SPR_BLK_B;
            opal = (col == CELL_A) ? OPAL_BLK_A : OPAL_BLK_B;
        }
        SET_OAM(i, (uint8_t)(base_sx + ((i & 1) ? 8 : 0)),
                   (uint8_t)(base_sy + ((i & 2) ? 8 : 0)), tile, opal);
    }

    /* ---- OAM 4..13: 10-Tile Timeline Vertical Laser Beam ---- */
    uint8_t tl_sx = (uint8_t)(WELL_TILE_X * 8 + audio_timeline_px + 8);
    for (uint8_t r = 0; r < BOARD_H; r++) {
        SET_OAM((uint8_t)(4 + r), tl_sx, (uint8_t)((WELL_TILE_Y + r) * 8 + 16), SPR_TIMELINE, OPAL_TIMELINE);
    }

    /* ---- OAM 14..15: Timeline Top Cap & Bottom Foot ---- */
    SET_OAM(14, tl_sx, (uint8_t)((WELL_TILE_Y - 1) * 8 + 16), SPR_TL_CAP,  OPAL_TIMELINE);
    SET_OAM(15, tl_sx, (uint8_t)((WELL_TILE_Y + BOARD_H) * 8 + 16), SPR_TL_FOOT, OPAL_TIMELINE);

    /* ---- OAM 16..18: Floating Sweep Counter Badge ---- */
    uint8_t show_cnt = 0;
    if (sweep_cells > 0) {
        show_cnt = (uint8_t)(sweep_cells >> 2);
        if (show_cnt == 0) show_cnt = 1;
    } else if (sweep_badge_tm > 0) {
        show_cnt = sweep_display;
    }
    if (show_cnt > 0) {
        uint8_t bx = (tl_sx > 140) ? 140 : tl_sx;
        uint8_t by = (uint8_t)((WELL_TILE_Y - 2) * 8 + 16);
        SET_OAM(16, (uint8_t)(bx - 6), by, SPR_PLUS, OPAL_BADGE);
        if (show_cnt >= 10) {
            uint8_t tens = 0, rem = show_cnt;
            while (rem >= 10) { rem -= 10; tens++; }
            SET_OAM(17, (uint8_t)(bx + 1), by, (uint8_t)(SPR_DIGIT_0 + tens), OPAL_BADGE);
            SET_OAM(18, (uint8_t)(bx + 8), by, (uint8_t)(SPR_DIGIT_0 + rem),  OPAL_BADGE);
        } else {
            SET_OAM(17, (uint8_t)(bx + 1), by, (uint8_t)(SPR_DIGIT_0 + show_cnt), OPAL_BADGE);
            HIDE_OAM(18);
        }
    } else {
        HIDE_OAM(16); HIDE_OAM(17); HIDE_OAM(18);
    }

    /* ---- OAM 19..26: Clear Sparkle Particles ---- */
    for (uint8_t i = 0; i < MAX_SPARKLES; i++) {
        uint8_t sidx = (uint8_t)(19 + i);
        if (sparkles[i].timer > 0) {
            SET_OAM(sidx, sparkles[i].x, sparkles[i].y,
                    (sparkles[i].timer > 7) ? SPR_SPARK_1 : SPR_SPARK_2, OPAL_SPARK);
        } else {
            HIDE_OAM(sidx);
        }
    }

    /* ---- OAM 27..28: Hardware Drop-Guide Chevrons on Floor Rail ---- */
    uint8_t gy = (uint8_t)((WELL_TILE_Y + BOARD_H) * 8 + 13);
    SET_OAM(27, base_sx,              gy, SPR_GUIDE_TICK, OPAL_SPARK);
    SET_OAM(28, (uint8_t)(base_sx+8), gy, SPR_GUIDE_TICK, OPAL_SPARK);
}

/* ============================================================================
 * CUBE TETRIS ("THE NEW TETRIS" SILVER & GOLD 4x4 MONOLITHS) SCREEN
 * ============================================================================ */
static uint8_t tet_shape_opal(uint8_t shape) {
    /* 0=I(Cyan), 1=O(Gold), 2=T(Magenta), 3=S(Emerald), 4=Z(Ruby), 5=J(Cobalt), 6=L(Ruby) */
    static const uint8_t tbl[7] = { 0, 1, 2, 3, 4, 5, 4 };
    return tbl[shape % 7];
}

static uint8_t tet_cube_tile(uint8_t r, uint8_t c, uint8_t pid) {
    uint8_t up   = (r > 0 && tet_type[r - 1][c] >= TET_CELL_SILVER && tet_pid[r - 1][c] == pid);
    uint8_t down = (r < TET_H - 1 && tet_type[r + 1][c] >= TET_CELL_SILVER && tet_pid[r + 1][c] == pid);
    uint8_t left = (c > 0 && tet_type[r][c - 1] >= TET_CELL_SILVER && tet_pid[r][c - 1] == pid);
    uint8_t right= (c < TET_W - 1 && tet_type[r][c + 1] >= TET_CELL_SILVER && tet_pid[r][c + 1] == pid);

    if (!up && !down) return TILE_CUBE_ROW;
    if (!up) {
        if (!left)  return TILE_CUBE_TL;
        if (!right) return TILE_CUBE_TR;
        return TILE_CUBE_T;
    }
    if (!down) {
        if (!left)  return TILE_CUBE_BL;
        if (!right) return TILE_CUBE_BR;
        return TILE_CUBE_B;
    }
    if (!left)  return TILE_CUBE_L;
    if (!right) return TILE_CUBE_R;
    return TILE_CUBE_C;
}

static void draw_tet_mini_piece(uint8_t ox, uint8_t oy, uint8_t shape) {
    for (uint8_t r = 0; r < 3; r++) {
        for (uint8_t c = 0; c < 4; c++) {
            put_tile((uint8_t)(ox + c), (uint8_t)(oy + r), TILE_MINI_EMPTY, PAL_WELL);
        }
    }
    if (shape >= 7) return;
    int8_t cx[4], cy[4];
    bank0_tet_get_cells(shape, 0, cx, cy);
    uint8_t tile = (shape == 0 || shape == 1 || shape == 5) ? TILE_TET_A : TILE_TET_B;
    uint8_t pal  = (shape == 0 || shape == 1 || shape == 5) ? PAL_BLK_A  : PAL_BLK_B;
    for (uint8_t i = 0; i < 4; i++) {
        if (cy[i] < 3) {
            put_tile((uint8_t)(ox + cx[i]), (uint8_t)(oy + cy[i]), tile, pal);
        }
    }
}

static void draw_tetris_static(void) {
    hide_all_sprites();
    clear_screen(TILE_EMPTY, PAL_UI);

    /* Row 0: SC 000000  HI 000000 */
    draw_str(0,  0, "SC", PAL_UI);
    draw_str(10, 0, "HI", PAL_UI);

    /* Left & Right Well Rails (col 4 & col 15, rows 1..16) */
    for (uint8_t y = 1; y <= 16; y++) {
        put_tile(4,  y, TILE_RAIL_L, PAL_RAIL);
        put_tile(15, y, TILE_RAIL_R, PAL_RAIL);
    }

    /* Left sidebar labels (cols 0..3): HOLD + GOLD/SILV cube counters */
    draw_str(0, 1, "HOLD", PAL_FLASH);
    draw_str(0, 6, "GOLD", PAL_UI);
    put_tile(0, 7, TILE_CUBE_C, PAL_MARK_B); /* Metallic 24K Gold icon! */
    draw_str(0, 9, "SILV", PAL_UI);
    put_tile(0, 10, TILE_CUBE_C, PAL_MARK_A); /* Metallic Silver icon! */
    draw_str(0, 12, "SEL:", PAL_WELL);
    draw_str(0, 13, "HOLD", PAL_WELL);

    /* Right sidebar labels (cols 16..19): NEXT + LINES + LEVEL */
    draw_str(16, 1, "NEXT", PAL_FLASH);
    draw_str(16, 10, "LINE", PAL_UI);
    draw_str(16, 12, "LV",   PAL_UI);

    tet_board_dirty = 1;
    tet_side_dirty  = 1;
    hud_dirty       = 1;
}

static void redraw_tetris_board(void) {
    for (uint8_t r = 0; r < TET_H; r++) {
        uint8_t sy = (uint8_t)(TET_ORIGIN_Y + r);
        uint8_t *trow = tet_type[r];
        uint8_t *prow = tet_pid[r];
        uint8_t *vtrow = vis_tet_t[r];
        uint8_t *vprow = vis_tet_p[r];
        for (uint8_t c = 0; c < TET_W; c++) {
            uint8_t t = trow[c];
            uint8_t tile, pal;
            if (t == TET_EMPTY) {
                tile = TILE_WELL_EMPTY;
                pal  = PAL_WELL;
            } else if (t == TET_CELL_GOLD || t == TET_CELL_SILVER) {
                tile = tet_cube_tile(r, c, prow[c]);
                pal  = (t == TET_CELL_GOLD) ? PAL_MARK_B : PAL_MARK_A;

                /* Cinematic 24-frame Forging Ignition -> Diagonal Sheen Sweep Animation! */
                if (tet_forge_tm > 8 &&
                    r >= tet_forge_r && r < (uint8_t)(tet_forge_r + 4) &&
                    c >= tet_forge_c && c < (uint8_t)(tet_forge_c + 4)) {
                    if (tet_forge_tm >= 18) {
                        /* Phase 1: Blazing white-hot fusion ignition! */
                        tile = (tet_forge_tm & 2) ? TILE_SWEPT_A : tile;
                        pal  = PAL_FLASH;
                    } else {
                        /* Phase 2: Diagonal metallic sheen wave sweeping top-left -> bottom-right! */
                        uint8_t diag = (uint8_t)((r - tet_forge_r) + (c - tet_forge_c)); /* 0..6 */
                        uint8_t wave = (uint8_t)(17 - tet_forge_tm); /* 0..8 */
                        if (diag == wave || (diag + 1) == wave) {
                            pal  = PAL_FLASH;
                            tile = TILE_SWEPT_A;
                        }
                    }
                }
            } else {
                uint8_t shape = (uint8_t)(t - 1);
                tile = (shape == 0 || shape == 1 || shape == 5) ? TILE_TET_A : TILE_TET_B;
                pal  = (shape == 0 || shape == 1 || shape == 5) ? PAL_BLK_A  : PAL_BLK_B;
            }
            if (vtrow[c] != tile || vprow[c] != pal) {
                vtrow[c] = tile;
                vprow[c] = pal;
                put_tile((uint8_t)(TET_ORIGIN_X + c), sy, tile, pal);
            }
        }
    }
}

/* Fast 16-cell-only updater for the 4x4 Silver/Gold Cube Forge Sheen Sweep (keeps 60fps locked!) */
static void redraw_tetris_forge_box(void) {
    if (tet_forge_tm <= 8) return;
    for (uint8_t dr = 0; dr < 4; dr++) {
        uint8_t r = (uint8_t)(tet_forge_r + dr);
        uint8_t sy = (uint8_t)(TET_ORIGIN_Y + r);
        for (uint8_t dc = 0; dc < 4; dc++) {
            uint8_t c = (uint8_t)(tet_forge_c + dc);
            uint8_t t = tet_type[r][c];
            if (t != TET_CELL_GOLD && t != TET_CELL_SILVER) continue;
            uint8_t tile = tet_cube_tile(r, c, tet_pid[r][c]);
            uint8_t pal  = (t == TET_CELL_GOLD) ? PAL_MARK_B : PAL_MARK_A;
            if (tet_forge_tm >= 18) {
                tile = (tet_forge_tm & 2) ? TILE_SWEPT_A : tile;
                pal  = PAL_FLASH;
            } else {
                uint8_t diag = (uint8_t)(dr + dc);
                uint8_t wave = (uint8_t)(17 - tet_forge_tm);
                if (diag == wave || (diag + 1) == wave) {
                    pal  = PAL_FLASH;
                    tile = TILE_SWEPT_A;
                }
            }
            if (vis_tet_t[r][c] != tile || vis_tet_p[r][c] != pal) {
                vis_tet_t[r][c] = tile;
                vis_tet_p[r][c] = pal;
                put_tile((uint8_t)(TET_ORIGIN_X + c), sy, tile, pal);
            }
        }
    }
}

static void redraw_tetris_hud_and_side(void) {
    static uint8_t l_skin = 0xFF, l_ban = 0xFF;
    if (last_hud_meta_dirty) {
        l_skin = 0xFF; l_ban = 0xFF;
        last_hud_meta_dirty = 0;
    }

    if (score != last_score) {
        last_score = score;
        draw_u32(3, 0, score, 6, PAL_UI);
    }
    if (hi_score != last_hi) {
        last_hi = hi_score;
        draw_u32(13, 0, hi_score, 6, PAL_RAIL);
    }

    if (tet_side_dirty) {
        draw_tet_mini_piece(0,  2, tet_hold_shape);
        draw_tet_mini_piece(16, 2, tet_next[0]);
        draw_tet_mini_piece(16, 6, tet_next[1]);

        draw_u8_2d(2, 7,  (tet_gold_cubes > 99) ? 99 : (uint8_t)tet_gold_cubes, PAL_FLASH);
        draw_u8_2d(2, 10, (tet_silver_cubes > 99) ? 99 : (uint8_t)tet_silver_cubes, PAL_UI);
        draw_u32(16, 11, tet_lines, 4, PAL_RAIL);
        if (time_attack_flag) {
            uint8_t secs = (uint8_t)(time_frames / 60u);
            draw_str(16, 12, "T:", PAL_UI);
            draw_u8_2d(18, 12, secs, (secs <= 10) ? PAL_FLASH : PAL_RAIL);
        } else {
            draw_str(16, 12, "LV", PAL_UI);
            draw_u8_2d(18, 12, level, PAL_FLASH);
        }
        tet_side_dirty = 0;
    }

    uint8_t ban_active = (banner_timer > 0) ? 1 : 0;
    if (ban_active) {
        if (l_ban != banner_seq) {
            l_ban = banner_seq;
            draw_str(0, 17, banner_text, PAL_FLASH);
        }
    } else if (l_ban != 0xFE || cur_skin != l_skin) {
        l_ban = 0xFE;
        l_skin = cur_skin;
        draw_str(0, 17, cur_skin_name, PAL_RAIL);
        draw_str(10, 17, " BPM", PAL_UI);
        draw_u8_3d(14, 17, cur_skin_bpm, PAL_FLASH);
        draw_str(17, 17, "  ", PAL_UI);
        put_tile(19, 17, audio_muted ? TILE_MUTE_ICON : TILE_NOTE, PAL_FLASH);
    }
}

static void update_tetris_sprites_and_eq(void) {
    /* Live 4-channel mini EQ on right sidebar row 15 cols 16..19 */
    for (uint8_t ch = 0; ch < 4; ch++) {
        uint8_t lvl = audio_ch_level[ch];
        if (lvl > 7) lvl = 7;
        if (lvl != last_eq[ch]) {
            last_eq[ch] = lvl;
            put_tile((uint8_t)(16 + ch), 15, (uint8_t)(TILE_EQ_0 + lvl), PAL_FLASH);
        }
    }

    /* Beat pulse orbs on left sidebar row 15 cols 1..2 */
    uint8_t orb = (audio_beat_pulse >= 5) ? TILE_BEAT_LIT : TILE_BEAT_DIM;
    if (orb != last_orb) {
        last_orb = orb;
        put_tile(1, 15, orb, PAL_FLASH);
        put_tile(2, 15, orb, PAL_FLASH);
    }

    /* ---- OAM 0..3: Active Falling Tetromino + OAM 4..7: Ghost Silhouette! ---- */
    int8_t cx[4], cy[4];
    bank0_tet_get_cells(tet_cur_shape, tet_cur_rot, cx, cy);
    uint8_t opal = tet_shape_opal(tet_cur_shape);
    /* Crisp tactile lock-in pulse in final 10 frames of the 30-frame ground slide window */
    if (tet_lock_tm >= 20 && (tet_lock_tm & 2)) opal = 5;

    for (uint8_t i = 0; i < 4; i++) {
        int8_t bx = (int8_t)(tet_cur_x + cx[i]);
        int8_t by = (int8_t)(tet_cur_y + cy[i]);
        if (by >= 0 && by < TET_H) {
            SET_OAM(i, (uint8_t)((TET_ORIGIN_X + bx) * 8 + 8),
                       (uint8_t)((TET_ORIGIN_Y + by) * 8 + 16), SPR_TET_BLK, opal);
        } else {
            HIDE_OAM(i);
        }

        int8_t gy = (int8_t)(tet_ghost_y + cy[i]);
        if (gy >= 0 && gy < TET_H && tet_ghost_y > tet_cur_y) {
            SET_OAM((uint8_t)(4 + i), (uint8_t)((TET_ORIGIN_X + bx) * 8 + 8),
                                      (uint8_t)((TET_ORIGIN_Y + gy) * 8 + 16), SPR_TET_GHOST, 5);
        } else {
            HIDE_OAM((uint8_t)(4 + i));
        }
    }

    /* ---- OAM 8..15: Sparkle Particles ---- */
    for (uint8_t i = 0; i < MAX_SPARKLES; i++) {
        uint8_t sidx = (uint8_t)(8 + i);
        if (sparkles[i].timer > 0) {
            SET_OAM(sidx, sparkles[i].x, sparkles[i].y,
                    (sparkles[i].timer > 7) ? SPR_SPARK_1 : SPR_SPARK_2, 1);
        } else {
            HIDE_OAM(sidx);
        }
    }
}

/* ============================================================================
 * 2048 PUZZLE SCREEN (Chunky 4x3 Rounded Neon Cards!)
 * ============================================================================ */
static const char g2048_labels[14][5] = {
    "    ", " 2  ", " 4  ", " 8  ",
    " 16 ", " 32 ", " 64 ", "128 ",
    "256 ", "512 ", "1024", "2048",
    "4096", "8192",
};

static uint8_t g2048_exp_pal(uint8_t e) {
    if (e == 0)  return PAL_WELL;
    if (e <= 2)  return PAL_BLK_A;   /* 2, 4: Cool Ice Cyan */
    if (e <= 4)  return PAL_BLK_B;   /* 8, 16: Sunset Coral/Orange */
    if (e <= 6)  return PAL_RAIL;    /* 32, 64: Neon Violet/Accent */
    if (e <= 8)  return PAL_MARK_A;  /* 128, 256: Metallic Silver! */
    if (e <= 10) return PAL_MARK_B;  /* 512, 1024: Blazing 24K Gold! */
    return PAL_FLASH;                /* 2048+: Hypernova Electric! */
}

static void draw_2048_card(uint8_t r, uint8_t c, uint8_t exp, uint8_t pop_stage, uint8_t spawn_stage) {
    uint8_t ox = (uint8_t)(2 + c * 4);
    uint8_t oy = (uint8_t)(3 + r * 3);

    if (exp == 0) {
        for (uint8_t dy = 0; dy < 3; dy++) {
            for (uint8_t dx = 0; dx < 4; dx++) {
                put_tile((uint8_t)(ox + dx), (uint8_t)(oy + dy), TILE_WELL_EMPTY, PAL_WELL);
            }
        }
        return;
    }

    if (exp > 13) exp = 13;

    /* Spawn Materialize Stage 1: glowing core expanding inside slot! */
    if (spawn_stage == 1) {
        for (uint8_t dy = 0; dy < 3; dy++) {
            for (uint8_t dx = 0; dx < 4; dx++) {
                put_tile((uint8_t)(ox + dx), (uint8_t)(oy + dy), TILE_WELL_EMPTY, PAL_WELL);
            }
        }
        put_tile((uint8_t)(ox + 1), (uint8_t)(oy + 1), TILE_BEAT_LIT, PAL_FLASH);
        put_tile((uint8_t)(ox + 2), (uint8_t)(oy + 1), TILE_BEAT_LIT, PAL_FLASH);
        return;
    }

    /* Merge Pop Flash: blazing PAL_FLASH highlight for 5 frames on fresh merge! */
    uint8_t pal = (pop_stage == 1) ? PAL_FLASH : g2048_exp_pal(exp);
    const char *lbl = g2048_labels[exp];

    /* Top bevel row */
    put_tile(ox,     oy, TILE_CARD_TL, pal);
    put_tile(ox + 1, oy, TILE_CARD_T,  pal);
    put_tile(ox + 2, oy, TILE_CARD_T,  pal);
    put_tile(ox + 3, oy, TILE_CARD_TR, pal);

    /* Middle value row (crisp centered digits inside closed neon card!) */
    for (uint8_t dx = 0; dx < 4; dx++) {
        char ch = lbl[dx];
        uint8_t t;
        if (ch != ' ')      t = char_to_tile(ch);
        else if (dx == 0)   t = TILE_CARD_ML;
        else if (dx == 3)   t = TILE_CARD_MR;
        else                t = TILE_EMPTY;
        put_tile((uint8_t)(ox + dx), (uint8_t)(oy + 1), t, pal);
    }

    /* Bottom bevel row */
    put_tile(ox,     oy + 2, TILE_CARD_BL, pal);
    put_tile(ox + 1, oy + 2, TILE_CARD_B,  pal);
    put_tile(ox + 2, oy + 2, TILE_CARD_B,  pal);
    put_tile(ox + 3, oy + 2, TILE_CARD_BR, pal);
}

static void draw_2048_static(void) {
    hide_all_sprites();
    clear_screen(TILE_EMPTY, PAL_UI);

    /* Row 0: SC 000000  HI 000000 */
    draw_str(0,  0, "SC", PAL_UI);
    draw_str(10, 0, "HI", PAL_UI);

    /* Row 2 & Row 15: Beat-reactive neon frame around 4x4 grid (cols 2..17, rows 3..14) */
    for (uint8_t x = 1; x <= 18; x++) {
        put_tile(x, 2,  TILE_SCANLINE, PAL_RAIL);
        put_tile(x, 15, TILE_RAIL_B,   PAL_RAIL);
    }
    for (uint8_t y = 3; y <= 14; y++) {
        put_tile(1,  y, TILE_RAIL_L, PAL_RAIL);
        put_tile(18, y, TILE_RAIL_R, PAL_RAIL);
    }

    /* Row 16: Live 4-channel EQ + Controls */
    draw_str(7, 16, "B:UNDO", PAL_UI);
    draw_str(14, 16, "SL:SKN", PAL_RAIL);

    g2048_dirty = 1;
    hud_dirty   = 1;
}

static void redraw_2048_board(void) {
    for (uint8_t r = 0; r < 4; r++) {
        for (uint8_t c = 0; c < 4; c++) {
            uint8_t e = g2048_grid[r][c];
            uint8_t pop_stage   = (g2048_pop[r][c] > 5) ? 1 : 0;
            uint8_t spawn_stage = (g2048_spawn_tm > 4 && r == g2048_spawn_r && c == g2048_spawn_c) ? 1 : 0;
            uint8_t key = (uint8_t)(e | (pop_stage << 5) | (spawn_stage << 6));
            if (vis_2048[r][c] != key) {
                vis_2048[r][c] = key;
                draw_2048_card(r, c, e, pop_stage, spawn_stage);
            }
        }
    }
}

static void redraw_2048_hud(void) {
    static uint8_t l_skin = 0xFF, l_ban = 0xFF, l_sec = 0xFF;
    static uint16_t l_max = 0xFFFF;
    if (last_hud_meta_dirty) {
        l_skin = 0xFF; l_ban = 0xFF; l_sec = 0xFF; l_max = 0xFFFF;
        last_hud_meta_dirty = 0;
    }

    if (score != last_score) {
        last_score = score;
        draw_u32(3, 0, score, 6, PAL_UI);
    }
    if (hi_score != last_hi) {
        last_hi = hi_score;
        draw_u32(13, 0, hi_score, 6, PAL_RAIL);
    }

    uint8_t secs = time_attack_flag ? (uint8_t)(time_frames / 60u) : 0xFE;
    if (g2048_max_tile != l_max || cur_skin != l_skin || secs != l_sec) {
        l_max = g2048_max_tile;
        l_sec = secs;
        draw_str(0, 1, "2048 ", PAL_FLASH);
        draw_str(5, 1, "MAX:", PAL_UI);
        draw_u32(9, 1, g2048_max_tile, 4, PAL_RAIL);
        if (time_attack_flag) {
            draw_str(14, 1, "T:", PAL_UI);
            draw_u8_2d(16, 1, secs, (secs <= 10) ? PAL_FLASH : PAL_RAIL);
            put_tile(18, 1, char_to_tile('S'), PAL_UI);
        } else {
            draw_str(14, 1, "B:", PAL_UI);
            draw_u8_3d(16, 1, cur_skin_bpm, PAL_FLASH);
        }
        put_tile(19, 1, audio_muted ? TILE_MUTE_ICON : TILE_NOTE, PAL_FLASH);
    }

    uint8_t ban_active = (banner_timer > 0) ? 1 : 0;
    if (ban_active) {
        if (l_ban != banner_seq) {
            l_ban = banner_seq;
            draw_str(0, 17, banner_text, PAL_FLASH);
        }
    } else if (l_ban != 0xFE || cur_skin != l_skin) {
        l_ban = 0xFE;
        l_skin = cur_skin;
        draw_str(0, 17, "SKIN: ", PAL_UI);
        draw_str(6, 17, cur_skin_name, PAL_RAIL);
        draw_str(16, 17, "    ", PAL_UI);
    }
}

static void update_2048_sprites_and_eq(void) {
    /* Live 4-channel mini EQ on row 16 cols 1..4 */
    for (uint8_t ch = 0; ch < 4; ch++) {
        uint8_t lvl = audio_ch_level[ch];
        if (lvl > 7) lvl = 7;
        if (lvl != last_eq[ch]) {
            last_eq[ch] = lvl;
            put_tile((uint8_t)(1 + ch), 16, (uint8_t)(TILE_EQ_0 + lvl), PAL_FLASH);
        }
    }

    uint8_t orb = (audio_beat_pulse >= 5) ? TILE_BEAT_LIT : TILE_BEAT_DIM;
    if (orb != last_orb) {
        last_orb = orb;
        put_tile(0,  2, orb, PAL_FLASH);
        put_tile(19, 2, orb, PAL_FLASH);
    }

    for (uint8_t i = 0; i < MAX_SPARKLES; i++) {
        if (sparkles[i].timer > 0) {
            SET_OAM(i, sparkles[i].x, sparkles[i].y,
                    (sparkles[i].timer > 7) ? SPR_SPARK_1 : SPR_SPARK_2, 1);
        } else {
            HIDE_OAM(i);
        }
    }
}

/* ============================================================================
 * COLUMNS (6-JEWEL TEMPLE MATCH-3 + MAGIC JEWEL + CHAINS) SCREEN
 * ============================================================================ */
static uint8_t col_gem_bg_pal(uint8_t g) {
    /* 1=Ruby(2), 2=Emerald(3), 3=Sapphire(4), 4=Topaz(5), 5=Amethyst(6), 6=Pearl(0), 7=Magic(cycling) */
    static const uint8_t tbl[8] = {
        PAL_WELL, PAL_BLK_A, PAL_BLK_B, PAL_MARK_A, PAL_MARK_B, PAL_FLASH, PAL_UI, PAL_FLASH
    };
    if (g == COL_GEM_MAGIC) return (uint8_t)(PAL_BLK_A + ((frame_counter >> 2) & 3));
    return tbl[g & 7];
}

static uint8_t col_gem_bg_tile(uint8_t g) {
    if (g == COL_EMPTY) return TILE_WELL_EMPTY;
    if (g <= 6) return (uint8_t)(TILE_GEM_1 + (g - 1));
    return TILE_GEM_MAGIC;
}

static void draw_columns_static(void) {
    hide_all_sprites();
    clear_screen(TILE_EMPTY, PAL_UI);

    /* Row 0: SC 000000  HI 000000 */
    draw_str(0,  0, "SC", PAL_UI);
    draw_str(10, 0, "HI", PAL_UI);

    /* Row 1: Temple crown lintel (clean breathing space above NEXT & GEMS!) */
    for (uint8_t x = 6; x <= 13; x++) put_tile(x, 1, TILE_SCANLINE, PAL_RAIL);

    /* Left & Right Temple Rails (col 6 & col 13, rows 2..15) + Floor Pedestal (row 16) */
    for (uint8_t y = 2; y <= 15; y++) {
        put_tile(6,  y, TILE_RAIL_L, PAL_RAIL);
        put_tile(13, y, TILE_RAIL_R, PAL_RAIL);
    }
    for (uint8_t x = 6; x <= 13; x++) {
        put_tile(x, 16, TILE_RAIL_B, PAL_RAIL);
    }

    /* Left Sidebar (cols 1..4): NEXT 3-gem shrine + Chain badges */
    draw_str(1, 2, "NEXT", PAL_FLASH);
    draw_box(2, 3, 3, 5, PAL_RAIL);
    draw_str(1, 9,  "CHN", PAL_UI);
    draw_str(1, 12, "MAX", PAL_UI);

    /* Right Sidebar (cols 15..18): GEMS + LV/TIME + Controls + 4-ch EQ */
    draw_str(15, 2, "GEMS", PAL_UI);
    draw_str(15, 8, "A:CY", PAL_WELL);
    draw_str(15, 9, "B:RV", PAL_WELL);
    draw_str(15, 10,"U:DR", PAL_WELL);

    col_board_dirty = 1;
    col_side_dirty  = 1;
    hud_dirty       = 1;
}

static void redraw_columns_board(void) {
    uint8_t strobe = (col_phase == COL_PHASE_FLASH && ((col_flash_tm >> 1) & 1)) ? 1 : 0;
    for (uint8_t r = 0; r < COL_H; r++) {
        uint8_t sy = (uint8_t)(COL_OY + r);
        for (uint8_t c = 0; c < COL_W; c++) {
            uint8_t cell = col_board[r][c];
            uint8_t g    = cell & COL_GEM_MASK;
            uint8_t key  = cell;
            if ((cell & COL_MATCH_BIT) && strobe) key |= 0x40;
            if (g == COL_GEM_MAGIC) key = (uint8_t)(0x20 | ((frame_counter >> 2) & 3));

            if (vis_col[r][c] != key) {
                vis_col[r][c] = key;
                if (g == COL_EMPTY) {
                    put_tile((uint8_t)(COL_OX + c), sy, TILE_WELL_EMPTY, PAL_WELL);
                } else if ((cell & COL_MATCH_BIT) && strobe) {
                    put_tile((uint8_t)(COL_OX + c), sy, TILE_GEM_MAGIC, PAL_FLASH);
                } else {
                    put_tile((uint8_t)(COL_OX + c), sy, col_gem_bg_tile(g), col_gem_bg_pal(g));
                }
            }
        }
    }
}

static void redraw_columns_hud_and_side(void) {
    static uint8_t l_skin = 0xFF, l_ban = 0xFF;
    if (last_hud_meta_dirty) {
        l_skin = 0xFF; l_ban = 0xFF;
        last_hud_meta_dirty = 0;
    }

    if (score != last_score) {
        last_score = score;
        draw_u32(3, 0, score, 6, PAL_UI);
    }
    if (hi_score != last_hi) {
        last_hi = hi_score;
        draw_u32(13, 0, hi_score, 6, PAL_RAIL);
    }

    if (col_side_dirty) {
        /* NEXT 3-gem vertical pillar inside left box (col 3, rows 4..6) */
        for (uint8_t k = 0; k < 3; k++) {
            uint8_t g = col_next[k];
            put_tile(3, (uint8_t)(4 + k), col_gem_bg_tile(g), col_gem_bg_pal(g));
        }

        /* Current & Max Chain badges */
        put_tile(1, 10, TILE_MUL, (col_chain >= 2) ? PAL_FLASH : PAL_RAIL);
        draw_u8_2d(2, 10, col_chain, (col_chain >= 2) ? PAL_FLASH : PAL_RAIL);
        put_tile(1, 13, TILE_MUL, PAL_RAIL);
        draw_u8_2d(2, 13, col_max_chain, PAL_UI);

        /* Right sidebar GEMS + LV/TIME */
        draw_u32(15, 3, col_gems_cleared, 4, PAL_RAIL);
        if (time_attack_flag) {
            uint8_t secs = (uint8_t)(time_frames / 60u);
            draw_str(15, 5, "TIME", PAL_UI);
            draw_u8_2d(16, 6, secs, (secs <= 10) ? PAL_FLASH : PAL_RAIL);
            put_tile(18, 6, char_to_tile('S'), PAL_UI);
        } else {
            draw_str(15, 5, "LV  ", PAL_UI);
            draw_u8_2d(15, 6, level, PAL_FLASH);
            draw_str(17, 6, "  ", PAL_UI);
        }
        col_side_dirty = 0;
    }

    uint8_t ban_active = (banner_timer > 0) ? 1 : 0;
    if (ban_active) {
        if (l_ban != banner_seq) {
            l_ban = banner_seq;
            draw_str(0, 17, banner_text, PAL_FLASH);
        }
    } else if (l_ban != 0xFE || cur_skin != l_skin) {
        l_ban = 0xFE;
        l_skin = cur_skin;
        draw_str(0, 17, cur_skin_name, PAL_RAIL);
        draw_str(10, 17, " BPM", PAL_UI);
        draw_u8_3d(14, 17, cur_skin_bpm, PAL_FLASH);
        draw_str(17, 17, "  ", PAL_UI);
        put_tile(19, 17, audio_muted ? TILE_MUTE_ICON : TILE_NOTE, PAL_FLASH);
    }
}

static void update_columns_sprites_and_eq(void) {
    /* Live 4-channel mini EQ on right sidebar row 14 cols 15..18 */
    for (uint8_t ch = 0; ch < 4; ch++) {
        uint8_t lvl = audio_ch_level[ch];
        if (lvl > 7) lvl = 7;
        if (lvl != last_eq[ch]) {
            last_eq[ch] = lvl;
            put_tile((uint8_t)(15 + ch), 14, (uint8_t)(TILE_EQ_0 + lvl), PAL_FLASH);
        }
    }

    /* Beat pulse orbs on row 15 flanking the temple rails */
    uint8_t orb = (audio_beat_pulse >= 5) ? TILE_BEAT_LIT : TILE_BEAT_DIM;
    if (orb != last_orb) {
        last_orb = orb;
        put_tile(2,  15, orb, PAL_FLASH);
        put_tile(3,  15, orb, PAL_FLASH);
        put_tile(16, 15, orb, PAL_FLASH);
        put_tile(17, 15, orb, PAL_FLASH);
    }

    /* Animate Magic Jewel shimmer in NEXT box & board */
    if (col_next[0] == COL_GEM_MAGIC && (frame_counter & 3) == 0) {
        for (uint8_t k = 0; k < 3; k++) {
            put_tile(3, (uint8_t)(4 + k), TILE_GEM_MAGIC, col_gem_bg_pal(COL_GEM_MAGIC));
        }
    }

    /* ---- OAM 0..2: Active 3-Gem Falling Pillar (only during FALL phase) ---- */
    if (col_phase == COL_PHASE_FALL) {
        uint8_t px = (uint8_t)((COL_OX + col_cur_x) * 8 + 8);
        for (uint8_t k = 0; k < 3; k++) {
            int8_t by = (int8_t)(col_cur_y + (int8_t)k);
            if (by >= 0 && by < COL_H) {
                uint8_t g = col_cur[k];
                uint8_t spr, opal;
                if (g == COL_GEM_MAGIC) {
                    spr  = SPR_GEM_MAGIC;
                    opal = (uint8_t)(((frame_counter >> 2) + k) % 6);
                } else {
                    spr  = (uint8_t)(SPR_GEM_1 + (g - 1));
                    opal = (uint8_t)(g - 1);
                }
                uint8_t py = (uint8_t)((COL_OY + by) * 8 + 16 + col_cur_sub_y);
                SET_OAM(k, px, py, spr, opal);
            } else {
                HIDE_OAM(k);
            }
        }
        /* OAM 3: Drop-guide chevron on floor pedestal beneath active column */
        SET_OAM(3, px, (uint8_t)(16 * 8 + 13), SPR_GUIDE_TICK, 3);
    } else {
        HIDE_OAM(0); HIDE_OAM(1); HIDE_OAM(2); HIDE_OAM(3);
    }

    /* ---- OAM 4..11: Radial Burst Sparkles ---- */
    for (uint8_t i = 0; i < MAX_SPARKLES; i++) {
        uint8_t sidx = (uint8_t)(4 + i);
        if (sparkles[i].timer > 0) {
            SET_OAM(sidx, sparkles[i].x, sparkles[i].y,
                    (sparkles[i].timer > 7) ? SPR_SPARK_1 : SPR_SPARK_2, 3);
        } else {
            HIDE_OAM(sidx);
        }
    }
}

/* ============================================================================
 * ARCADE INITIALS ENTRY SCREEN & HIGH SCORES HALL OF FAME
 * ============================================================================ */
static void draw_initials_static(void) {
    hide_all_sprites();
    clear_screen(TILE_AMBIENT, PAL_UI);

    for (uint8_t x = 0; x < 20; x++) {
        put_tile(x, 0,  TILE_SCANLINE, PAL_RAIL);
        put_tile(x, 16, TILE_DIVIDER,  PAL_RAIL);
    }

    draw_box(1, 1, 18, 14, PAL_RAIL);
    draw_str(2, 2, "* HIGH SCORE! *", PAL_FLASH);
    draw_str(3, 3, lb_titles[pending_lb], PAL_RAIL);

    draw_str(3, 5, "RANK:", PAL_UI);
    put_tile(8, 5, (uint8_t)(TILE_DIGIT_0 + (pending_rank + 1)), PAL_FLASH);
    draw_str(10, 5, "SC", PAL_UI);
    draw_u32(12, 5, score, 6, PAL_RAIL);

    draw_str(3, 7, "ENTER INITIALS:", PAL_UI);
    draw_str(2, 13, "U/D:CHR  ST:SAVE", PAL_UI);
    draw_str(1, 17, "A:NEXT/OK  B:BACK ", PAL_UI);
}

static void update_initials_dynamic(void) {
    static const uint8_t sx[3] = { 6, 9, 12 };
    uint8_t blink = (uint8_t)((frame_counter >> 4) & 1);

    for (uint8_t i = 0; i < 3; i++) {
        uint8_t x = sx[i];
        uint8_t active = (i == entry_slot);

        /* Active slot indicator above & below */
        put_tile(x, 9,  active ? (blink ? TILE_BEAT_LIT : TILE_BEAT_DIM) : TILE_EMPTY, PAL_FLASH);
        put_tile(x, 11, active ? TILE_SCANLINE : TILE_DIVIDER, active ? PAL_FLASH : PAL_WELL);

        /* Character glyph */
        put_tile(x, 10, char_to_tile(entry_initials[i]), active ? PAL_FLASH : PAL_RAIL);
    }
}

static void draw_highscores_static(void) {
    hide_all_sprites();
    clear_screen(TILE_AMBIENT, PAL_UI);

    for (uint8_t x = 0; x < 20; x++) {
        put_tile(x, 0,  TILE_SCANLINE, PAL_RAIL);
        put_tile(x, 16, TILE_DIVIDER,  PAL_RAIL);
    }

    draw_str(2, 1, "* HALL OF FAME *", PAL_FLASH);
    draw_box(1, 2, 18, 13, PAL_RAIL);

    /* Trophy stats footer inside box */
    for (uint8_t x = 2; x < 18; x++) put_tile(x, 10, TILE_DIVIDER, PAL_RAIL);
    draw_str(2, 11, "GOLD:", PAL_UI);
    draw_u8_2d(7, 11, (save_data.best_gold > 99) ? 99 : (uint8_t)save_data.best_gold, PAL_FLASH);
    draw_str(11, 11, "SILV:", PAL_UI);
    draw_u8_2d(16, 11, (save_data.best_silver > 99) ? 99 : (uint8_t)save_data.best_silver, PAL_RAIL);

    draw_str(2, 12, "2048:", PAL_UI);
    draw_u32(7, 12, save_data.best_tile_2048, 4, PAL_FLASH);
    draw_str(12, 12, "CH:", PAL_UI);
    draw_u8_2d(15, 12, (save_data.best_chain_col > 99) ? 99 : save_data.best_chain_col, PAL_RAIL);

    draw_str(1, 17, "L/R:MODE   B:TITLE", PAL_UI);
}

static void update_highscores_dynamic(void) {
    if (!hud_dirty) return;
    hud_dirty = 0;

    draw_u8_2d(2, 3, (uint8_t)(hs_lb_cursor + 1), PAL_FLASH);
    draw_str(4, 3, "/08", PAL_UI);
    draw_str(3, 4, lb_titles[hs_lb_cursor], PAL_RAIL);

    static const char rank_lbl[3][4] = { "1ST", "2ND", "3RD" };
    for (uint8_t r = 0; r < LB_TOP_N; r++) {
        uint8_t y = (uint8_t)(6 + r);
        uint8_t pal = (r == 0) ? PAL_FLASH : (r == 1) ? PAL_RAIL : PAL_UI;
        draw_str(2,  y, rank_lbl[r], pal);
        draw_str(6,  y, save_data.lb[hs_lb_cursor][r].initials, pal);
        draw_u32(11, y, save_data.lb[hs_lb_cursor][r].score, 6, pal);
    }
}

/* ============================================================================
 * PAUSE & GAME OVER OVERLAYS
 * ============================================================================ */
static void draw_pause_screen(void) {
    hide_all_sprites();
    draw_box(4, 5, 12, 8, PAL_RAIL);
    draw_str(7,  6, "PAUSED",  PAL_FLASH);
    draw_str(7,  8, "RESUME",  PAL_UI);
    draw_str(7,  9, "RESTART", PAL_UI);
    draw_str(7, 10, "TITLE",   PAL_UI);
}

static void update_pause_dynamic(void) {
    for (uint8_t i = 0; i < 3; i++) {
        put_tile(6, (uint8_t)(8 + i), (i == pause_cursor) ? TILE_ARROW : TILE_EMPTY, PAL_FLASH);
    }
}

static void draw_gameover_screen(void) {
    hide_all_sprites();
    clear_screen(TILE_AMBIENT, PAL_UI);

    for (uint8_t x = 0; x < 20; x++) {
        put_tile(x, 0,  TILE_SCANLINE, PAL_RAIL);
        put_tile(x, 16, TILE_DIVIDER,  PAL_RAIL);
    }

    draw_box(1, 1, 18, 14, PAL_RAIL);
    if (time_up_flag) {
        draw_str(4, 2, "* TIME UP! *", PAL_FLASH);
    } else if (game_mode == MODE_CUBE_TETRIS) {
        draw_str(4, 2, "CUBE TETRIS!", PAL_FLASH);
    } else if (game_mode == MODE_2048) {
        draw_str(4, 2, "2048 RESULT!", PAL_FLASH);
    } else if (game_mode == MODE_COLUMNS) {
        draw_str(4, 2, "  COLUMNS!  ", PAL_FLASH);
    } else {
        draw_str(5, 2, "GAME OVER!", PAL_FLASH);
    }

    draw_str(3, 4, "SCORE:", PAL_UI);
    draw_u32(10, 4, score, 6, PAL_RAIL);

    if (game_mode == MODE_CUBE_TETRIS) {
        draw_str(3, 5, "G:", PAL_UI);
        draw_u8_2d(5, 5, (tet_gold_cubes > 99) ? 99 : (uint8_t)tet_gold_cubes, PAL_FLASH);
        draw_str(8, 5, "S:", PAL_UI);
        draw_u8_2d(10, 5, (tet_silver_cubes > 99) ? 99 : (uint8_t)tet_silver_cubes, PAL_RAIL);
        draw_str(13, 5, "L:", PAL_UI);
        draw_u8_2d(15, 5, (tet_lines > 99) ? 99 : (uint8_t)tet_lines, PAL_UI);
    } else if (game_mode == MODE_2048) {
        draw_str(3, 5, "MAX:", PAL_UI);
        draw_u32(7, 5, g2048_max_tile, 4, PAL_FLASH);
        draw_str(12, 5, "MV:", PAL_UI);
        draw_u8_2d(15, 5, (g2048_moves > 99) ? 99 : g2048_moves, PAL_UI);
    } else if (game_mode == MODE_COLUMNS) {
        draw_str(3, 5, "GEMS:", PAL_UI);
        draw_u32(8, 5, col_gems_cleared, 3, PAL_FLASH);
        draw_str(12, 5, "CH:x", PAL_UI);
        draw_u8_2d(16, 5, col_max_chain, PAL_RAIL);
    } else {
        draw_str(3, 5, "LV:", PAL_UI);
        draw_u8_2d(6, 5, level, PAL_UI);
        draw_str(10, 5, "CLR:", PAL_UI);
        draw_u8_2d(14, 5, (total_cleared > 99) ? 99 : (uint8_t)total_cleared, PAL_UI);
    }

    /* Persistent Top-3 Arcade Leaderboard for this mode! */
    for (uint8_t x = 2; x < 18; x++) put_tile(x, 7, TILE_DIVIDER, PAL_RAIL);
    draw_str(3, 8, lb_titles[pending_lb], PAL_RAIL);

    static const char rlbl[3][3] = { "1.", "2.", "3." };
    for (uint8_t r = 0; r < LB_TOP_N; r++) {
        uint8_t y = (uint8_t)(10 + r);
        uint8_t pal = (r == pending_rank) ? PAL_FLASH : (r == 0) ? PAL_RAIL : PAL_UI;
        draw_str(3,  y, rlbl[r], pal);
        draw_str(6,  y, save_data.lb[pending_lb][r].initials, pal);
        draw_u32(11, y, save_data.lb[pending_lb][r].score, 6, pal);
    }

    draw_str(1, 17, "A:RETRY    B:TITLE", PAL_UI);
}

/* ============================================================================
 * PUBLIC RENDER ENTRYPOINTS (Called safely via Bank-0 trampolines)
 * ============================================================================ */
void render_init_screen(uint8_t state) {
    reset_render_caches();
    switch (state) {
        case STATE_TITLE:       draw_title_static();       break;
        case STATE_SKIN_SELECT: draw_skin_select_static(); break;
        case STATE_PLAYING:     draw_gameplay_static();    break;
        case STATE_TETRIS:      draw_tetris_static();      break;
        case STATE_2048:        draw_2048_static();        break;
        case STATE_COLUMNS:     draw_columns_static();     break;
        case STATE_INITIALS:    draw_initials_static();    break;
        case STATE_HIGHSCORES:  draw_highscores_static();  break;
        case STATE_PAUSED:      draw_pause_screen();       break;
        case STATE_GAMEOVER:    draw_gameover_screen();    break;
        case STATE_JUKEBOX:     draw_jukebox_static();     break;
        default: break;
    }
    hud_dirty       = 1;
    board_dirty     = 1;
    next_dirty      = 1;
    tet_board_dirty = 1;
    tet_side_dirty  = 1;
    g2048_dirty     = 1;
    col_board_dirty = 1;
    col_side_dirty  = 1;
}

void render_frame(void) {
    switch (game_state) {
        case STATE_TITLE:
            update_title_dynamic();
            break;
        case STATE_SKIN_SELECT:
            update_skin_select_dynamic();
            break;
        case STATE_PLAYING:
            if (board_dirty) {
                redraw_board();
                board_dirty = 0;
            }
            if (next_dirty) {
                redraw_next_queue();
                next_dirty = 0;
            }
            if (hud_dirty) {
                redraw_hud();
                hud_dirty = 0;
            }
            update_gameplay_sprites_and_eq();
            break;
        case STATE_TETRIS:
            if (tet_board_dirty) {
                redraw_tetris_board();
                tet_board_dirty = 0;
            } else if (tet_forge_tm > 8) {
                redraw_tetris_forge_box();
            }
            if (hud_dirty || tet_side_dirty) {
                redraw_tetris_hud_and_side();
                hud_dirty = 0;
            }
            update_tetris_sprites_and_eq();
            break;
        case STATE_2048:
            if (g2048_dirty) {
                redraw_2048_board();
                g2048_dirty = 0;
            }
            if (hud_dirty) {
                redraw_2048_hud();
                hud_dirty = 0;
            }
            update_2048_sprites_and_eq();
            break;
        case STATE_COLUMNS:
            if (col_board_dirty) {
                redraw_columns_board();
                col_board_dirty = 0;
            }
            if (hud_dirty || col_side_dirty) {
                redraw_columns_hud_and_side();
                hud_dirty = 0;
            }
            update_columns_sprites_and_eq();
            break;
        case STATE_INITIALS:
            update_initials_dynamic();
            break;
        case STATE_HIGHSCORES:
            update_highscores_dynamic();
            break;
        case STATE_PAUSED:
            update_pause_dynamic();
            break;
        case STATE_JUKEBOX:
            update_jukebox_dynamic();
            break;
        case STATE_GAMEOVER:
        default:
            break;
    }
}
