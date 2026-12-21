#pragma bank 4

#include <gb/gb.h>
#include <stdint.h>
#include <string.h>
#include "tetris.h"
#include "game.h"
#include "tiles.h"
#include "audio.h"
#include "sram.h"
#include "bank0.h"

/* Playfield data lives in WRAM */
uint8_t  tet_type[TET_H][TET_W];
uint8_t  tet_pid[TET_H][TET_W];

uint8_t  tet_cur_shape  = 0;
uint8_t  tet_cur_rot    = 0;
int8_t   tet_cur_x      = 3;
int8_t   tet_cur_y      = 0;
int8_t   tet_ghost_y    = 12;

uint8_t  tet_hold_shape = 0xFF;
uint8_t  tet_hold_used  = 0;
uint8_t  tet_next[2]    = {0, 1};

uint16_t tet_lines        = 0;
uint16_t tet_gold_cubes   = 0;
uint16_t tet_silver_cubes = 0;
uint8_t  tet_board_dirty  = 1;
uint8_t  tet_side_dirty   = 1;
uint8_t  tet_lock_tm      = 0;
uint8_t  tet_forge_r      = 0;
uint8_t  tet_forge_c      = 0;
uint8_t  tet_forge_tm     = 0;
uint8_t  tet_forge_gold   = 0;

/* Internal 7-bag, piece IDs, physics */
static uint8_t  bag[7];
static uint8_t  bag_idx      = 7;
static uint8_t  next_pid     = 1;
static uint8_t  next_cube_id = 1;
static uint16_t tet_rng      = 0x7E71u;
static uint16_t fall_acc     = 0;
static uint8_t  lock_resets  = 0;
static int8_t   max_y_seen   = -2;
static uint8_t  das_d        = 0;
static uint8_t  das_t        = 0;
static uint16_t next_skin_lines = 15;

/* Shape table lives in Bank 0 (bank0_tet_get_cells) for zero-cost access from Bank 1 & Bank 4 */

static uint8_t t_rng_next(void) {
    tet_rng ^= (uint16_t)(tet_rng << 7);
    tet_rng ^= (uint16_t)(tet_rng >> 9);
    tet_rng ^= (uint16_t)(tet_rng << 8);
    return (uint8_t)(tet_rng & 0xFF);
}

static uint8_t next_from_bag(void) {
    if (bag_idx >= 7) {
        for (uint8_t i = 0; i < 7; i++) bag[i] = i;
        /* Fisher-Yates shuffle */
        for (uint8_t i = 6; i > 0; i--) {
            uint8_t j = (uint8_t)(t_rng_next() % (uint8_t)(i + 1));
            uint8_t tmp = bag[i];
            bag[i] = bag[j];
            bag[j] = tmp;
        }
        bag_idx = 0;
    }
    return bag[bag_idx++];
}

static uint8_t tet_can_place(uint8_t shape, uint8_t rot, int8_t px, int8_t py) {
    int8_t cx[4], cy[4];
    bank0_tet_get_cells(shape, rot, cx, cy);
    for (uint8_t i = 0; i < 4; i++) {
        int8_t x = (int8_t)(px + cx[i]);
        int8_t y = (int8_t)(py + cy[i]);
        if (x < 0 || x >= TET_W || y >= TET_H) return 0;
        if (y >= 0 && tet_type[y][x] != TET_EMPTY) return 0;
    }
    return 1;
}

static void update_ghost(void) {
    int8_t gy = tet_cur_y;
    while (tet_can_place(tet_cur_shape, tet_cur_rot, tet_cur_x, (int8_t)(gy + 1))) {
        gy++;
    }
    tet_ghost_y = gy;
}

static void tet_banner(const char *msg, uint8_t dur) {
    uint8_t i = 0;
    while (i < 20 && msg[i] != '\0') {
        banner_text[i] = msg[i];
        i++;
    }
    while (i < 20) banner_text[i++] = ' ';
    banner_text[20] = '\0';
    banner_timer = dur;
    banner_seq++;
    hud_dirty = 1;
}

