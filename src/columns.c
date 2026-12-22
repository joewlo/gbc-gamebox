#pragma bank 6

#include <gb/gb.h>
#include <stdint.h>
#include <string.h>
#include "columns.h"
#include "game.h"
#include "tiles.h"
#include "audio.h"
#include "sram.h"
#include "bank0.h"

uint8_t  col_board[COL_H][COL_W];
uint8_t  col_cur[3]       = {1, 2, 3};
uint8_t  col_next[3]      = {4, 5, 6};
int8_t   col_cur_x        = 2;
int8_t   col_cur_y        = -2;
uint8_t  col_cur_sub_y    = 0;
uint8_t  col_phase        = COL_PHASE_FALL;
uint8_t  col_flash_tm     = 0;
uint8_t  col_chain        = 0;
uint8_t  col_max_chain    = 0;
uint16_t col_gems_cleared = 0;
uint8_t  col_board_dirty  = 1;
uint8_t  col_side_dirty   = 1;

static uint16_t col_rng          = 0xC015u;
static uint16_t col_fall_acc     = 0;
static uint8_t  col_lock_tm      = 0;
static uint8_t  col_das_d        = 0;
static uint8_t  col_das_t        = 0;
static uint8_t  col_grav_delay   = 0;
static uint8_t  col_pieces_cnt   = 0;
static uint16_t col_next_morph   = 25;

static uint8_t c_rng_next(void) {
    col_rng ^= (uint16_t)(col_rng << 7);
    col_rng ^= (uint16_t)(col_rng >> 9);
    col_rng ^= (uint16_t)(col_rng << 8);
    return (uint8_t)(col_rng & 0xFF);
}

