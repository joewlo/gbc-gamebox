#pragma bank 9

#include <gb/gb.h>
#include <stdint.h>
#include "r60_common.h"
#include "r60_bank0.h"
#include "r60_assets.h"
#include "r60_tracks.h"
#include "r60_audio.h"
#include "r60_sram.h"
#include "r60_rally.h"
#include "r60_render.h"

/* Local Bank-9 tilemap helpers (saves ~1.2 KB of Bank 0!) */
static void put_tile_32(uint8_t x, uint8_t y, uint8_t tile, uint8_t attr) {
    volatile uint8_t *dst = (volatile uint8_t *)(0x9800u + ((uint16_t)y << 5) + x);
    if (_cpu == CGB_TYPE) {
        __critical {
            while (STAT_REG & STATF_BUSY);
            VBK_REG = 1; *dst = attr;
            VBK_REG = 0; *dst = tile;
        }
    } else {
        __critical {
            while (STAT_REG & STATF_BUSY);
            *dst = tile;
        }
    }
}

static void put_tile(uint8_t x, uint8_t y, uint8_t tile, uint8_t pal) {
    put_tile_32(x, y, tile, pal);
}

static void put_win_tile(uint8_t x, uint8_t y, uint8_t tile, uint8_t pal) {
    volatile uint8_t *dst = (volatile uint8_t *)(0x9C00u + ((uint16_t)y << 5) + x);
    if (_cpu == CGB_TYPE) {
        __critical {
            while (STAT_REG & STATF_BUSY);
            VBK_REG = 1; *dst = pal;
            VBK_REG = 0; *dst = tile;
        }
    } else {
        __critical {
            while (STAT_REG & STATF_BUSY);
            *dst = tile;
        }
    }
}

static uint8_t char_to_tile(char ch) {
    if (ch >= '0' && ch <= '9') return (uint8_t)(R60_T_DIGIT_0 + (ch - '0'));
    if (ch >= 'A' && ch <= 'Z') return (uint8_t)(R60_T_CHAR_A + (ch - 'A'));
    if (ch >= 'a' && ch <= 'z') return (uint8_t)(R60_T_CHAR_A + (ch - 'a'));
    switch (ch) {
        case ':': return R60_T_COLON;
        case '-': return R60_T_DASH;
        case '/': return R60_T_SLASH;
        case '+': return R60_T_PLUS;
        case '!': return R60_T_BANG;
        case '.': return R60_T_DOT;
        case '>': return R60_T_GT;
        case '<': return R60_T_LT;
        case '^': return R60_T_CARET;
        case '*': return R60_T_STAR;
        case '\'': return R60_T_APOS;
        default:  return R60_T_SPACE;
    }
}

static void draw_str(uint8_t x, uint8_t y, const char *s, uint8_t pal) {
    while (*s && x < 20) put_tile(x++, y, char_to_tile(*s++), pal);
}

static void draw_win_str(uint8_t x, uint8_t y, const char *s, uint8_t pal) {
    while (*s && x < 20) put_win_tile(x++, y, char_to_tile(*s++), pal);
}

static const uint16_t r60_p10_16[5] = { 10000u, 1000u, 100u, 10u, 1u };

static void draw_u16(uint8_t x, uint8_t y, uint16_t val, uint8_t digits, uint8_t pal) {
    uint8_t start = (uint8_t)(5 - digits);
    for (uint8_t i = start; i < 5; i++) {
        uint16_t p = r60_p10_16[i];
        uint8_t d = 0;
        while (val >= p) { val -= p; d++; }
        put_tile(x++, y, (uint8_t)(R60_T_DIGIT_0 + d), pal);
    }
}

static void draw_win_u16(uint8_t x, uint8_t y, uint16_t val, uint8_t digits, uint8_t pal) {
    uint8_t start = (uint8_t)(5 - digits);
    for (uint8_t i = start; i < 5; i++) {
        uint16_t p = r60_p10_16[i];
        uint8_t d = 0;
        while (val >= p) { val -= p; d++; }
        put_win_tile(x++, y, (uint8_t)(R60_T_DIGIT_0 + d), pal);
    }
}