static void tet_spawn_sparkle(uint8_t col, uint8_t row) {
    for (uint8_t i = 0; i < MAX_SPARKLES; i++) {
        if (sparkles[i].timer == 0) {
            sparkles[i].x = (uint8_t)((TET_ORIGIN_X + col) * 8 + 8);
            sparkles[i].y = (uint8_t)((TET_ORIGIN_Y + row) * 8 + 16);
            sparkles[i].vx = 0;
            sparkles[i].vy = -1;
            sparkles[i].timer = 16;
            return;
        }
    }
}

/* Explosive 8-way radial burst of flying sparkles from a newly forged 4x4 Cube! */
static void tet_forge_burst(uint8_t r, uint8_t c) {
    static const int8_t dvx[8] = { -2,  0,  2, -2,  2, -2,  0,  2 };
    static const int8_t dvy[8] = { -2, -2, -2,  0,  0,  2,  2,  2 };
    uint8_t cx = (uint8_t)((TET_ORIGIN_X + c + 2) * 8 + 4);
    uint8_t cy = (uint8_t)((TET_ORIGIN_Y + r + 2) * 8 + 12);
    for (uint8_t i = 0; i < MAX_SPARKLES; i++) {
        sparkles[i].x     = cx;
        sparkles[i].y     = cy;
        sparkles[i].vx    = dvx[i];
        sparkles[i].vy    = dvy[i];
        sparkles[i].timer = 18;
    }
}

static void tet_gameover(uint8_t was_time_up) {
    uint8_t changed = 0;
    if (tet_gold_cubes > save_data.best_gold) {
        save_data.best_gold = tet_gold_cubes;
        changed = 1;
    }
    if (tet_silver_cubes > save_data.best_silver) {
        save_data.best_silver = tet_silver_cubes;
        changed = 1;
    }
    if (changed) sram_save();

    game_finish_run(time_attack_flag ? LB_TETRIS_60S : LB_TETRIS_END, was_time_up);
}

static void spawn_piece(uint8_t shape) {
    tet_cur_shape = shape;
    tet_cur_rot   = 0;
    tet_cur_x     = 3;
    tet_cur_y     = 0;
    fall_acc      = 0;
    tet_lock_tm   = 0;
    lock_resets   = 0;
    max_y_seen    = 0;

    if (!tet_can_place(tet_cur_shape, tet_cur_rot, tet_cur_x, tet_cur_y)) {
        tet_gameover(0);
        return;
    }
    update_ghost();
    tet_side_dirty = 1;
}

static void spawn_from_queue(void) {
    uint8_t s = tet_next[0];
    tet_next[0] = tet_next[1];
    tet_next[1] = next_from_bag();
    tet_hold_used = 0;
    spawn_piece(s);
}

/* ============================================================================
 * AUTHENTIC "THE NEW TETRIS" 4x4 SILVER & GOLD CUBE FUSION ENGINE!
 *
 * Mathematical proof: Because every tetromino is a 4-cell connected shape,
 * 16 non-cube cells in a 4x4 region [r..r+3, c..c+3] consist of exactly 4
 * complete, uncut, unclipped tetrominoes IF AND ONLY IF:
 *   - There are exactly 4 distinct piece_ids inside the 4x4, AND
 *   - Each of those 4 piece_ids appears exactly 4 times inside the 4x4!
 * If all 4 share the SAME shape -> GOLD CUBE (Monosquare)!
 * If mixed shapes              -> SILVER CUBE (Multisquare)!
 * ============================================================================ */
