#pragma bank 5

#include <gb/gb.h>
#include <stdint.h>
#include <string.h>
#include "g2048.h"
#include "game.h"
#include "tiles.h"
#include "audio.h"
#include "sram.h"
#include "bank0.h"

uint8_t  g2048_grid[4][4];
uint8_t  g2048_pop[4][4];
uint8_t  g2048_spawn_r     = 0;
uint8_t  g2048_spawn_c     = 0;
uint8_t  g2048_spawn_tm    = 0;
uint8_t  g2048_anim_active = 0;
uint16_t g2048_max_tile    = 2;
uint8_t  g2048_moves       = 0;
uint8_t  g2048_can_undo    = 0;
uint8_t  g2048_won_flag    = 0;
uint8_t  g2048_dirty       = 1;

static uint8_t  prev_grid[4][4];
static uint32_t prev_score     = 0;
static uint8_t  snap_grid[4][4];
static uint32_t snap_score     = 0;
static uint8_t  merged_mask[4][4];
static uint8_t  anim_dir       = 0;
static uint8_t  anim_delay     = 0;
static uint8_t  anim_any_moved = 0;
static uint32_t anim_gained    = 0;
static uint8_t  anim_best_exp  = 0;
static uint16_t rng2048        = 0x2048u;
static uint8_t  next_morph_exp = 6; /* 2^6 = 64 -> triggers first track morph! */

static uint8_t r2048_next(void) {
    rng2048 ^= (uint16_t)(rng2048 << 7);
    rng2048 ^= (uint16_t)(rng2048 >> 9);
    rng2048 ^= (uint16_t)(rng2048 << 8);
    return (uint8_t)(rng2048 & 0xFF);
}