static void draw_u8_2d(uint8_t x, uint8_t y, uint8_t val, uint8_t pal) {
    if (val > 99) val = 99;
    uint8_t t = 0;
    while (val >= 10) { val -= 10; t++; }
    put_tile(x,     y, (uint8_t)(R60_T_DIGIT_0 + t),   pal);
    put_tile(x + 1, y, (uint8_t)(R60_T_DIGIT_0 + val), pal);
}

static void draw_box(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t pal) {
    put_tile(x,         y,         R60_T_BOX_TL, pal);
    put_tile(x + w - 1, y,         R60_T_BOX_TR, pal);
    put_tile(x,         y + h - 1, R60_T_BOX_BL, pal);
    put_tile(x + w - 1, y + h - 1, R60_T_BOX_BR, pal);
    for (uint8_t cx = (uint8_t)(x + 1); cx < (uint8_t)(x + w - 1); cx++) {
        put_tile(cx, y,         R60_T_BOX_T, pal);
        put_tile(cx, y + h - 1, R60_T_BOX_B, pal);
    }
    for (uint8_t cy = (uint8_t)(y + 1); cy < (uint8_t)(y + h - 1); cy++) {
        put_tile(x,         cy, R60_T_BOX_L, pal);
        put_tile(x + w - 1, cy, R60_T_BOX_R, pal);
        for (uint8_t cx = (uint8_t)(x + 1); cx < (uint8_t)(x + w - 1); cx++) {
            put_tile(cx, cy, R60_T_SPACE, 3);
        }
    }
}

static void clear_screen(uint8_t tile, uint8_t pal) {
    for (uint8_t y = 0; y < 18; y++) {
        for (uint8_t x = 0; x < 20; x++) put_tile(x, y, tile, pal);
    }
}

static void hide_all_sprites(void) {
    for (uint8_t i = 0; i < 40; i++) R60_HIDE_OAM(i);
}

static uint8_t  l_kmh   = 0xFF;
static uint8_t  l_gear  = 0xFF;
static uint16_t l_t10   = 0xFFFF;
static uint8_t  l_rpm   = 0xFF;
static uint8_t  l_rpm_t[6] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
static uint8_t  l_wpose = 0xFF;
static uint8_t  l_wflip = 0xFF;
static uint8_t  l_wwy   = 0xFF;
static uint8_t  l_pace  = 0xFF;
static uint16_t l_drf   = 0xFFFF;
static uint8_t  l_stage = 0xFF;
static uint8_t  l_car   = 0xFF;
static uint8_t  l_row   = 0xFF;
static uint8_t  l_title_dirty = 1;

static void reset_hud_cache(void) {
    l_kmh = 0xFF; l_gear = 0xFF; l_t10 = 0xFFFF; l_rpm = 0xFF; l_pace = 0xFF;
    l_drf = 0xFFFF; l_stage = 0xFF; l_car = 0xFF; l_row = 0xFF; l_title_dirty = 1;
    l_wpose = 0xFF; l_wflip = 0xFF; l_wwy = 0xFF;
    for (uint8_t i = 0; i < 6; i++) l_rpm_t[i] = 0xFF;
}

static uint8_t draw_steering_wheel(uint8_t oam, uint8_t wx, uint8_t wy, uint8_t pose, uint8_t flip) {
    uint8_t cnt = r60_wram_wheel_cnt[pose];
    const uint8_t *p = &r60_wram_wheel_tbl[r60_wram_wheel_off[pose]];
    for (uint8_t i = 0; i < cnt; i++) {
        uint8_t dx  = *p++;
        uint8_t dy  = *p++;
        uint8_t tid = *p++;
        uint8_t pal = *p++;
        uint8_t sx  = flip ? (uint8_t)(wx + (uint8_t)(32u - dx)) : (uint8_t)(wx + dx);
        R60_SET_OAM(oam++, sx, (uint8_t)(wy + dy), tid, (uint8_t)(pal | flip));
    }
    return oam;
}