static uint8_t tet_scan_cubes(void) {
    uint8_t fused_any = 0;

    for (int8_t r = TET_H - 4; r >= 0; r--) {
        for (uint8_t c = 0; c <= TET_W - 4; c++) {
            /* Ultra-fast corner reject */
            uint8_t c0 = tet_type[r][c];
            if (c0 == TET_EMPTY || c0 >= TET_CELL_SILVER) continue;
            uint8_t c1 = tet_type[r][c + 3];
            if (c1 == TET_EMPTY || c1 >= TET_CELL_SILVER) continue;
            uint8_t c2 = tet_type[r + 3][c];
            if (c2 == TET_EMPTY || c2 >= TET_CELL_SILVER) continue;
            uint8_t c3 = tet_type[r + 3][c + 3];
            if (c3 == TET_EMPTY || c3 >= TET_CELL_SILVER) continue;

            uint8_t ids[4], cnt[4], shp[4];
            uint8_t n_ids = 0;
            uint8_t valid = 1;

            for (uint8_t dr = 0; dr < 4 && valid; dr++) {
                uint8_t *trow = tet_type[r + dr];
                uint8_t *prow = tet_pid[r + dr];
                for (uint8_t dc = 0; dc < 4; dc++) {
                    uint8_t t = trow[c + dc];
                    if (t == TET_EMPTY || t >= TET_CELL_SILVER) {
                        valid = 0;
                        break;
                    }
                    uint8_t pid = prow[c + dc];
                    uint8_t found = 0;
                    for (uint8_t k = 0; k < n_ids; k++) {
                        if (ids[k] == pid) {
                            cnt[k]++;
                            found = 1;
                            break;
                        }
                    }
                    if (!found) {
                        if (n_ids >= 4) {
                            valid = 0;
                            break;
                        }
                        ids[n_ids] = pid;
                        cnt[n_ids] = 1;
                        shp[n_ids] = t;
                        n_ids++;
                    }
                }
            }

            if (valid && n_ids == 4 &&
                cnt[0] == 4 && cnt[1] == 4 && cnt[2] == 4 && cnt[3] == 4) {

                uint8_t is_gold = (shp[0] == shp[1] && shp[1] == shp[2] && shp[2] == shp[3]);
                uint8_t cube_t  = is_gold ? TET_CELL_GOLD : TET_CELL_SILVER;
                uint8_t cid     = next_cube_id++;
                if (next_cube_id == 0) next_cube_id = 1;

                for (uint8_t dr = 0; dr < 4; dr++) {
                    for (uint8_t dc = 0; dc < 4; dc++) {
                        tet_type[r + dr][c + dc] = cube_t;
                        tet_pid[r + dr][c + dc]  = cid;
                    }
                }

                /* Trigger 24-frame Forging Ignition + Diagonal Sheen Sweep + 8-Way Radial Burst! */
                tet_forge_r    = (uint8_t)r;
                tet_forge_c    = c;
                tet_forge_tm   = 24;
                tet_forge_gold = is_gold;
                tet_forge_burst((uint8_t)r, c);

                if (is_gold) {
                    tet_gold_cubes++;
                    score += 15000UL * (uint32_t)level;
                    shake_timer = 12;
                    sfx_gold_cube();
                    tet_banner("*GOLD CUBE +15000!* ", 120);
                } else {
                    tet_silver_cubes++;
                    score += 5000UL * (uint32_t)level;
                    shake_timer = 7;
                    sfx_silver_cube();
                    tet_banner("SILVER CUBE +5000!  ", 105);
                }

                if (score > hi_score) {
                    hi_score = score;
                    new_best_flag = 1;
                }
                fused_any = 1;
                tet_board_dirty = 1;
                tet_side_dirty = 1;
                hud_dirty = 1;
            }
        }
    }
    return fused_any;
}