static void col_banner(const char *msg, uint8_t dur) {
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

static void col_burst_sparkle(uint8_t r, uint8_t c) {
    static const int8_t vx_t[4] = { -2,  2, -2,  2 };
    static const int8_t vy_t[4] = { -2, -2,  2,  2 };
    uint8_t sx = (uint8_t)((COL_OX + c) * 8 + 8);
    uint8_t sy = (uint8_t)((COL_OY + r) * 8 + 16);
    for (uint8_t i = 0; i < MAX_SPARKLES; i++) {
        if (sparkles[i].timer == 0) {
            sparkles[i].x     = sx;
            sparkles[i].y     = sy;
            sparkles[i].vx    = vx_t[i & 3];
            sparkles[i].vy    = vy_t[i & 3];
            sparkles[i].timer = 14;
            return;
        }
    }
}

static void col_magic_fireworks(void) {
    static const int8_t dvx[8] = { -3,  0,  3, -3,  3, -3,  0,  3 };
    static const int8_t dvy[8] = { -3, -3, -3,  0,  0,  3,  3,  3 };
    uint8_t cx = (uint8_t)((COL_OX + 3) * 8 + 4);
    uint8_t cy = (uint8_t)((COL_OY + 7) * 8 + 12);
    for (uint8_t i = 0; i < MAX_SPARKLES; i++) {
        sparkles[i].x     = cx;
        sparkles[i].y     = cy;
        sparkles[i].vx    = dvx[i];
        sparkles[i].vy    = dvy[i];
        sparkles[i].timer = 18;
    }
}

static void gen_pillar(uint8_t out[3]) {
    col_pieces_cnt++;
    /* Every 14th pillar is the legendary FLASHING MAGIC JEWEL! */
    if (col_pieces_cnt >= 14) {
        col_pieces_cnt = 0;
        out[0] = COL_GEM_MAGIC;
        out[1] = COL_GEM_MAGIC;
        out[2] = COL_GEM_MAGIC;
        return;
    }
    /* Level 1 uses 5 gem types for super juicy early chains; Level 2+ unlocks all 6 gems! */
    uint8_t num_gems = (level >= 2) ? 6 : 5;
    out[0] = (uint8_t)((c_rng_next() % num_gems) + 1);
    out[1] = (uint8_t)((c_rng_next() % num_gems) + 1);
    out[2] = (uint8_t)((c_rng_next() % num_gems) + 1);
    /* Avoid accidental triple-same right out of the chute too often */
    if (out[0] == out[1] && out[1] == out[2] && (c_rng_next() & 1)) {
        out[1] = (uint8_t)(((out[1]) % num_gems) + 1);
    }
}

static uint8_t col_can_place(int8_t x, int8_t y) {
    if (x < 0 || x >= COL_W) return 0;
    int8_t bot = (int8_t)(y + 2);
    if (bot >= COL_H) return 0;
    for (int8_t k = 0; k < 3; k++) {
        int8_t r = (int8_t)(y + k);
        if (r >= 0 && col_board[r][x] != COL_EMPTY) return 0;
    }
    return 1;
}

static void col_gameover(uint8_t was_time_up) {
    if (col_max_chain > save_data.best_chain_col) {
        save_data.best_chain_col = col_max_chain;
        sram_save();
    }
    game_finish_run(time_attack_flag ? LB_COLUMNS_60S : LB_COLUMNS_END, was_time_up);
}

static void spawn_pillar(void) {
    col_cur[0]  = col_next[0];
    col_cur[1]  = col_next[1];
    col_cur[2]  = col_next[2];
    gen_pillar(col_next);

    col_cur_x     = 2;
    col_cur_y     = -2;
    col_cur_sub_y = 0;
    col_fall_acc  = 0;
    col_lock_tm   = 0;
    col_chain     = 0;
    col_phase     = COL_PHASE_FALL;
    col_side_dirty = 1;

    if (col_board[0][2] != COL_EMPTY) {
        col_gameover(0);
    }
}

/* Scan all 4 directions (Horizontal, Vertical, Diagonal \, Diagonal /) for 3+ matching gems! */
static uint8_t col_find_matches(void) {
    static const int8_t dr[4] = { 0, 1, 1,  1 };
    static const int8_t dc[4] = { 1, 0, 1, -1 };
    uint8_t matched_any = 0;

    for (uint8_t r = 0; r < COL_H; r++) {
        for (uint8_t c = 0; c < COL_W; c++) {
            uint8_t g = col_board[r][c] & COL_GEM_MASK;
            if (g == COL_EMPTY || g == COL_GEM_MAGIC) continue;

            for (uint8_t d = 0; d < 4; d++) {
                int8_t r1 = (int8_t)r + dr[d];
                int8_t c1 = (int8_t)c + dc[d];
                int8_t r2 = (int8_t)r1 + dr[d];
                int8_t c2 = (int8_t)c1 + dc[d];
                if (r2 < 0 || r2 >= COL_H || c2 < 0 || c2 >= COL_W) continue;

                if ((col_board[r1][c1] & COL_GEM_MASK) == g &&
                    (col_board[r2][c2] & COL_GEM_MASK) == g) {
                    col_board[r][c]   |= COL_MATCH_BIT;
                    col_board[r1][c1] |= COL_MATCH_BIT;
                    col_board[r2][c2] |= COL_MATCH_BIT;
                    matched_any = 1;

                    /* Extend run beyond 3 if 4, 5, or 6 in a row! */
                    int8_t nr = (int8_t)r2 + dr[d];
                    int8_t nc = (int8_t)c2 + dc[d];
                    while (nr >= 0 && nr < COL_H && nc >= 0 && nc < COL_W &&
                           (col_board[nr][nc] & COL_GEM_MASK) == g) {
                        col_board[nr][nc] |= COL_MATCH_BIT;
                        nr += dr[d];
                        nc += dc[d];
                    }
                }
            }
        }
    }

    if (matched_any) {
        col_chain++;
        if (col_chain > col_max_chain) col_max_chain = col_chain;
        col_phase    = COL_PHASE_FLASH;
        col_flash_tm = 14;
        col_board_dirty = 1;
        col_side_dirty  = 1;

        /* Burst sparkles on matched gems & ascending synesthetic SFX! */
        for (uint8_t r = 0; r < COL_H; r++) {
            for (uint8_t c = 0; c < COL_W; c++) {
                if (col_board[r][c] & COL_MATCH_BIT) col_burst_sparkle(r, c);
            }
        }
        if (col_chain >= 3) {
            shake_timer = (uint8_t)(col_chain * 2 + 2);
            sfx_gold_cube();
        } else if (col_chain == 2) {
            shake_timer = 4;
            sfx_silver_cube();
        } else {
            sfx_timeline_hit((uint8_t)(col_chain + 2));
        }
    }
    return matched_any;
}

static uint8_t col_step_gravity(void) {
    uint8_t moved = 0;
    for (int8_t r = COL_H - 2; r >= 0; r--) {
        for (uint8_t c = 0; c < COL_W; c++) {
            if (col_board[r][c] != COL_EMPTY && col_board[r + 1][c] == COL_EMPTY) {
                col_board[r + 1][c] = col_board[r][c];
                col_board[r][c]     = COL_EMPTY;
                moved = 1;
            }
        }
    }
    if (moved) col_board_dirty = 1;
    return moved;
}

static void col_erase_matched(void) {
    uint8_t erased = 0;
    uint8_t had_magic = 0;
    for (uint8_t r = 0; r < COL_H; r++) {
        for (uint8_t c = 0; c < COL_W; c++) {
            if (col_board[r][c] & COL_MATCH_BIT) {
                if ((col_board[r][c] & COL_GEM_MASK) == COL_GEM_MAGIC) had_magic = 1;
                col_board[r][c] = COL_EMPTY;
                erased++;
            }
        }
    }

    if (erased > 0) {
        uint8_t ch = (col_chain > 0) ? col_chain : 1;
        uint32_t mult = (uint32_t)ch * (uint32_t)ch;
        uint32_t pts  = (uint32_t)erased * 100UL * mult * (uint32_t)level;
        if (had_magic) pts += 2500UL * (uint32_t)level;

        score += pts;
        if (score > hi_score) {
            hi_score = score;
            new_best_flag = 1;
        }

        col_gems_cleared += erased;
        total_cleared     = col_gems_cleared;

        if (had_magic) {
            col_banner("*MAGIC JEWEL WIPE!* ", 100);
        } else if (ch >= 4) {
            char b[21];
            memcpy(b, "* MEGA CHAIN x0! *  ", 20);
            b[14] = (char)('0' + (ch % 10));
            b[20] = '\0';
            col_banner(b, 95);
        } else if (ch >= 2) {
            char b[21];
            memcpy(b, "   CHAIN x0 COMBO!  ", 20);
            b[10] = (char)('0' + (ch % 10));
            b[20] = '\0';
            col_banner(b, 75);
        }

        /* Seamless RGB555 Skin & Track Morph every 25 gems cleared! */
        if (col_gems_cleared >= col_next_morph && !morph_active) {
            col_next_morph += 25;
            level++;
            uint8_t next_s = (uint8_t)((cur_skin + 1) % NUM_SKINS);
            bank0_start_skin_morph(next_s, 2); /* mode 2 = preserve Columns jewel palettes! */
            char buf[21];
            memcpy(buf, "MORPH>> ", 8);
            bank0_get_skin_info(next_s, buf + 8, NULL, NULL);
            buf[18] = '!';
            buf[19] = ' ';
            buf[20] = '\0';
            col_banner(buf, 100);
        }

        col_board_dirty = 1;
        col_side_dirty  = 1;
        hud_dirty       = 1;
    }

    /* Enter animated cascade gravity phase! */
    col_phase      = COL_PHASE_GRAV;
    col_grav_delay = 0;
}

static void lock_pillar(void) {
    uint8_t overflow = 0;
    uint8_t is_magic = (col_cur[0] == COL_GEM_MAGIC);
    int8_t  bot_r    = (int8_t)(col_cur_y + 2);

    for (int8_t k = 0; k < 3; k++) {
        int8_t r = (int8_t)(col_cur_y + k);
        if (r < 0) {
            overflow = 1;
        } else if (r < COL_H) {
            col_board[r][col_cur_x] = col_cur[k];
        }
    }

    sfx_drop();
    col_board_dirty = 1;

    if (is_magic) {
        /* MAGIC JEWEL: identify target color beneath the pillar (or most frequent color if on floor)! */
        uint8_t target = 0;
        if (bot_r + 1 < COL_H) {
            target = col_board[bot_r + 1][col_cur_x] & COL_GEM_MASK;
        }
        if (target == 0 || target == COL_GEM_MAGIC) {
            uint8_t counts[7] = {0, 0, 0, 0, 0, 0, 0};
            uint8_t best_c = 0;
            for (uint8_t r = 0; r < COL_H; r++) {
                for (uint8_t c = 0; c < COL_W; c++) {
                    uint8_t g = col_board[r][c] & COL_GEM_MASK;
                    if (g >= 1 && g <= 6) {
                        counts[g]++;
                        if (counts[g] > best_c) { best_c = counts[g]; target = g; }
                    }
                }
            }
        }

        /* Mark ALL gems of target color + the 3 Magic Jewels for explosive wipe! */
        for (uint8_t r = 0; r < COL_H; r++) {
            for (uint8_t c = 0; c < COL_W; c++) {
                uint8_t g = col_board[r][c] & COL_GEM_MASK;
                if (g == COL_GEM_MAGIC || (target != 0 && g == target)) {
                    col_board[r][c] |= COL_MATCH_BIT;
                }
            }
        }
        col_chain    = 1;
        col_phase    = COL_PHASE_FLASH;
        col_flash_tm = 18;
        shake_timer  = 12;
        col_magic_fireworks();
        sfx_gold_cube();
        return;
    }

    if (overflow) {
        col_gameover(0);
        return;
    }

    /* Check for 3+ matches in any of the 4 directions! */
    if (!col_find_matches()) {
        spawn_pillar();
    }
}

void columns_start(uint8_t start_skin, uint8_t is_60s) {
    game_mode        = MODE_COLUMNS;
    time_attack_flag = is_60s ? 1 : 0;
    time_up_flag     = 0;
    time_frames      = 3600;
    cur_skin         = start_skin;
    save_data.last_skin = start_skin;

    memset(col_board, 0, sizeof(col_board));
    memset(sparkles,  0, sizeof(sparkles));

    score            = 0;
    hi_score         = sram_get_top_score(time_attack_flag ? LB_COLUMNS_60S : LB_COLUMNS_END);
    new_best_flag    = 0;
    level            = 1;
    total_cleared    = 0;
    col_gems_cleared = 0;
    col_chain        = 0;
    col_max_chain    = 0;
    col_pieces_cnt   = 0;
    col_next_morph   = 25;
    skin_flash_tm    = 0;
    shake_timer      = 0;
    banner_timer     = 0;

    col_rng ^= (uint16_t)(frame_counter * 211u + DIV_REG);
    if (col_rng == 0) col_rng = 0xC015u;

    gen_pillar(col_next);

    bank0_load_skin(cur_skin);
    bank0_load_columns_palettes();
    audio_ch_mute = 0;
    audio_play_song(cur_skin);

    game_state      = STATE_COLUMNS;
    col_board_dirty = 1;
    col_side_dirty  = 1;
    hud_dirty       = 1;
    call_render_init_screen(STATE_COLUMNS);
    spawn_pillar();
}

void columns_update(uint8_t joy, uint8_t joy_pressed) {
    if (joy_pressed & J_START) {
        game_state = STATE_PAUSED;
        pause_cursor = 0;
        audio_set_paused(1);
        call_render_init_screen(STATE_PAUSED);
        return;
    }
    if (joy_pressed & J_SELECT) {
        audio_toggle_mute();
        hud_dirty = 1;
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

    /* 60-Second Sprint Mode countdown */
    if (time_attack_flag) {
        if (time_frames > 0) {
            time_frames--;
            if ((time_frames % 60u) == 0) {
                hud_dirty = 1;
                col_side_dirty = 1;
                if (time_frames > 0 && time_frames <= 300u) sfx_menu_move();
            }
        } else {
            col_gameover(1);
            return;
        }
    }

    /* Phase 1: Flashing matched gems */
    if (col_phase == COL_PHASE_FLASH) {
        if (col_flash_tm > 0) {
            col_flash_tm--;
            if ((col_flash_tm & 1) == 0) col_board_dirty = 1;
        } else {
            col_erase_matched();
        }
        return;
    }

    /* Phase 2: Animated gem cascade gravity + chain reaction check! */
    if (col_phase == COL_PHASE_GRAV) {
        if (col_grav_delay > 0) {
            col_grav_delay--;
        } else {
            if (col_step_gravity()) {
                col_grav_delay = 1;
            } else {
                /* Everything settled -> check for CHAIN COMBO matches! */
                if (!col_find_matches()) {
                    spawn_pillar();
                }
            }
        }
        return;
    }

    /* Phase 0: Active 3-gem pillar falling controls */
    int8_t dx = 0;
    if (joy_pressed & J_LEFT) {
        dx = -1; col_das_d = J_LEFT; col_das_t = 8;
    } else if (joy_pressed & J_RIGHT) {
        dx = 1; col_das_d = J_RIGHT; col_das_t = 8;
    } else if (col_das_d && (joy & col_das_d)) {
        if (col_das_t > 0) col_das_t--;
        if (col_das_t == 0) {
            dx = (col_das_d == J_LEFT) ? -1 : 1;
            col_das_t = 3;
        }
    } else {
        col_das_d = 0;
    }

    if (dx != 0 && col_can_place((int8_t)(col_cur_x + dx), col_cur_y)) {
        col_cur_x += dx;
        if (col_lock_tm > 0 && col_lock_tm < 20) col_lock_tm = 0;
        sfx_move();
    }

    /* A = Cycle gems DOWN inside pillar; B = Cycle gems UP! */
    if (joy_pressed & J_A) {
        uint8_t tmp = col_cur[2];
        col_cur[2] = col_cur[1];
        col_cur[1] = col_cur[0];
        col_cur[0] = tmp;
        sfx_rotate();
    } else if (joy_pressed & J_B) {
        uint8_t tmp = col_cur[0];
        col_cur[0] = col_cur[1];
        col_cur[1] = col_cur[2];
        col_cur[2] = tmp;
        sfx_rotate();
    }

    /* UP = Hard Drop! */
    if (joy_pressed & J_UP) {
        uint8_t dist = 0;
        while (col_can_place(col_cur_x, (int8_t)(col_cur_y + 1))) {
            col_cur_y++;
            dist++;
        }
        col_cur_sub_y = 0;
        score += (uint32_t)dist * 2UL;
        if (score > hi_score) hi_score = score;
        if (dist >= 3) shake_timer = 2;
        hud_dirty = 1;
        lock_pillar();
        return;
    }

    /* Gravity + Soft Drop (with generous ground slide!) */
    uint16_t grav;
    if (joy & J_DOWN) {
        grav = 0x5400u;
    } else {
        uint8_t lv = (level > 12) ? 12 : level;
        grav = (uint16_t)(0x0680u + (uint16_t)(lv - 1) * 0x02C0u);
    }

    if (col_can_place(col_cur_x, (int8_t)(col_cur_y + 1))) {
        col_lock_tm = 0;
        uint16_t prev = col_fall_acc;
        col_fall_acc += grav;
        if (col_fall_acc < prev) {
            col_cur_y++;
            if (joy & J_DOWN) {
                score += 1;
                if (score > hi_score) hi_score = score;
                hud_dirty = 1;
            }
        }
        col_cur_sub_y = (uint8_t)(col_fall_acc >> 13);
    } else {
        col_cur_sub_y = 0;
        col_lock_tm++;
        if (col_lock_tm >= 26) {
            lock_pillar();
        }
    }
}