static void draw_title_static(void) {
    hide_all_sprites();
    clear_screen(R60_T_SPACE, 3);

    for (uint8_t x = 0; x < 20; x++) {
        put_tile(x, 0,  R60_T_CHECKER, 7);
        put_tile(x, 3,  R60_T_CHECKER, 7);
        put_tile(x, 16, R60_T_CHECKER, 7);
    }

    draw_str(3, 1, "DIRT RALLY 60", 4);
    draw_str(2, 2, "FIRST-PERSON WRC", 6);

    draw_box(1, 4, 18, 11, 7);
    draw_str(3, 5, "STAGE:", 3);
    draw_str(3, 9, "CAR:", 3);
    draw_str(3, 13, "BEST:", 3);

    draw_str(1, 15, "U/D:ROW  L/R:PICK", 3);
    draw_str(1, 17, "A:RACE  B:GAMEBOX", 4);
    l_title_dirty = 1;
}

static void update_title_dynamic(void) {
    if (l_title_dirty || l_stage != r60_title_cursor || l_car != r60_cur_car || l_row != r60_title_row) {
        l_title_dirty = 0;
        l_stage = r60_title_cursor;
        l_car   = r60_cur_car;
        l_row   = r60_title_row;

        char nm[14], sb[14];
        r60_bank0_copy_stage_info(r60_title_cursor, nm, sb, 0);

        uint8_t sp = (r60_title_row == 0) ? 4 : 3;
        put_tile(2, 6, (r60_title_row == 0) ? R60_T_LT : R60_T_SPACE, 4);
        draw_str(3, 6, nm, sp);
        put_tile(17, 6, (r60_title_row == 0) ? R60_T_GT : R60_T_SPACE, 4);
        draw_str(3, 7, sb, 6);

        char cn[12], cs[14];
        r60_bank0_copy_car_info(r60_cur_car, cn, cs, 0, 0, 0);
        uint8_t cp = (r60_title_row == 1) ? 4 : 3;
        put_tile(2, 10, (r60_title_row == 1) ? R60_T_LT : R60_T_SPACE, 4);
        draw_str(3, 10, cn, cp);
        put_tile(14, 10, (r60_title_row == 1) ? R60_T_GT : R60_T_SPACE, 4);
        draw_str(3, 11, cs, 6);

        uint16_t bt = rally_save.best_time_tenths[r60_title_cursor];
        if (bt == 0) {
            draw_str(9, 13, "--.-S", 3);
        } else {
            uint16_t sec = bt / 10u;
            uint8_t  dec = (uint8_t)(bt % 10u);
            draw_u8_2d(9, 13, (sec > 99) ? 99 : (uint8_t)sec, 4);
            put_tile(11, 13, R60_T_DOT, 4);
            put_tile(12, 13, (uint8_t)(R60_T_DIGIT_0 + dec), 4);
            put_tile(13, 13, char_to_tile('S'), 3);
        }
    }

    static const uint8_t demo_pose[8] = { 0, 1, 2, 1, 0, 1, 2, 1 };
    static const uint8_t demo_flip[8] = { 0, 0, 0, 0, 0, 0x20, 0x20, 0x20 };
    uint8_t ph = (uint8_t)((r60_frame_counter >> 4) & 7);
    uint8_t oam = draw_steering_wheel(0, (uint8_t)(112 + 8), (uint8_t)(82 + 16), demo_pose[ph], demo_flip[ph]);
    while (oam < 32) R60_HIDE_OAM(oam++);
}

