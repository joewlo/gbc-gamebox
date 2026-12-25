#pragma bank 19
#include <gb/gb.h>
#include <gb/cgb.h>
#include "bb_hud.h"
#include "bb_gfx_data.h"
#include "bb_player.h"
#include "bb_trail_data.h"

uint8_t font_char_to_tile(char c) BANKED {
    if (c >= '0' && c <= '9') return (uint8_t)(FONT_TILE_0 + (c - '0'));
    if (c >= 'A' && c <= 'Z') return (uint8_t)(FONT_TILE_A + (c - 'A'));
    if (c >= 'a' && c <= 'z') return (uint8_t)(FONT_TILE_A + (c - 'a'));
    switch (c) {
        case ':': return FONT_TILE_COLON;
        case '.': return FONT_TILE_DOT;
        case '-': return FONT_TILE_DASH;
        case '+': return FONT_TILE_PLUS;
        case '%': return FONT_TILE_PCT;
        case '!': return FONT_TILE_EXCL;
        case '/': return FONT_TILE_SLASH;
        case '>': return FONT_TILE_GT;
        case '<': return FONT_TILE_LT;
        case '(': return FONT_TILE_LPAREN;
        case ')': return FONT_TILE_RPAREN;
        case '*': return FONT_TILE_DIAMOND;
        default:  return FONT_TILE_SPACE;
    }
}

void ui_print_map(uint16_t map_base, uint8_t tx, uint8_t ty, const char *str, uint8_t pal) BANKED {
    uint16_t off = ((uint16_t)ty << 5) + (uint16_t)tx;
    volatile uint8_t *tptr = (volatile uint8_t *)(map_base + off);
    uint8_t lcd_on = (LCDC_REG & LCDCF_ON) ? 1 : 0;
    while (*str) {
        uint8_t tid = font_char_to_tile(*str++);
        if (lcd_on) {
            __critical {
                while (STAT_REG & STATF_BUSY);
                VBK_REG = 0;
                *tptr = tid;
                VBK_REG = 1;
                *tptr = pal;
            }
        } else {
            VBK_REG = 0;
            *tptr = tid;
            VBK_REG = 1;
            *tptr = pal;
        }
        tptr++;
    }
    VBK_REG = 0;
}

void ui_clear_rect(uint16_t map_base, uint8_t tx, uint8_t ty, uint8_t w, uint8_t h, uint8_t tile, uint8_t pal) BANKED {
    uint8_t lcd_on = (LCDC_REG & LCDCF_ON) ? 1 : 0;
    for (uint8_t r = 0; r < h; r++) {
        uint16_t off = ((uint16_t)(ty + r) << 5) + (uint16_t)tx;
        volatile uint8_t *tptr = (volatile uint8_t *)(map_base + off);
        for (uint8_t c = 0; c < w; c++) {
            if (lcd_on) {
                __critical {
                    while (STAT_REG & STATF_BUSY);
                    VBK_REG = 0;
                    *tptr = tile;
                    VBK_REG = 1;
                    *tptr = pal;
                }
            } else {
                VBK_REG = 0;
                *tptr = tile;
                VBK_REG = 1;
                *tptr = pal;
            }
            tptr++;
        }
    }
    VBK_REG = 0;
}

static uint8_t hud_row0[20];
static uint8_t hud_row1[20];

void hud_init(void) BANKED {
    ui_clear_rect(0x9C00U, 0, 0, 20, 2, FONT_TILE_SPACE, 0);
    for (uint8_t i = 0; i < 20; i++) {
        hud_row0[i] = FONT_TILE_SPACE;
        hud_row1[i] = FONT_TILE_SPACE;
    }
    hud_update();
}

static void write_2d(uint8_t *buf, uint8_t val) {
    uint8_t tens = 0;
    while (val >= 10) { val -= 10; tens++; }
    buf[0] = (uint8_t)(FONT_TILE_0 + tens);
    buf[1] = (uint8_t)(FONT_TILE_0 + val);
}

static void write_4d(uint8_t *buf, uint16_t val) {
    uint8_t d;
    d = 0; while (val >= 1000) { val -= 1000; d++; } buf[0] = (uint8_t)(FONT_TILE_0 + d);
    d = 0; while (val >= 100)  { val -= 100;  d++; } buf[1] = (uint8_t)(FONT_TILE_0 + d);
    d = 0; while (val >= 10)   { val -= 10;   d++; } buf[2] = (uint8_t)(FONT_TILE_0 + d);
    buf[3] = (uint8_t)(FONT_TILE_0 + (uint8_t)val);
}