static void tet_clear_lines(void) {
    uint8_t cleared = 0;
    uint8_t gold_rows = 0;
    uint8_t silver_rows = 0;

    for (int8_t r = TET_H - 1; r >= 0; r--) {
        uint8_t full = 1;
        uint8_t row_gold = 0;
        uint8_t row_silv = 0;
        for (uint8_t c = 0; c < TET_W; c++) {
            uint8_t t = tet_type[r][c];
            if (t == TET_EMPTY) { full = 0; break; }
            if (t == TET_CELL_GOLD)   row_gold++;
            if (t == TET_CELL_SILVER) row_silv++;
        }

        if (full) {
            cleared++;
            /* Every 4 gold/silver cells in the row = 1 sliced cube (so 2 side-by-side = 2x!) */
            gold_rows   += (uint8_t)(row_gold >> 2);
            silver_rows += (uint8_t)(row_silv >> 2);

            tet_spawn_sparkle(2, (uint8_t)r);
            tet_spawn_sparkle(7, (uint8_t)r);

            /* Collapse rows above cleanly */
            for (int8_t mr = r; mr > 0; mr--) {
                memcpy(tet_type[mr], tet_type[mr - 1], TET_W);
                memcpy(tet_pid[mr],  tet_pid[mr - 1],  TET_W);
            }
            memset(tet_type[0], 0, TET_W);
            memset(tet_pid[0],  0, TET_W);
            r++; /* Re-check this row index after shift */
        }
    }

    if (cleared > 0) {
        /* Authentic New Tetris MASSIVE Silver & Gold Cube line-clear payouts! */
        static const uint16_t base_pts[5] = { 0, 100, 300, 500, 800 };
        uint32_t pts = (uint32_t)base_pts[cleared] * (uint32_t)level;
        pts += (uint32_t)gold_rows * 6000UL * (uint32_t)level;
        pts += (uint32_t)silver_rows * 2500UL * (uint32_t)level;
        if (cleared == 4 && gold_rows > 0) {
            pts += 20000UL * (uint32_t)level;
        } else if (cleared == 4 && silver_rows > 0) {
            pts += 5000UL * (uint32_t)level;
        }

        score += pts;
        if (score > hi_score) {
            hi_score = score;
            new_best_flag = 1;
        }

        /* Bonus lines from slicing Gold (+5) and Silver (+2) cubes! */
        uint16_t bonus_ln = (uint16_t)(cleared + gold_rows * 5u + silver_rows * 2u);
        tet_lines += bonus_ln;
        total_cleared = tet_lines;
        if (cleared > max_combo) max_combo = cleared;

        if (cleared == 4 && gold_rows > 0) {
            shake_timer = 14;
            sfx_gold_cube();
            tet_banner("GOLD TETRIS JACKPOT!", 125);
        } else if (cleared == 4 && silver_rows > 0) {
            shake_timer = 10;
            sfx_silver_cube();
            tet_banner("SILVER TETRIS BONUS!", 110);
        } else if (cleared == 4) {
            shake_timer = 8;
            sfx_skin_change();
            tet_banner("   TETRIS! +800!    ", 90);
        } else if (gold_rows > 0) {
            shake_timer = 7;
            sfx_gold_cube();
            tet_banner("GOLD LINE +6000! *  ", 95);
        } else if (silver_rows > 0) {
            shake_timer = 5;
            sfx_silver_cube();
            tet_banner("SILVER LINE +2500!  ", 85);
        } else {
            sfx_clear_burst(cleared);
        }

        /* Smooth RGB555 Skin & Track Morph progression every 12 lines! */
        if (tet_lines >= next_skin_lines && !morph_active) {
            next_skin_lines += 12;
            level++;
            uint8_t next_s = (uint8_t)((cur_skin + 1) % NUM_SKINS);
            bank0_start_skin_morph(next_s, 1);

            char buf[21];
            memcpy(buf, "MORPH>> ", 8);
            bank0_get_skin_info(next_s, buf + 8, NULL, NULL);
            buf[18] = '!';
            buf[19] = ' ';
            buf[20] = '\0';
            tet_banner(buf, 110);
        }

        tet_board_dirty = 1;
        tet_side_dirty = 1;
        hud_dirty = 1;
    }
}

static void lock_piece(void) {
    int8_t cx[4], cy[4];
    bank0_tet_get_cells(tet_cur_shape, tet_cur_rot, cx, cy);

    uint8_t pid = next_pid++;
    if (next_pid == 0) next_pid = 1;

    uint8_t cell_t = (uint8_t)(tet_cur_shape + 1);
    for (uint8_t i = 0; i < 4; i++) {
        int8_t x = (int8_t)(tet_cur_x + cx[i]);
        int8_t y = (int8_t)(tet_cur_y + cy[i]);
        if (y >= 0 && y < TET_H && x >= 0 && x < TET_W) {
            tet_type[y][x] = cell_t;
            tet_pid[y][x]  = pid;
        }
    }

    sfx_drop();
    tet_board_dirty = 1;

    /* 1. Fuse any newly completed 4x4 Silver / Gold Cubes BEFORE clearing lines
       so completing a 4x4 cube AND a line simultaneously gives the Gold/Silver bonus! */
    tet_scan_cubes();

    /* 2. Clear completed lines (with Silver & Gold Cube bonuses!) */
    tet_clear_lines();

    /* 3. Spawn next tetromino */
    spawn_from_queue();
}