static void draw_race_static(void) {
    hide_all_sprites();

    r60_bank0_load_stage_maps(r60_cur_stage);
    r60_bank0_load_car_cockpit(r60_cur_car);

    for (uint8_t x = 0; x < 32; x++) {
        put_tile_32(x, 0, R60_T_SPACE, 3);
    }
    draw_str(0, 0, "T:45.0", 3);

    draw_win_str(9, 1, "000 KMH", 3);
    draw_win_str(9, 2, "GEAR: 1", 6);
    draw_win_str(9, 3, "DRF0000", 3);

    reset_hud_cache();
}

static void update_race_hud(void) {
    uint8_t slot = (uint8_t)(r60_frame_counter & 3);
    if (slot == 0) {
        if (r60_car_kmh != l_kmh) {
            l_kmh = r60_car_kmh;
            uint8_t pal = (r60_car_kmh >= 150) ? 6 : 3;
            draw_win_u16(9, 1, r60_car_kmh, 3, pal);
        }
        if (r60_car_gear != l_gear) {
            l_gear = r60_car_gear;
            put_win_tile(15, 2, (uint8_t)(R60_T_DIGIT_0 + r60_car_gear), (r60_car_gear == 4) ? 6 : 3);
        }
        return;
    }
    if (slot == 1) {
        uint16_t tkey = ((uint16_t)r60_stage_sec << 4) | r60_stage_dec;
        if (tkey != l_t10) {
            l_t10 = tkey;
            draw_u8_2d(2, 0, r60_stage_sec, 6);
            put_tile(4, 0, R60_T_DOT, 6);
            put_tile(5, 0, (uint8_t)(R60_T_DIGIT_0 + r60_stage_dec), 6);
            draw_u8_2d(18, 0, r60_measured_fps, 3);
        }
        return;
    }
    if (slot == 2) {
        uint8_t rpm_steps = (uint8_t)((r60_audio_rpm >> 2) + (r60_audio_rpm >> 3) + (r60_audio_rpm >> 5));
        if (rpm_steps != l_rpm) {
            l_rpm = rpm_steps;
            uint8_t rem = rpm_steps;
            for (uint8_t b = 0; b < 6; b++) {
                uint8_t fill = (rem > 7) ? 7 : rem;
                rem = (rem > 7) ? (uint8_t)(rem - 7) : 0;
                uint8_t tile = (uint8_t)(R60_T_RPM_0 + fill);
                if (tile != l_rpm_t[b]) {
                    l_rpm_t[b] = tile;
                    put_win_tile((uint8_t)(2 + b), 1, tile, (b >= 3) ? 6 : 3);
                }
            }
        }
        return;
    }

    uint8_t pkey = 0;
    if (r60_race_countdown > 0)       pkey = (r60_race_countdown > 80) ? 23 : (r60_race_countdown > 40) ? 22 : 21;
    else if (r60_checkpoint_tm > 0)   pkey = 30;
    else if (r60_pace_flash_tm > 0)   pkey = r60_pace_note_id;
    else if (r60_car_boost_tm > 6)    pkey = 31;

    if (pkey != l_pace) {
        l_pace = pkey;
        if (r60_race_countdown > 0) {
            if      (r60_race_countdown > 80) draw_str(7, 0, " READY: 3!", 6);
            else if (r60_race_countdown > 40) draw_str(7, 0, " READY: 2!", 6);
            else                              draw_str(7, 0, " READY: 1!", 3);
        } else if (r60_checkpoint_tm > 0) {
            draw_str(7, 0, "+15S EXT! ", 3);
        } else if (r60_pace_flash_tm > 0) {
            char pbuf[11];
            r60_bank0_copy_pace_str(r60_pace_note_id, pbuf);
            draw_str(7, 0, pbuf, 6);
        } else if (r60_car_boost_tm > 6) {
            draw_str(7, 0, "*DRFT BST*", 3);
        } else {
            draw_str(7, 0, " STAGE 0  ", 3);
            put_tile(14, 0, (uint8_t)(R60_T_DIGIT_0 + r60_cur_stage + 1), 6);
        }
    } else if (r60_drift_score != l_drf) {
        l_drf = r60_drift_score;
        draw_win_u16(12, 3, r60_drift_score, 4, 6);
    }
}