void hud_update(void) BANKED {
    /* ---- ROW 0 (20 cols): "48K [=======] [A] 0:24.3" ----
     *   0..2 : Digital KM/H ("48K")
     *   3    : space
     *   4..10: 7-segment (14-step!) Analog Speedometer Bar (top 2 = crimson redline!)
     *   11   : space
     *   12   : Active Pedal Cadence Prompt Badge ('A' or 'B')
     *   13   : space
     *   14..19: Stopwatch ("0:24.3")
     */
    uint8_t kmh = player_get_speed_kmh();
    uint16_t elev = player_get_elev_ft();

    write_2d(&hud_row0[0], kmh);
    hud_row0[2] = font_char_to_tile('K');
    hud_row0[3] = FONT_TILE_SPACE;

    /* 14 speedometer half-steps across 7 tiles (5 km/h per half-step -> 0..70 km/h!) */
    uint8_t steps = 0;
    uint8_t tmp = kmh;
    while (tmp >= 5U && steps < 14U) { tmp -= 5U; steps++; }

    for (uint8_t seg = 0; seg < 7U; seg++) {
        uint8_t lo = (uint8_t)(seg << 1);
        uint8_t is_red = (seg >= 5U) ? 1U : 0U; /* 50+ km/h redline zone! */
        if (steps >= lo + 2U) {
            hud_row0[4U + seg] = is_red ? TILE_SPD_RED_FULL : TILE_SPD_FULL;
        } else if (steps == lo + 1U) {
            hud_row0[4U + seg] = is_red ? TILE_SPD_RED_HALF : TILE_SPD_HALF;
        } else {
            hud_row0[4U + seg] = TILE_SPD_EMPTY;
        }
    }

    hud_row0[11] = FONT_TILE_SPACE;
    hud_row0[12] = g_player.next_pedal ? TILE_PEDAL_B : TILE_PEDAL_A;
    hud_row0[13] = FONT_TILE_SPACE;
    hud_row0[14] = (uint8_t)(FONT_TILE_0 + g_player.clk_mins);
    hud_row0[15] = FONT_TILE_COLON;
    write_2d(&hud_row0[16], g_player.clk_secs);
    hud_row0[18] = FONT_TILE_DOT;
    hud_row0[19] = (uint8_t)(FONT_TILE_0 + g_player.clk_tenths);

    /* ---- ROW 1 (20 cols): "^1645F " + Callout OR Live Grade % & Rival Gap ---- */
    hud_row1[0] = TILE_HUD_MTN_ICON;
    write_4d(&hud_row1[1], elev);
    hud_row1[5] = font_char_to_tile('F');
    hud_row1[6] = FONT_TILE_SPACE;

    for (uint8_t i = 7; i < 20; i++) hud_row1[i] = FONT_TILE_SPACE;

    if (g_player.callout_timer > 0 && g_player.callout_buf[0] != '\0') {
        const char *s = g_player.callout_buf;
        uint8_t col = 7;
        while (*s && col < 20) {
            hud_row1[col++] = font_char_to_tile(*s++);
        }
    } else {
        uint16_t sidx = g_player.track_pos >> 7;
        if (sidx >= TRAIL_NUM_SEGMENTS) sidx = TRAIL_NUM_SEGMENTS - 1U;
        int8_t sl = trail_segments[sidx].slope;
        uint8_t asl = (uint8_t)((sl < 0) ? -sl : sl);

        hud_row1[7]  = (sl < 0) ? FONT_TILE_DASH : ((sl > 0) ? FONT_TILE_PLUS : FONT_TILE_SPACE);
        write_2d(&hud_row1[8], asl);
        hud_row1[10] = FONT_TILE_PCT;
        hud_row1[11] = FONT_TILE_SPACE;

        if (g_player.mode == MODE_RIVAL) {
            int16_t gap = player_get_rival_gap_m();
            hud_row1[12] = TILE_HUD_DIAMOND;
            hud_row1[13] = font_char_to_tile('R');
            hud_row1[14] = font_char_to_tile('I');
            hud_row1[15] = font_char_to_tile('V');
            hud_row1[16] = (gap >= 0) ? FONT_TILE_PLUS : FONT_TILE_DASH;
            uint8_t ag = (uint8_t)((gap < 0) ? -gap : gap);
            write_2d(&hud_row1[17], ag);
            hud_row1[19] = font_char_to_tile('M');
        } else if (g_player.player_y > 0) {
            /* Airborne: live air timer sells the hang time — "AIR 1.2S" */
            uint8_t tenths = (uint8_t)(g_player.air_frames / 6U);
            hud_row1[12] = font_char_to_tile('A');
            hud_row1[13] = font_char_to_tile('I');
            hud_row1[14] = font_char_to_tile('R');
            hud_row1[15] = FONT_TILE_SPACE;
            hud_row1[16] = font_char_to_tile((char)('0' + (tenths / 10U)));
            hud_row1[17] = font_char_to_tile('.');
            hud_row1[18] = font_char_to_tile((char)('0' + (tenths % 10U)));
            hud_row1[19] = font_char_to_tile('S');
        } else {
            /* Show live slope state label: UPHILL / FLAT / CHUTE! */
            const char *lbl = (sl > 2) ? "UPHILL!" : ((sl >= -6) ? "FLAT   " : ((sl <= -34) ? "CHUTE!!" : "DOWNHL "));
            for (uint8_t i = 0; i < 7; i++) {
                hud_row1[12U + i] = font_char_to_tile(lbl[i]);
            }
        }
    }

    VBK_REG = 0;
    uint8_t *dst0 = (uint8_t *)0x9C00U;
    uint8_t *dst1 = (uint8_t *)0x9C20U;
    for (uint8_t i = 0; i < 20; i++) {
        dst0[i] = hud_row0[i];
        dst1[i] = hud_row1[i];
    }
}