static void g2048_banner(const char *msg, uint8_t dur) {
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

static void g2048_spawn_sparkle_px(uint8_t sx, uint8_t sy, uint8_t dur) {
    for (uint8_t i = 0; i < MAX_SPARKLES; i++) {
        if (sparkles[i].timer == 0) {
            sparkles[i].x = sx;
            sparkles[i].y = sy;
            sparkles[i].vx = 0;
            sparkles[i].vy = 0;
            sparkles[i].timer = dur;
            return;
        }
    }
}

static void g2048_burst_card(uint8_t r, uint8_t c) {
    uint8_t bx = (uint8_t)((2 + c * 4) * 8 + 8);
    uint8_t by = (uint8_t)((3 + r * 3) * 8 + 16);
    g2048_spawn_sparkle_px(bx,                by,                14);
    g2048_spawn_sparkle_px((uint8_t)(bx + 24), by,               14);
    g2048_spawn_sparkle_px(bx,                (uint8_t)(by + 16), 14);
    g2048_spawn_sparkle_px((uint8_t)(bx + 24),(uint8_t)(by + 16), 14);
}

static uint16_t exp_to_val(uint8_t e) {
    if (e == 0) return 0;
    if (e > 13) e = 13;
    return (uint16_t)(1u << e);
}

static uint8_t spawn_random_tile(uint8_t animate) {
    uint8_t empty_pos[16];
    uint8_t count = 0;
    for (uint8_t r = 0; r < 4; r++) {
        for (uint8_t c = 0; c < 4; c++) {
            if (g2048_grid[r][c] == 0) {
                empty_pos[count++] = (uint8_t)((r << 2) | c);
            }
        }
    }
    if (count == 0) return 0;
    uint8_t pick = empty_pos[r2048_next() % count];
    uint8_t r = (uint8_t)(pick >> 2);
    uint8_t c = (uint8_t)(pick & 3);
    g2048_grid[r][c] = ((r2048_next() % 10) == 0) ? 2 : 1;
    if (animate) {
        g2048_spawn_r  = r;
        g2048_spawn_c  = c;
        g2048_spawn_tm = 8;
        uint8_t cx = (uint8_t)((2 + c * 4 + 1) * 8 + 12);
        uint8_t cy = (uint8_t)((3 + r * 3 + 1) * 8 + 16);
        g2048_spawn_sparkle_px(cx, cy, 10);
    }
    return 1;
}

static uint8_t has_any_move(void) {
    for (uint8_t r = 0; r < 4; r++) {
        for (uint8_t c = 0; c < 4; c++) {
            uint8_t v = g2048_grid[r][c];
            if (v == 0) return 1;
            if (c < 3 && g2048_grid[r][c + 1] == v) return 1;
            if (r < 3 && g2048_grid[r + 1][c] == v) return 1;
        }
    }
    return 0;
}

static void finish_slide_move(void) {
    g2048_anim_active = 0;

    if (!anim_any_moved) {
        sfx_move();
        return;
    }

    /* Commit 1-step Undo snapshot */
    memcpy(prev_grid, snap_grid, sizeof(prev_grid));
    prev_score = snap_score;
    g2048_can_undo = 1;
    g2048_moves++;

    score += anim_gained;
    if (score > hi_score) {
        hi_score = score;
        new_best_flag = 1;
    }

    /* Spawn new tile with pop-in materialize animation! */
    spawn_random_tile(1);

    /* Track max tile & trigger synesthetic SFX + automatic Track Morph milestones */
    uint8_t max_e = 1;
    for (uint8_t r = 0; r < 4; r++) {
        for (uint8_t c = 0; c < 4; c++) {
            if (g2048_grid[r][c] > max_e) max_e = g2048_grid[r][c];
        }
    }
    g2048_max_tile = exp_to_val(max_e);
    total_cleared  = g2048_max_tile;

    if (anim_best_exp >= 11 && !g2048_won_flag) {
        g2048_won_flag = 1;
        shake_timer = 12;
        sfx_gold_cube();
        g2048_banner("* 2048 ACHIEVED! *  ", 130);
    } else if (anim_best_exp >= 9) {
        shake_timer = 8;
        sfx_gold_cube();
        g2048_banner("  GOLD TILE MERGE!  ", 80);
    } else if (anim_best_exp >= 7) {
        shake_timer = 5;
        sfx_silver_cube();
        g2048_banner(" SILVER TILE MERGE! ", 70);
    } else if (anim_best_exp > 0) {
        sfx_timeline_hit(anim_best_exp);
    } else {
        sfx_move();
    }

    if (max_e >= next_morph_exp && !morph_active) {
        next_morph_exp = (uint8_t)(max_e + 1);
        uint8_t next_s = (uint8_t)((cur_skin + 1) % NUM_SKINS);
        bank0_start_skin_morph(next_s, 1);
        char buf[21];
        memcpy(buf, "MORPH>> ", 8);
        bank0_get_skin_info(next_s, buf + 8, NULL, NULL);
        buf[18] = '!';
        buf[19] = ' ';
        buf[20] = '\0';
        g2048_banner(buf, 95);
    }

    g2048_dirty = 1;
    hud_dirty = 1;

    if (!has_any_move()) {
        if (g2048_max_tile > save_data.best_tile_2048) {
            save_data.best_tile_2048 = g2048_max_tile;
            sram_save();
        }
        game_finish_run(time_attack_flag ? LB_2048_60S : LB_2048_END, 0);
    }
}

/* Advance all tiles by 1 cell in anim_dir (authentic single-merge-per-move rule!). */
static uint8_t step_slide_once(uint8_t emit_fx) {
    uint8_t step_moved = 0;
    int8_t dr = 0, dc = 0;
    if      (anim_dir == 0) dc = -1; /* LEFT */
    else if (anim_dir == 1) dc =  1; /* RIGHT */
    else if (anim_dir == 2) dr = -1; /* UP */
    else                    dr =  1; /* DOWN */

    /* Scan order leads from the destination edge backward so chains advance cleanly! */
    for (uint8_t a = 0; a < 4; a++) {
        for (uint8_t b = 1; b < 4; b++) {
            uint8_t r, c;
            if      (anim_dir == 0) { r = a; c = b; }
            else if (anim_dir == 1) { r = a; c = (uint8_t)(3 - b); }
            else if (anim_dir == 2) { r = b; c = a; }
            else                    { r = (uint8_t)(3 - b); c = a; }

            uint8_t v = g2048_grid[r][c];
            if (v == 0) continue;

            uint8_t nr = (uint8_t)((int8_t)r + dr);
            uint8_t nc = (uint8_t)((int8_t)c + dc);
            uint8_t nv = g2048_grid[nr][nc];

            if (nv == 0) {
                g2048_grid[nr][nc]  = v;
                merged_mask[nr][nc] = merged_mask[r][c];
                g2048_grid[r][c]    = 0;
                merged_mask[r][c]   = 0;
                step_moved = 1;
                if (emit_fx) {
                    /* Directional motion streak sparkle behind sliding tile */
                    uint8_t sx = (uint8_t)((2 + c * 4 + 1) * 8 + 12);
                    uint8_t sy = (uint8_t)((3 + r * 3 + 1) * 8 + 16);
                    g2048_spawn_sparkle_px(sx, sy, 6);
                }
            } else if (nv == v && !merged_mask[r][c] && !merged_mask[nr][nc]) {
                uint8_t merged = (uint8_t)(v + 1);
                if (merged > 13) merged = 13;
                g2048_grid[nr][nc]  = merged;
                merged_mask[nr][nc] = 1;
                g2048_grid[r][c]    = 0;
                merged_mask[r][c]   = 0;
                g2048_pop[nr][nc]   = 10; /* Blazing flash-pop animation! */
                anim_gained += (uint32_t)exp_to_val(merged);
                if (merged > anim_best_exp) anim_best_exp = merged;
                step_moved = 1;
                if (emit_fx) {
                    g2048_burst_card(nr, nc);
                }
            }
        }
    }

    if (step_moved) {
        anim_any_moved = 1;
        g2048_dirty = 1;
    } else {
        finish_slide_move();
    }
    return step_moved;
}

static void start_slide_move(uint8_t dir) {
    /* Input buffering: if a previous slide is still finishing, snap-complete it first! */
    while (g2048_anim_active) {
        step_slide_once(0);
    }

    memcpy(snap_grid, g2048_grid, sizeof(snap_grid));
    snap_score = score;
    memset(merged_mask, 0, sizeof(merged_mask));

    anim_dir       = dir;
    anim_delay     = 2;
    anim_any_moved = 0;
    anim_gained    = 0;
    anim_best_exp  = 0;
    g2048_anim_active = 1;

    /* Run first slide step immediately on button press for zero-latency feel! */
    step_slide_once(1);
}

void g2048_start(uint8_t start_skin, uint8_t is_60s) {
    game_mode        = MODE_2048;
    time_attack_flag = is_60s ? 1 : 0;
    time_up_flag     = 0;
    time_frames      = 3600;
    cur_skin         = start_skin;
    save_data.last_skin = start_skin;

    memset(g2048_grid, 0, sizeof(g2048_grid));
    memset(g2048_pop,  0, sizeof(g2048_pop));
    memset(sparkles,   0, sizeof(sparkles));

    score             = 0;
    hi_score          = sram_get_top_score(time_attack_flag ? LB_2048_60S : LB_2048_END);
    new_best_flag     = 0;
    level             = 1;
    total_cleared     = 2;
    g2048_max_tile    = 2;
    g2048_moves       = 0;
    g2048_can_undo    = 0;
    g2048_won_flag    = 0;
    g2048_anim_active = 0;
    g2048_spawn_tm    = 0;
    next_morph_exp    = 6;
    banner_timer      = 0;
    shake_timer       = 0;

    rng2048 ^= (uint16_t)(frame_counter * 173u + DIV_REG);
    if (rng2048 == 0) rng2048 = 0x2048u;

    spawn_random_tile(0);
    spawn_random_tile(1);

    bank0_load_skin(cur_skin);
    bank0_load_tetris_palettes();
    audio_ch_mute = 0;
    audio_play_song(cur_skin);

    game_state  = STATE_2048;
    g2048_dirty = 1;
    hud_dirty   = 1;
    call_render_init_screen(STATE_2048);
}

void g2048_update(uint8_t joy_pressed) {
    if (joy_pressed & J_START) {
        while (g2048_anim_active) step_slide_once(0);
        game_state = STATE_PAUSED;
        pause_cursor = 0;
        audio_set_paused(1);
        call_render_init_screen(STATE_PAUSED);
        return;
    }

    if (shake_timer > 0) shake_timer--;
    if (banner_timer > 0) {
        banner_timer--;
        if (banner_timer == 0) hud_dirty = 1;
    }
    for (uint8_t i = 0; i < MAX_SPARKLES; i++) {
        if (sparkles[i].timer > 0) sparkles[i].timer--;
    }

    /* 60-Second Sprint Mode countdown for 2048! */
    if (time_attack_flag) {
        if (time_frames > 0) {
            time_frames--;
            if ((time_frames % 60u) == 0) {
                hud_dirty = 1;
                if (time_frames > 0 && time_frames <= 300u) sfx_menu_move();
            }
        } else {
            while (g2048_anim_active) step_slide_once(0);
            if (g2048_max_tile > save_data.best_tile_2048) {
                save_data.best_tile_2048 = g2048_max_tile;
                sram_save();
            }
            game_finish_run(LB_2048_60S, 1);
            return;
        }
    }

    /* Tick merge-pop flash timers */
    for (uint8_t r = 0; r < 4; r++) {
        for (uint8_t c = 0; c < 4; c++) {
            if (g2048_pop[r][c] > 0) {
                g2048_pop[r][c]--;
                if (g2048_pop[r][c] == 5 || g2048_pop[r][c] == 0) {
                    g2048_dirty = 1;
                }
            }
        }
    }

    /* Tick new-tile spawn materialize timer */
    if (g2048_spawn_tm > 0) {
        g2048_spawn_tm--;
        if (g2048_spawn_tm == 4 || g2048_spawn_tm == 0) {
            g2048_dirty = 1;
        }
    }

    /* Advance animated step-slide every 2 frames (~30 hops/sec, silky & super snappy!) */
    if (g2048_anim_active) {
        if (anim_delay > 0) {
            anim_delay--;
        } else {
            anim_delay = 2;
            step_slide_once(1);
            if (game_state != STATE_2048) return;
        }
    }

    /* B = 1-step Undo! */
    if ((joy_pressed & J_B) && g2048_can_undo) {
        while (g2048_anim_active) step_slide_once(0);
        memcpy(g2048_grid, prev_grid, sizeof(g2048_grid));
        memset(g2048_pop, 0, sizeof(g2048_pop));
        g2048_spawn_tm = 0;
        score = prev_score;
        g2048_can_undo = 0;
        g2048_dirty = 1;
        hud_dirty = 1;
        sfx_rotate();
        g2048_banner("   UNDO MOVE!       ", 45);
        return;
    }

    /* SELECT = Morph to next Skin & Track on demand! */
    if ((joy_pressed & J_SELECT) && !morph_active) {
        uint8_t next_s = (uint8_t)((cur_skin + 1) % NUM_SKINS);
        bank0_start_skin_morph(next_s, 1);
        char buf[21];
        memcpy(buf, "MORPH>> ", 8);
        bank0_get_skin_info(next_s, buf + 8, NULL, NULL);
        buf[18] = '!';
        buf[19] = ' ';
        buf[20] = '\0';
        g2048_banner(buf, 80);
        return;
    }

    if      (joy_pressed & J_LEFT)  start_slide_move(0);
    else if (joy_pressed & J_RIGHT) start_slide_move(1);
    else if (joy_pressed & J_UP)    start_slide_move(2);
    else if (joy_pressed & J_DOWN)  start_slide_move(3);
}