static void update_race_sprites(void) {
    int8_t  ad   = (r60_car_drift < 0) ? (int8_t)(-r60_car_drift) : r60_car_drift;
    int8_t  sdir = (r60_car_steer != 0) ? r60_car_steer : ((r60_car_drift > 0) ? 1 : (r60_car_drift < 0) ? -1 : 0);
    uint8_t pose = 0;
    uint8_t flip = 0;
    if (ad >= 13 || (r60_car_steer != 0 && r60_car_braking)) {
        pose = 2;
        flip = (sdir > 0) ? 0x20 : 0;
    } else if (r60_car_steer != 0 || ad >= 5) {
        pose = 1;
        flip = (sdir > 0) ? 0x20 : 0;
    }

    uint8_t wy = (uint8_t)(r60_cockpit_wy + 7 + 16);
    if (pose != l_wpose || flip != l_wflip || wy != l_wwy) {
        l_wpose = pose;
        l_wflip = flip;
        l_wwy   = wy;
        uint8_t wx = (uint8_t)(20 + 8);
        uint8_t wn = draw_steering_wheel(0, wx, wy, pose, flip);
        while (wn < 25) R60_HIDE_OAM(wn++);
    }

    uint8_t gi = (uint8_t)(r60_stage_progress_64 << 1);
    uint8_t mx = r60_wram_gps_xy[gi];
    uint8_t my = r60_wram_gps_xy[(uint8_t)(gi + 1u)];
    uint8_t blip_tile = (r60_frame_counter & 8) ? R60_SPR_GPS_BLIP_A : R60_SPR_GPS_BLIP_B;
    R60_SET_OAM(25, (uint8_t)(136u + 8u + mx - 3u), (uint8_t)(r60_cockpit_wy + 8u + 16u + my - 3u), blip_tile, 6);

    uint8_t oam = 26;
    uint8_t tree_pal  = (r60_cur_stage == 2) ? 7 : 2;
    uint8_t hood_clip = (uint8_t)(r60_cockpit_wy + 16);
    R60RoadObj *o = r60_road_objs;
    for (uint8_t i = 0; i < R60_MAX_OBJS && oam < 38; i++, o++) {
        uint8_t t = o->type;
        if (t == R60_OBJ_NONE) continue;
        uint8_t z = o->z;
        if (z < 2 || z >= r60_cur_road_bands) continue;

        uint8_t sy = (uint8_t)(r60_horizon_ly + (z << 1) + 16);
        if (sy > hood_clip) continue;

        uint8_t rcx = r60_road_center_x[z];
        uint8_t hw  = r60_wram_road_hw[z];
        uint8_t edge_off = (uint8_t)(hw + (hw >> 3) + 6);
        int16_t sx_i = (o->lane >= 0) ? ((int16_t)rcx + (int16_t)edge_off) : ((int16_t)rcx - (int16_t)edge_off);
        if (sx_i < -12 || sx_i > 168) continue;
        uint8_t sx = (uint8_t)(sx_i + 8);

        if (t == R60_OBJ_TREE) {
            uint8_t tflp = (r60_cur_stage == 2 && o->lane > 0) ? 0x20 : 0;
            uint8_t tp   = (uint8_t)(tree_pal | tflp);
            if (z < 10) {
                R60_SET_OAM(oam++, sx, (uint8_t)(sy - 8), R60_SPR_TREE_FAR, tp);
            } else if (z < 20) {
                if (oam <= 36) {
                    uint8_t c0 = tflp ? 1 : 0, c1 = tflp ? 0 : 1;
                    R60_SET_OAM(oam++, (uint8_t)(sx - 4), (uint8_t)(sy - 16), (uint8_t)(R60_SPR_TREE_MID + c0),     tp);
                    R60_SET_OAM(oam++, (uint8_t)(sx + 4), (uint8_t)(sy - 16), (uint8_t)(R60_SPR_TREE_MID + c1),     tp);
                    R60_SET_OAM(oam++, (uint8_t)(sx - 4), (uint8_t)(sy - 8),  (uint8_t)(R60_SPR_TREE_MID + 2 + c0), tp);
                    R60_SET_OAM(oam++, (uint8_t)(sx + 4), (uint8_t)(sy - 8),  (uint8_t)(R60_SPR_TREE_MID + 2 + c1), tp);
                }
            } else if (oam <= 34) {
                uint8_t c0 = tflp ? 1 : 0, c1 = tflp ? 0 : 1;
                R60_SET_OAM(oam++, (uint8_t)(sx - 4), (uint8_t)(sy - 24), (uint8_t)(R60_SPR_TREE_NEAR + c0),     tp);
                R60_SET_OAM(oam++, (uint8_t)(sx + 4), (uint8_t)(sy - 24), (uint8_t)(R60_SPR_TREE_NEAR + c1),     tp);
                R60_SET_OAM(oam++, (uint8_t)(sx - 4), (uint8_t)(sy - 16), (uint8_t)(R60_SPR_TREE_NEAR + 2 + c0), tp);
                R60_SET_OAM(oam++, (uint8_t)(sx + 4), (uint8_t)(sy - 16), (uint8_t)(R60_SPR_TREE_NEAR + 2 + c1), tp);
                R60_SET_OAM(oam++, (uint8_t)(sx - 4), (uint8_t)(sy - 8),  (uint8_t)(R60_SPR_TREE_NEAR + 4 + c0), tp);
                R60_SET_OAM(oam++, (uint8_t)(sx + 4), (uint8_t)(sy - 8),  (uint8_t)(R60_SPR_TREE_NEAR + 4 + c1), tp);
            }
        } else if (t == R60_OBJ_CHEVRON) {
            uint8_t cflp = (o->lane > 0) ? 0x20 : 0;
            uint8_t cp   = (uint8_t)(3 | cflp);
            if (z < 15) {
                R60_SET_OAM(oam++, sx, (uint8_t)(sy - 8), R60_SPR_CHEV_FAR, cp);
            } else if (oam <= 36) {
                uint8_t c0 = cflp ? 1 : 0, c1 = cflp ? 0 : 1;
                R60_SET_OAM(oam++, (uint8_t)(sx - 4), (uint8_t)(sy - 16), (uint8_t)(R60_SPR_CHEV_NEAR + c0),     cp);
                R60_SET_OAM(oam++, (uint8_t)(sx + 4), (uint8_t)(sy - 16), (uint8_t)(R60_SPR_CHEV_NEAR + c1),     cp);
                R60_SET_OAM(oam++, (uint8_t)(sx - 4), (uint8_t)(sy - 8),  (uint8_t)(R60_SPR_CHEV_NEAR + 2 + c0), cp);
                R60_SET_OAM(oam++, (uint8_t)(sx + 4), (uint8_t)(sy - 8),  (uint8_t)(R60_SPR_CHEV_NEAR + 2 + c1), cp);
            }
        } else if (t == R60_OBJ_ROCK) {
            if (z < 12) {
                R60_SET_OAM(oam++, sx, (uint8_t)(sy - 8), R60_SPR_ROCK_FAR, 4);
            } else if (oam <= 36) {
                R60_SET_OAM(oam++, (uint8_t)(sx - 4), (uint8_t)(sy - 16), R60_SPR_ROCK_NEAR,                4);
                R60_SET_OAM(oam++, (uint8_t)(sx + 4), (uint8_t)(sy - 16), (uint8_t)(R60_SPR_ROCK_NEAR + 1), 4);
                R60_SET_OAM(oam++, (uint8_t)(sx - 4), (uint8_t)(sy - 8),  (uint8_t)(R60_SPR_ROCK_NEAR + 2), 4);
                R60_SET_OAM(oam++, (uint8_t)(sx + 4), (uint8_t)(sy - 8),  (uint8_t)(R60_SPR_ROCK_NEAR + 3), 4);
            }
        } else if (t == R60_OBJ_GATE) {
            R60_SET_OAM(oam++, sx, (uint8_t)(sy - 16), R60_SPR_GATE_POST,                3);
            R60_SET_OAM(oam++, sx, (uint8_t)(sy - 8),  (uint8_t)(R60_SPR_GATE_POST + 1), 3);
        }
    }

    if ((ad >= 13 || r60_car_offroad) && r60_car_kmh > 45 && oam <= 38) {
        static const uint8_t dseq[4] = { R60_SPR_DUST_0, R60_SPR_DUST_1, R60_SPR_DUST_2, R60_SPR_DUST_1 };
        uint8_t dt = dseq[(r60_frame_counter >> 1) & 3];
        uint8_t dx = (sdir > 0) ? 14 : 146;
        uint8_t dy = (uint8_t)(r60_cockpit_wy + 4);
        R60_SET_OAM(oam++, dx, dy, dt, 4);
        R60_SET_OAM(oam++, (uint8_t)(dx + 8), dy, (uint8_t)(dt + 1), 4);
    }

    while (oam < 40) R60_HIDE_OAM(oam++);
}