void tetris_start(uint8_t start_skin, uint8_t is_60s) {
    game_mode        = MODE_CUBE_TETRIS;
    time_attack_flag = is_60s ? 1 : 0;
    time_up_flag     = 0;
    time_frames      = 3600;
    cur_skin         = start_skin;
    save_data.last_skin = start_skin;

    memset(tet_type, 0, sizeof(tet_type));
    memset(tet_pid,  0, sizeof(tet_pid));
    memset(sparkles, 0, sizeof(sparkles));

    score            = 0;
    hi_score         = sram_get_top_score(time_attack_flag ? LB_TETRIS_60S : LB_TETRIS_END);
    new_best_flag    = 0;
    level            = 1;
    total_cleared    = 0;
    max_combo        = 0;
    tet_lines        = 0;
    tet_gold_cubes   = 0;
    tet_silver_cubes = 0;
    tet_hold_shape   = 0xFF;
    tet_hold_used    = 0;
    next_pid         = 1;
    next_cube_id     = 1;
    next_skin_lines  = 15;
    skin_flash_tm    = 0;
    banner_timer     = 0;
    shake_timer      = 0;
    tet_forge_tm     = 0;
    bag_idx          = 7;

    tet_rng ^= (uint16_t)(frame_counter * 197u + DIV_REG);
    if (tet_rng == 0) tet_rng = 0x51C3u;

    tet_next[0] = next_from_bag();
    tet_next[1] = next_from_bag();

    bank0_load_skin(cur_skin);
    bank0_load_tetris_palettes();
    audio_ch_mute = 0;
    audio_play_song(cur_skin);

    game_state = STATE_TETRIS;
    tet_board_dirty = 1;
    tet_side_dirty  = 1;
    hud_dirty       = 1;
    call_render_init_screen(STATE_TETRIS);
    spawn_from_queue();
}