static void draw_result_screen(uint8_t cleared) {
    hide_all_sprites();
    clear_screen(R60_T_SPACE, 3);
    for (uint8_t x = 0; x < 20; x++) {
        put_tile(x, 0,  R60_T_CHECKER, 7);
        put_tile(x, 16, R60_T_CHECKER, 7);
    }

    draw_box(1, 2, 18, 13, 7);
    if (cleared) draw_str(3, 3, "* STAGE CLEAR! *", 6);
    else         draw_str(4, 3, "! TIME UP !", 5);

    char nm[14], sb[14];
    r60_bank0_copy_stage_info(r60_cur_stage, nm, sb, 0);
    draw_str(3, 5, nm, 4);

    uint16_t tenths = (uint16_t)(r60_elapsed_f / 6u);
    uint16_t sec = tenths / 10u;
    uint8_t  dec = (uint8_t)(tenths % 10u);
    draw_str(3, 7, "TIME:", 3);
    draw_u8_2d(10, 7, (sec > 99) ? 99 : (uint8_t)sec, 4);
    put_tile(12, 7, R60_T_DOT, 4);
    put_tile(13, 7, (uint8_t)(R60_T_DIGIT_0 + dec), 4);
    put_tile(14, 7, char_to_tile('S'), 3);

    draw_str(3, 9, "DRIFT:", 3);
    draw_u16(10, 9, r60_drift_score, 4, 6);

    if (cleared && r60_new_record_flag) draw_str(3, 11, "* NEW RECORD! *", 4);
    else if (cleared)                   draw_str(3, 11, "GREAT DRIVING!", 6);
    else                                draw_str(3, 11, "PUSH HARDER!", 4);

    draw_str(2, 17, "A:NEXT  B:TITLE", 4);
}

void r60_render_init_screen(uint8_t state) {
    if (state == R60_STATE_TITLE)            draw_title_static();
    else if (state == R60_STATE_RACE)        draw_race_static();
    else if (state == R60_STATE_STAGE_CLEAR) draw_result_screen(1);
    else                                     draw_result_screen(0);
}

void r60_render_frame(void) {
    if (r60_game_state == R60_STATE_TITLE) {
        update_title_dynamic();
    } else if (r60_game_state == R60_STATE_RACE) {
        uint8_t prev_wp = l_wpose, prev_wf = l_wflip, prev_wy = l_wwy;
        update_race_sprites();
        if (l_wpose == prev_wp && l_wflip == prev_wf && l_wwy == prev_wy) {
            update_race_hud();
        }
    }
}