void tetris_update(uint8_t joy, uint8_t joy_pressed) {
    if (joy_pressed & J_START) {
        game_state = STATE_PAUSED;
        pause_cursor = 0;
        audio_set_paused(1);
        call_render_init_screen(STATE_PAUSED);
        return;
    }

    if (skin_flash_tm > 0) skin_flash_tm--;
    if (shake_timer > 0)   shake_timer--;
    if (banner_timer > 0) {
        banner_timer--;
        if (banner_timer == 0) hud_dirty = 1;
    }
    for (uint8_t i = 0; i < MAX_SPARKLES; i++) {
        if (sparkles[i].timer > 0) {
            sparkles[i].timer--;
            sparkles[i].x = (uint8_t)((int16_t)sparkles[i].x + sparkles[i].vx);
            sparkles[i].y = (uint8_t)((int16_t)sparkles[i].y + sparkles[i].vy);
        }
    }

    /* Tick 24-frame Silver/Gold Cube Forging Sheen Sweep + Beat Shimmer!
       (Renderer updates ONLY the 4x4 forge box = 16 cells, keeping 180/180 60fps locked!) */
    if (tet_forge_tm > 0) {
        tet_forge_tm--;
        if (tet_forge_tm == 0) tet_board_dirty = 1;
    }
    bank0_apply_cube_shimmer(tet_forge_tm, tet_forge_gold, audio_bar_pulse);

    /* 60-Second Sprint Mode countdown for Cube Tetris! */
    if (time_attack_flag) {
        if (time_frames > 0) {
            time_frames--;
            if ((time_frames % 60u) == 0) {
                hud_dirty = 1;
                tet_side_dirty = 1;
                if (time_frames > 0 && time_frames <= 300u) sfx_menu_move();
            }
        } else {
            tet_gameover(1);
            return;
        }
    }

    /* SELECT = HOLD PIECE! (Authentic New Tetris feature for Gold Cube building!) */
    if ((joy_pressed & J_SELECT) && !tet_hold_used) {
        uint8_t cur = tet_cur_shape;
        if (tet_hold_shape == 0xFF) {
            tet_hold_shape = cur;
            spawn_from_queue();
        } else {
            uint8_t swap = tet_hold_shape;
            tet_hold_shape = cur;
            spawn_piece(swap);
        }
        tet_hold_used = 1;
        sfx_rotate();
        tet_side_dirty = 1;
        return;
    }

    /* Horizontal movement with crisp DAS + Guideline Ground-Slide Move-Reset! */
    int8_t dx = 0;
    if (joy_pressed & J_LEFT) {
        dx = -1; das_d = J_LEFT; das_t = 8;
    } else if (joy_pressed & J_RIGHT) {
        dx = 1; das_d = J_RIGHT; das_t = 8;
    } else if (das_d && (joy & das_d)) {
        if (das_t > 0) das_t--;
        if (das_t == 0) {
            dx = (das_d == J_LEFT) ? -1 : 1;
            das_t = 3;
        }
    } else {
        das_d = 0;
    }

    if (dx != 0) {
        if (tet_can_place(tet_cur_shape, tet_cur_rot, (int8_t)(tet_cur_x + dx), tet_cur_y)) {
            tet_cur_x += dx;
            update_ghost();
            /* Extended Placement Lock Down: sliding on the ground resets lock delay (up to 15 times)! */
            if (tet_lock_tm > 0 && lock_resets < 15) {
                tet_lock_tm = 0;
                lock_resets++;
            }
            sfx_move();
        }
    }

    /* Rotation with full 10-offset SRS Wall, Floor & Downward T-Spin / Overhang Tuck Kicks! */
    if (joy_pressed & (J_A | J_B)) {
        uint8_t new_rot = (joy_pressed & J_A)
                          ? (uint8_t)((tet_cur_rot + 1) & 3)
                          : (uint8_t)((tet_cur_rot + 3) & 3);
        static const int8_t kick_x[10] = { 0, -1, 1,  0, -1, 1, -2, 2, -1,  1 };
        static const int8_t kick_y[10] = { 0,  0, 0,  1,  1, 1,  0, 0, -1, -1 };
        for (uint8_t k = 0; k < 10; k++) {
            int8_t nx = (int8_t)(tet_cur_x + kick_x[k]);
            int8_t ny = (int8_t)(tet_cur_y + kick_y[k]);
            if (tet_can_place(tet_cur_shape, new_rot, nx, ny)) {
                tet_cur_rot = new_rot;
                tet_cur_x = nx;
                tet_cur_y = ny;
                if (tet_cur_y > max_y_seen) {
                    max_y_seen = tet_cur_y;
                    lock_resets = 0;
                }
                update_ghost();
                if (tet_lock_tm > 0 && lock_resets < 15) {
                    tet_lock_tm = 0;
                    lock_resets++;
                }
                sfx_rotate();
                break;
            }
        }
    }

    /* Hard Drop (UP) — instant lock */
    if (joy_pressed & J_UP) {
        uint8_t dist = (uint8_t)(tet_ghost_y - tet_cur_y);
        tet_cur_y = tet_ghost_y;
        score += (uint32_t)dist * 2UL;
        if (score > hi_score) hi_score = score;
        if (dist >= 4) shake_timer = 3;
        hud_dirty = 1;
        lock_piece();
        return;
    }

    /* Gravity + Soft Drop (DOWN slides piece fast to floor WITHOUT instant-locking!) */
    uint16_t grav;
    if (joy & J_DOWN) {
        grav = 0x5800u; /* Snappy soft drop */
    } else {
        uint8_t lv = (level > 14) ? 14 : level;
        grav = (uint16_t)(0x0680u + (uint16_t)(lv - 1) * 0x0380u);
    }

    if (tet_can_place(tet_cur_shape, tet_cur_rot, tet_cur_x, (int8_t)(tet_cur_y + 1))) {
        tet_lock_tm = 0;
        uint16_t prev = fall_acc;
        fall_acc += grav;
        if (fall_acc < prev) {
            tet_cur_y++;
            if (tet_cur_y > max_y_seen) {
                max_y_seen = tet_cur_y;
                lock_resets = 0; /* Dropping to a new lower row refreshes all 15 slide resets! */
            }
            if (joy & J_DOWN) {
                score += 1;
                if (score > hi_score) hi_score = score;
                hud_dirty = 1;
            }
        }
    } else {
        /* Full 30-frame (0.5s) slide & tuck window even while holding Soft Drop! */
        tet_lock_tm++;
        if (tet_lock_tm >= 30) {
            lock_piece();
        }
    }
}
