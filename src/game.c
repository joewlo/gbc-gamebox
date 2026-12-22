#include <gb/gb.h>
#include <string.h>
#include "game.h"
#include "tiles.h"
#include "audio.h"
#include "sram.h"
#include "bank0.h"

#define SQUARES_PER_SKIN  12
#define MORPH_TIME_FRAMES 2400u /* ~40 seconds -> automatic seamless Track/Theme Morph! */

uint8_t  game_state       = STATE_TITLE;
uint8_t  game_mode        = MODE_CHALLENGE;
uint8_t  time_attack_flag = 0;
uint8_t  time_up_flag     = 0;
uint8_t  cur_skin         = 0;
uint8_t  menu_cursor      = 0;
uint8_t  menu_submode[4]  = {0, 0, 0, 0};
uint8_t  pause_cursor     = 0;
uint8_t  juke_ch_cursor   = 0;
uint8_t  hs_lb_cursor     = 0;

uint8_t  pending_lb       = 0;
uint8_t  pending_rank     = 0xFF;
char     entry_initials[4] = "JOE";
uint8_t  entry_slot       = 0;

uint8_t  board[BOARD_H][BOARD_W];
uint8_t  board_dirty    = 1;
uint8_t  hud_dirty      = 1;
uint8_t  next_dirty     = 1;
uint8_t  screen_dirty   = 1;

uint8_t  active_blk[4];
int8_t   active_x       = 7;
int8_t   active_y       = -2;
uint8_t  active_sub_y   = 0;
uint8_t  next_queue[3][4];

uint32_t score          = 0;
uint32_t hi_score       = 0;
uint8_t  new_best_flag  = 0;
uint8_t  level          = 1;
uint16_t total_cleared  = 0;
uint8_t  skin_cleared   = 0;
uint16_t morph_frames   = 0;
uint8_t  sweep_cells    = 0;
uint8_t  sweep_display  = 0;
uint8_t  sweep_badge_tm = 0;
uint8_t  combo_streak   = 0;
uint16_t max_combo      = 0;
uint16_t time_frames    = 3600;

uint8_t  skin_flash_tm  = 0;
uint8_t  shake_timer    = 0;
uint8_t  banner_timer   = 0;
uint8_t  banner_seq     = 0;
char     banner_text[21];
Sparkle  sparkles[MAX_SPARKLES];
uint16_t frame_counter  = 0;

/* Internal physics state */
static uint16_t rng_state     = 0xACE1u;
static uint16_t fall_accum    = 0;
static uint8_t  lock_timer    = 0;
static uint8_t  das_dir       = 0;
static uint8_t  das_timer     = 0;
static uint8_t  prev_tl_col   = 0;
static uint8_t  sweep_cols    = 0;
static uint8_t  pieces_spawned = 0;
static uint8_t  cascade_active = 0;
static uint8_t  cascade_delay  = 0;
static uint8_t  prev_marked_cnt = 0;

/* Fast 16-bit xorshift PRNG */
static uint8_t rng_next(void) {
    rng_state ^= (uint16_t)(rng_state << 7);
    rng_state ^= (uint16_t)(rng_state >> 9);
    rng_state ^= (uint16_t)(rng_state << 8);
    return (uint8_t)(rng_state & 0xFF);
}

static void set_banner(const char *msg, uint8_t duration) {
    uint8_t i = 0;
    while (i < 20 && msg[i] != '\0') {
        banner_text[i] = msg[i];
        i++;
    }
    while (i < 20) {
        banner_text[i] = ' ';
        i++;
    }
    banner_text[20] = '\0';
    banner_timer = duration;
    banner_seq++;
    hud_dirty = 1;
}

static void spawn_sparkle(uint8_t col, uint8_t row) {
    for (uint8_t i = 0; i < MAX_SPARKLES; i++) {
        if (sparkles[i].timer == 0) {
            sparkles[i].x = (uint8_t)((WELL_TILE_X + col) * 8 + 8);
            sparkles[i].y = (uint8_t)((WELL_TILE_Y + row) * 8 + 16);
            sparkles[i].vx = 0;
            sparkles[i].vy = -1;
            sparkles[i].timer = 14;
            return;
        }
    }
}

/* Generate an authentic Lumines 2x2 block with balanced color distributions */
static void gen_piece(uint8_t out[4]) {
    /* Weighted patterns:
       0..3: 3-of-one + 1-of-other (most fun & strategic!)
       4..5: 2x2 vertical/horizontal split
       6:    2x2 solid mono (great for quick combos!)
       7:    2x2 checkerboard
    */
    uint8_t r = rng_next();
    uint8_t base = (r & 1) ? CELL_A : CELL_B;
    uint8_t alt  = (base == CELL_A) ? CELL_B : CELL_A;
    uint8_t pat  = (uint8_t)((r >> 1) & 7);

    if (pat <= 3) {
        out[0] = base; out[1] = base; out[2] = base; out[3] = base;
        out[pat] = alt;
    } else if (pat == 4) {
        out[0] = base; out[1] = alt;  out[2] = base; out[3] = alt;
    } else if (pat == 5) {
        out[0] = base; out[1] = base; out[2] = alt;  out[3] = alt;
    } else if (pat == 6) {
        out[0] = base; out[1] = base; out[2] = base; out[3] = base;
    } else {
        out[0] = base; out[1] = alt;  out[2] = alt;  out[3] = base;
    }

    /* ~1 in 10 pieces contains a glowing Chain/Special block! */
    pieces_spawned++;
    if (pieces_spawned >= 10 && (rng_next() & 3) == 0) {
        pieces_spawned = 0;
        uint8_t slot = (uint8_t)(rng_next() & 3);
        out[slot] |= CELL_SPECIAL;
    }
}

/* Can the 2x2 piece sit at (px, py)?
   py in [-2..8]. Cells with r < 0 are in the drop lane (always clear horizontally if px in 0..14). */
static uint8_t can_place(int8_t px, int8_t py) {
    if (px < 0 || px > BOARD_W - 2) return 0;
    if (py > BOARD_H - 2) return 0;

    for (int8_t dy = 0; dy < 2; dy++) {
        int8_t r = (int8_t)(py + dy);
        if (r < 0) continue;
        if (board[r][px] != CELL_EMPTY) return 0;
        if (board[r][px + 1] != CELL_EMPTY) return 0;
    }
    return 1;
}

/* Unified End-of-Run handler: saves secondary trophies & routes to Arcade Initials if Top-3! */
void game_finish_run(uint8_t lb_id, uint8_t was_time_up) {
    audio_stop();
    if (was_time_up) sfx_skin_change();
    else             sfx_gameover();

    time_up_flag = was_time_up;
    pending_lb   = lb_id;

    uint8_t trophy_changed = 0;
    if (game_mode == MODE_SINGLE_SKIN && score > save_data.skin_hi[cur_skin]) {
        save_data.skin_hi[cur_skin] = score;
        trophy_changed = 1;
    }
    if (game_mode == MODE_CHALLENGE || game_mode == MODE_TIME60 || game_mode == MODE_SINGLE_SKIN) {
        if (max_combo > save_data.best_combo) { save_data.best_combo = max_combo; trophy_changed = 1; }
        if (level > save_data.best_level)     { save_data.best_level = level;     trophy_changed = 1; }
    }
    if (trophy_changed) sram_save();

    pending_rank = sram_check_rank(lb_id, score);
    if (pending_rank < LB_TOP_N) {
        new_best_flag = (pending_rank == 0) ? 1 : 0;
        entry_initials[0] = save_data.last_initials[0];
        entry_initials[1] = save_data.last_initials[1];
        entry_initials[2] = save_data.last_initials[2];
        entry_initials[3] = '\0';
        entry_slot = 0;
        game_state = STATE_INITIALS;
        call_render_init_screen(STATE_INITIALS);
    } else {
        new_best_flag = 0;
        game_state = STATE_GAMEOVER;
        call_render_init_screen(STATE_GAMEOVER);
    }
}

static void spawn_next_piece(void) {
    for (uint8_t i = 0; i < 4; i++) active_blk[i] = next_queue[0][i];
    for (uint8_t q = 0; q < 2; q++) {
        for (uint8_t i = 0; i < 4; i++) next_queue[q][i] = next_queue[q + 1][i];
    }
    gen_piece(next_queue[2]);

    active_x = 7;
    active_y = -2;
    active_sub_y = 0;
    fall_accum = 0;
    lock_timer = 0;
    next_dirty = 1;

    /* Check top-out condition */
    if (board[0][7] != CELL_EMPTY || board[0][8] != CELL_EMPTY) {
        uint8_t lb = (game_mode == MODE_TIME60) ? LB_LUMINO_60S : LB_LUMINO_END;
        game_finish_run(lb, 0);
    }
}

/* Scan the 16x10 board for all 2x2 same-color squares + Chain/Special flood fills!
   Uses fast 1D row pointers for minimal SM83 cycle cost. */
static void scan_squares(void) {
    uint8_t *p = &board[0][0];
    uint8_t i;

    /* 1. Clear old MARKED flags (preserve SWEPT cells already caught by the timeline) */
    for (i = 0; i < (BOARD_W * BOARD_H); i++) {
        p[i] &= (uint8_t)(~CELL_MARKED);
    }

    /* 2. Detect all overlapping 2x2 monochrome squares */
    uint8_t has_special_marked = 0;
    for (uint8_t r = 0; r < BOARD_H - 1; r++) {
        uint8_t *row0 = board[r];
        uint8_t *row1 = board[r + 1];
        for (uint8_t c = 0; c < BOARD_W - 1; c++) {
            uint8_t a = row0[c];
            uint8_t col0 = a & CELL_COLOR_MASK;
            if (col0 == CELL_EMPTY) continue;
            uint8_t b = row0[c + 1];
            uint8_t d = row1[c];
            uint8_t e = row1[c + 1];
            if ((a | b | d | e) & CELL_SWEPT) continue;
            if ((b & CELL_COLOR_MASK) == col0 &&
                (d & CELL_COLOR_MASK) == col0 &&
                (e & CELL_COLOR_MASK) == col0) {
                row0[c]     = (uint8_t)(a | CELL_MARKED);
                row0[c + 1] = (uint8_t)(b | CELL_MARKED);
                row1[c]     = (uint8_t)(d | CELL_MARKED);
                row1[c + 1] = (uint8_t)(e | CELL_MARKED);
                if ((a | b | d | e) & CELL_SPECIAL) has_special_marked = 1;
            }
        }
    }

    /* 3. Chain / Special block BFS flood-fill (only runs if a Special block is in a 2x2!) */
    if (has_special_marked) {
        static uint8_t bfs_q[BOARD_W * BOARD_H];
        uint8_t q_head = 0, q_tail = 0;

        for (i = 0; i < (BOARD_W * BOARD_H); i++) {
            if ((p[i] & (CELL_MARKED | CELL_SPECIAL)) == (CELL_MARKED | CELL_SPECIAL)) {
                bfs_q[q_tail++] = i;
            }
        }

        while (q_head < q_tail) {
            uint8_t pos = bfs_q[q_head++];
            uint8_t r = (uint8_t)(pos >> 4);
            uint8_t c = (uint8_t)(pos & 0x0F);
            uint8_t target_col = p[pos] & CELL_COLOR_MASK;

            if (r > 0) {
                uint8_t ni = (uint8_t)(pos - 16);
                if ((p[ni] & CELL_COLOR_MASK) == target_col && !(p[ni] & (CELL_MARKED | CELL_SWEPT))) {
                    p[ni] |= CELL_MARKED; bfs_q[q_tail++] = ni;
                }
            }
            if (r < BOARD_H - 1) {
                uint8_t ni = (uint8_t)(pos + 16);
                if ((p[ni] & CELL_COLOR_MASK) == target_col && !(p[ni] & (CELL_MARKED | CELL_SWEPT))) {
                    p[ni] |= CELL_MARKED; bfs_q[q_tail++] = ni;
                }
            }
            if (c > 0) {
                uint8_t ni = (uint8_t)(pos - 1);
                if ((p[ni] & CELL_COLOR_MASK) == target_col && !(p[ni] & (CELL_MARKED | CELL_SWEPT))) {
                    p[ni] |= CELL_MARKED; bfs_q[q_tail++] = ni;
                }
            }
            if (c < BOARD_W - 1) {
                uint8_t ni = (uint8_t)(pos + 1);
                if ((p[ni] & CELL_COLOR_MASK) == target_col && !(p[ni] & (CELL_MARKED | CELL_SWEPT))) {
                    p[ni] |= CELL_MARKED; bfs_q[q_tail++] = ni;
                }
            }
        }
    }

    /* Count newly marked cells to trigger synesthetic chime */
    uint8_t marked_cnt = 0;
    for (i = 0; i < (BOARD_W * BOARD_H); i++) {
        if (p[i] & CELL_MARKED) marked_cnt++;
    }
    if (marked_cnt > prev_marked_cnt) {
        sfx_square_formed();
    }
    prev_marked_cnt = marked_cnt;
    board_dirty = 1;
}

/* Step column-by-column gravity by 1 row (fast row-major pointer loop).
   Returns 1 if any block fell, 0 if everything is settled. */
static uint8_t step_gravity(void) {
    uint8_t moved = 0;
    for (int8_t r = BOARD_H - 2; r >= 0; r--) {
        uint8_t *row0 = board[r];
        uint8_t *row1 = board[r + 1];
        for (uint8_t c = 0; c < BOARD_W; c++) {
            uint8_t v = row0[c];
            if (v != CELL_EMPTY && row1[c] == CELL_EMPTY) {
                row1[c] = v;
                row0[c] = CELL_EMPTY;
                moved = 1;
            }
        }
    }
    if (moved) board_dirty = 1;
    return moved;
}

/* Drop a single column cell down to the lowest open row immediately (used when locking a split piece cleanly) */
static void lock_active_piece(void) {
    /* Place bottom row first, then top row, into each of the 2 columns.
       If a column overflows above row 0, we trigger game over cleanly on next spawn. */
    uint8_t overflow = 0;

    for (uint8_t col_off = 0; col_off < 2; col_off++) {
        uint8_t c = (uint8_t)(active_x + col_off);
        uint8_t bot_cell = active_blk[2 + col_off];
        uint8_t top_cell = active_blk[col_off];

        /* Find lowest row at or below active_y+1 that is empty in this column,
           OR place directly at active_y/active_y+1 and let cascade gravity drop split halves! */
        int8_t r_bot = (int8_t)(active_y + 1);
        int8_t r_top = active_y;

        if (r_bot >= 0 && r_bot < BOARD_H && board[r_bot][c] == CELL_EMPTY) {
            board[r_bot][c] = bot_cell;
        } else {
            /* Find highest empty cell in column c */
            int8_t dst = -1;
            for (int8_t rr = BOARD_H - 1; rr >= 0; rr--) {
                if (board[rr][c] == CELL_EMPTY) { dst = rr; break; }
            }
            if (dst >= 0) board[dst][c] = bot_cell;
            else overflow = 1;
        }

        if (r_top >= 0 && r_top < BOARD_H && board[r_top][c] == CELL_EMPTY) {
            board[r_top][c] = top_cell;
        } else {
            int8_t dst = -1;
            for (int8_t rr = BOARD_H - 1; rr >= 0; rr--) {
                if (board[rr][c] == CELL_EMPTY) { dst = rr; break; }
            }
            if (dst >= 0) board[dst][c] = top_cell;
            else overflow = 1;
        }
    }

    sfx_drop();
    board_dirty = 1;

    /* Run animated split-gravity cascade if any half is floating */
    if (step_gravity()) {
        cascade_active = 1;
        cascade_delay = 1;
    } else {
        scan_squares();
    }

    if (overflow) {
        /* Force top-out check */
        board[0][7] = CELL_A;
    }
    spawn_next_piece();
}

static void trigger_next_skin(void) {
    if (morph_active) return;
    uint8_t next_s = (uint8_t)((cur_skin + 1) % NUM_SKINS);
    level++;
    skin_cleared = 0;
    morph_frames = 0;

    /* Smooth 24-frame RGB555 palette crossfade -> VRAM tile swap -> beat-drop into next track! */
    bank0_start_skin_morph(next_s, 0);

    char buf[21];
    memcpy(buf, "MORPH>> ", 8);
    bank0_get_skin_info(next_s, buf + 8, NULL, NULL);
    buf[18] = '!';
    buf[19] = ' ';
    buf[20] = '\0';
    set_banner(buf, 110);

    hud_dirty = 1;
}

/* Erase all CELL_SWEPT cells, award Lumines bonuses, apply gravity, check skin transition! */
static void flush_swept_cluster(void) {
    if (sweep_cells == 0) return;

    uint8_t erased = 0;
    for (uint8_t r = 0; r < BOARD_H; r++) {
        for (uint8_t c = 0; c < BOARD_W; c++) {
            if (board[r][c] & CELL_SWEPT) {
                board[r][c] = CELL_EMPTY;
                erased++;
                if ((erased & 1) == 1) spawn_sparkle(c, r);
            }
        }
    }

    if (erased > 0) {
        uint8_t squares = (uint8_t)(erased >> 2);
        if (squares == 0) squares = 1;

        /* Combo multiplier: 4+ squares in a single sweep builds streak! */
        uint8_t mult = 1;
        if (squares >= 4) {
            combo_streak++;
            mult = (uint8_t)(combo_streak + 1);
            if (mult > 8) mult = 8;
        } else {
            combo_streak = 0;
        }

        if (squares > max_combo) max_combo = squares;

        uint32_t pts = (uint32_t)erased * 40UL * (uint32_t)mult;
        score += pts;
        total_cleared += squares;
        skin_cleared += squares;

        sweep_display = squares;
        sweep_badge_tm = 45;

        sfx_clear_burst(squares);

        /* Settle gravity immediately after clear so All-Clear / Single-Color are accurate */
        while (step_gravity()) { /* drop cleanly */ }

        /* Check All Clear & Single Color bonuses! */
        uint8_t cnt_a = 0, cnt_b = 0;
        for (uint8_t r = 0; r < BOARD_H; r++) {
            for (uint8_t c = 0; c < BOARD_W; c++) {
                uint8_t col = board[r][c] & CELL_COLOR_MASK;
                if (col == CELL_A) cnt_a++;
                else if (col == CELL_B) cnt_b++;
            }
        }

        if (cnt_a == 0 && cnt_b == 0) {
            score += 10000UL;
            shake_timer = 10;
            set_banner(" ALL CLEAR +10000!  ", 120);
            sfx_skin_change();
        } else if (cnt_a == 0 || cnt_b == 0) {
            score += 1000UL;
            shake_timer = 6;
            set_banner("SINGLE COLOR +1000! ", 90);
        } else if (squares >= 4) {
            shake_timer = 6;
            char b[21];
            memcpy(b, "  MEGA COMBO x0!    ", 20);
            b[14] = (char)('0' + (mult % 10));
            b[20] = '\0';
            set_banner(b, 80);
        }

        if (score > hi_score) {
            hi_score = score;
            new_best_flag = 1;
        }

        scan_squares();

        /* Challenge Mode: transition to next Skin & Soundtrack every SQUARES_PER_SKIN! */
        if (game_mode == MODE_CHALLENGE && skin_cleared >= SQUARES_PER_SKIN) {
            trigger_next_skin();
        }

        board_dirty = 1;
        hud_dirty = 1;
    }

    sweep_cells = 0;
    sweep_cols = 0;
}

static void update_timeline_sweep(void) {
    uint8_t curr_col = (uint8_t)(audio_timeline_px >> 3); /* 0..15 */
    if (curr_col == prev_tl_col) return;

    /* If timeline wrapped from right wall back to col 0, flush any swept cluster first! */
    if (curr_col < prev_tl_col) {
        flush_swept_cluster();
    }

    /* Advance across columns from prev_tl_col+1..curr_col (normally 1 column) */
    uint8_t start_c = (curr_col < prev_tl_col) ? 0 : (uint8_t)(prev_tl_col + 1);
    for (uint8_t c = start_c; c <= curr_col; c++) {
        uint8_t col_marked = 0;
        for (uint8_t r = 0; r < BOARD_H; r++) {
            if (board[r][c] & CELL_MARKED) {
                board[r][c] = (uint8_t)((board[r][c] & ~CELL_MARKED) | CELL_SWEPT);
                col_marked++;
                sweep_cells++;
            }
        }

        if (col_marked > 0) {
            sweep_cols++;
            sfx_timeline_hit(sweep_cols);
            board_dirty = 1;
            hud_dirty = 1;
        } else if (sweep_cells > 0) {
            /* Timeline exited a marked cluster -> burst & clear simultaneously! */
            flush_swept_cluster();
        }
    }

    /* Also flush at the very last column edge if we finished column 15 */
    prev_tl_col = curr_col;
}

static void start_new_game(uint8_t mode, uint8_t start_skin) {
    game_mode = mode;
    time_attack_flag = (mode == MODE_TIME60) ? 1 : 0;
    time_up_flag = 0;
    cur_skin = start_skin;
    save_data.last_skin = start_skin;

    memset(board, 0, sizeof(board));
    memset(sparkles, 0, sizeof(sparkles));

    score = 0;
    new_best_flag = 0;
    if (mode == MODE_CHALLENGE)        hi_score = sram_get_top_score(LB_LUMINO_END);
    else if (mode == MODE_TIME60)      hi_score = sram_get_top_score(LB_LUMINO_60S);
    else                               hi_score = save_data.skin_hi[start_skin];

    level = 1;
    total_cleared = 0;
    skin_cleared = 0;
    morph_frames = 0;
    sweep_cells = 0;
    sweep_cols = 0;
    sweep_display = 0;
    sweep_badge_tm = 0;
    combo_streak = 0;
    max_combo = 0;
    time_frames = 3600; /* 60.0 seconds */
    skin_flash_tm = 0;
    shake_timer = 0;
    banner_timer = 0;
    pieces_spawned = 0;
    cascade_active = 0;
    prev_marked_cnt = 0;

    /* Seed PRNG from frame counter + DIV hardware timer */
    rng_state ^= (uint16_t)(frame_counter * 251u + DIV_REG);
    if (rng_state == 0) rng_state = 0xBEEFu;

    for (uint8_t q = 0; q < 3; q++) gen_piece(next_queue[q]);
    spawn_next_piece();

    bank0_load_skin(cur_skin);
    audio_ch_mute = 0;
    audio_play_song(cur_skin);
    prev_tl_col = 0;

    game_state = STATE_PLAYING;
    board_dirty = 1;
    hud_dirty = 1;
    next_dirty = 1;
    screen_dirty = 1;
    call_render_init_screen(STATE_PLAYING);
}

void game_init(void) {
    sram_init();
    audio_init();
    bank0_load_base_assets();

    cur_skin = save_data.last_skin;
    if (cur_skin >= NUM_SKINS) cur_skin = 0;
    bank0_load_skin(cur_skin);
    audio_play_song(cur_skin);

    game_state = STATE_TITLE;
    menu_cursor = 0;
    call_render_init_screen(STATE_TITLE);
}

static void update_title(uint8_t joy_pressed) {
    if (joy_pressed & J_UP) {
        menu_cursor = (menu_cursor == 0) ? 6 : (uint8_t)(menu_cursor - 1);
        sfx_menu_move();
        hud_dirty = 1;
    } else if (joy_pressed & J_DOWN) {
        menu_cursor = (uint8_t)((menu_cursor + 1) % 7);
        sfx_menu_move();
        hud_dirty = 1;
    } else if (joy_pressed & (J_LEFT | J_RIGHT)) {
        if (menu_cursor <= 3) {
            /* Toggle ENDLESS <-> 60 SEC for Lumino, Cube Tetris, 2048, and Columns! */
            menu_submode[menu_cursor] ^= 1;
            sfx_menu_move();
            hud_dirty = 1;
        } else {
            /* Preview skins live on Title! */
            if (joy_pressed & J_LEFT)
                cur_skin = (cur_skin == 0) ? (uint8_t)(NUM_SKINS - 1) : (uint8_t)(cur_skin - 1);
            else
                cur_skin = (uint8_t)((cur_skin + 1) % NUM_SKINS);
            bank0_load_skin(cur_skin);
            audio_play_song(cur_skin);
            sfx_menu_move();
            hud_dirty = 1;
        }
    } else if (joy_pressed & J_SELECT) {
        /* Cycle starting Skin & Track live from any menu row! */
        cur_skin = (uint8_t)((cur_skin + 1) % NUM_SKINS);
        bank0_load_skin(cur_skin);
        audio_play_song(cur_skin);
        sfx_menu_move();
        hud_dirty = 1;
    } else if (joy_pressed & J_B) {
        audio_toggle_mute();
        hud_dirty = 1;
    } else if (joy_pressed & (J_A | J_START)) {
        sfx_menu_confirm();
        if (menu_cursor == 0) {
            start_new_game(menu_submode[0] ? MODE_TIME60 : MODE_CHALLENGE, cur_skin);
        } else if (menu_cursor == 1) {
            call_tetris_start(cur_skin, menu_submode[1]);
        } else if (menu_cursor == 2) {
            call_g2048_start(cur_skin, menu_submode[2]);
        } else if (menu_cursor == 3) {
            call_columns_start(cur_skin, menu_submode[3]);
        } else if (menu_cursor == 4) {
            hs_lb_cursor = 0;
            game_state = STATE_HIGHSCORES;
            call_render_init_screen(STATE_HIGHSCORES);
        } else if (menu_cursor == 5) {
            game_state = STATE_SKIN_SELECT;
            call_render_init_screen(STATE_SKIN_SELECT);
        } else {
            game_state = STATE_JUKEBOX;
            juke_ch_cursor = 0;
            audio_ch_mute = 0;
            call_render_init_screen(STATE_JUKEBOX);
        }
    }
}

/* Alphabet for 3-letter arcade initials (A..Z, 0..9, space) */
static const char INIT_ALPHA[38] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 ";

static uint8_t init_char_idx(char ch) {
    for (uint8_t i = 0; i < 37; i++) {
        if (INIT_ALPHA[i] == ch) return i;
    }
    return 0;
}

static void update_initials(uint8_t joy_pressed) {
    if (joy_pressed & J_UP) {
        uint8_t idx = init_char_idx(entry_initials[entry_slot]);
        idx = (uint8_t)((idx + 1) % 37);
        entry_initials[entry_slot] = INIT_ALPHA[idx];
        sfx_menu_move();
        hud_dirty = 1;
    } else if (joy_pressed & J_DOWN) {
        uint8_t idx = init_char_idx(entry_initials[entry_slot]);
        idx = (idx == 0) ? 36 : (uint8_t)(idx - 1);
        entry_initials[entry_slot] = INIT_ALPHA[idx];
        sfx_menu_move();
        hud_dirty = 1;
    } else if (joy_pressed & J_LEFT) {
        if (entry_slot > 0) {
            entry_slot--;
            sfx_menu_move();
            hud_dirty = 1;
        }
    } else if (joy_pressed & J_RIGHT) {
        if (entry_slot < 2) {
            entry_slot++;
            sfx_menu_move();
            hud_dirty = 1;
        }
    } else if (joy_pressed & J_B) {
        if (entry_slot > 0) {
            entry_slot--;
            sfx_menu_move();
            hud_dirty = 1;
        }
    } else if (joy_pressed & J_A) {
        if (entry_slot < 2) {
            entry_slot++;
            sfx_menu_move();
            hud_dirty = 1;
        } else {
            /* Lock in initials & persist to Battery SRAM! */
            sram_insert_score(pending_lb, score, entry_initials);
            sfx_gold_cube();
            game_state = STATE_GAMEOVER;
            call_render_init_screen(STATE_GAMEOVER);
        }
    } else if (joy_pressed & J_START) {
        /* Instant confirm from any slot! */
        sram_insert_score(pending_lb, score, entry_initials);
        sfx_gold_cube();
        game_state = STATE_GAMEOVER;
        call_render_init_screen(STATE_GAMEOVER);
    }
}

static void update_highscores(uint8_t joy_pressed) {
    if (joy_pressed & (J_LEFT | J_UP)) {
        hs_lb_cursor = (hs_lb_cursor == 0) ? (uint8_t)(NUM_LBS - 1) : (uint8_t)(hs_lb_cursor - 1);
        sfx_menu_move();
        hud_dirty = 1;
    } else if (joy_pressed & (J_RIGHT | J_DOWN)) {
        hs_lb_cursor = (uint8_t)((hs_lb_cursor + 1) % NUM_LBS);
        sfx_menu_move();
        hud_dirty = 1;
    } else if (joy_pressed & (J_B | J_A | J_START)) {
        sfx_menu_move();
        game_state = STATE_TITLE;
        call_render_init_screen(STATE_TITLE);
    }
}

static void update_skin_select(uint8_t joy_pressed) {
    if (joy_pressed & (J_LEFT | J_UP)) {
        cur_skin = (cur_skin == 0) ? (uint8_t)(NUM_SKINS - 1) : (uint8_t)(cur_skin - 1);
        bank0_load_skin(cur_skin);
        audio_play_song(cur_skin);
        sfx_menu_move();
        hud_dirty = 1;
    } else if (joy_pressed & (J_RIGHT | J_DOWN)) {
        cur_skin = (uint8_t)((cur_skin + 1) % NUM_SKINS);
        bank0_load_skin(cur_skin);
        audio_play_song(cur_skin);
        sfx_menu_move();
        hud_dirty = 1;
    } else if (joy_pressed & J_B) {
        sfx_menu_move();
        game_state = STATE_TITLE;
        call_render_init_screen(STATE_TITLE);
    } else if (joy_pressed & (J_A | J_START)) {
        sfx_menu_confirm();
        start_new_game(MODE_SINGLE_SKIN, cur_skin);
    }
}

static void update_jukebox(uint8_t joy_pressed) {
    if (joy_pressed & J_LEFT) {
        cur_skin = (cur_skin == 0) ? (uint8_t)(NUM_SKINS - 1) : (uint8_t)(cur_skin - 1);
        bank0_load_skin(cur_skin);
        audio_play_song(cur_skin);
        hud_dirty = 1;
    } else if (joy_pressed & J_RIGHT) {
        cur_skin = (uint8_t)((cur_skin + 1) % NUM_SKINS);
        bank0_load_skin(cur_skin);
        audio_play_song(cur_skin);
        hud_dirty = 1;
    } else if (joy_pressed & J_UP) {
        juke_ch_cursor = (juke_ch_cursor == 0) ? 3 : (uint8_t)(juke_ch_cursor - 1);
        hud_dirty = 1;
    } else if (joy_pressed & J_DOWN) {
        juke_ch_cursor = (uint8_t)((juke_ch_cursor + 1) & 3);
        hud_dirty = 1;
    } else if (joy_pressed & J_A) {
        /* Toggle mute for selected channel (CH1..CH4) */
        audio_ch_mute ^= (uint8_t)(1u << juke_ch_cursor);
        hud_dirty = 1;
    } else if (joy_pressed & J_SELECT) {
        /* Unmute all channels */
        audio_ch_mute = 0;
        hud_dirty = 1;
    } else if (joy_pressed & (J_B | J_START)) {
        audio_ch_mute = 0;
        sfx_menu_move();
        game_state = STATE_TITLE;
        call_render_init_screen(STATE_TITLE);
    }
}

static void update_playing(uint8_t joy, uint8_t joy_pressed) {
    /* Pause / Mute controls */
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

    /* Update visual timers */
    if (skin_flash_tm > 0) skin_flash_tm--;
    if (shake_timer > 0)   shake_timer--;
    if (sweep_badge_tm > 0) sweep_badge_tm--;
    if (banner_timer > 0) {
        banner_timer--;
        if (banner_timer == 0) hud_dirty = 1;
    }

    /* LUMINO Challenge Mode: automatic seamless Track & Theme Morph after ~40s (or 12 squares)! */
    if (game_mode == MODE_CHALLENGE && !morph_active) {
        morph_frames++;
        if ((morph_frames & 0x7Fu) == 0) hud_dirty = 1; /* refresh morph progress bar every ~2s */
        if (morph_frames >= MORPH_TIME_FRAMES) {
            trigger_next_skin();
        }
    }
    for (uint8_t i = 0; i < MAX_SPARKLES; i++) {
        if (sparkles[i].timer > 0) sparkles[i].timer--;
    }

    /* Time Attack 60s countdown */
    if (game_mode == MODE_TIME60) {
        if (time_frames > 0) {
            time_frames--;
            if ((time_frames % 60u) == 0) {
                hud_dirty = 1;
                if (time_frames > 0 && time_frames <= 300u) sfx_menu_move();
            }
        } else {
            game_finish_run(LB_LUMINO_60S, 1);
            return;
        }
    }

    /* Split-gravity cascade animation */
    if (cascade_active) {
        if (cascade_delay > 0) {
            cascade_delay--;
        } else {
            if (!step_gravity()) {
                cascade_active = 0;
                scan_squares();
            } else {
                cascade_delay = 1;
            }
        }
    }

    /* Update BPM-locked Timeline Sweep! */
    update_timeline_sweep();

    /* Horizontal movement with crisp DAS */
    int8_t move_dx = 0;
    if (joy_pressed & J_LEFT) {
        move_dx = -1; das_dir = J_LEFT; das_timer = 10;
    } else if (joy_pressed & J_RIGHT) {
        move_dx = 1; das_dir = J_RIGHT; das_timer = 10;
    } else if (das_dir && (joy & das_dir)) {
        if (das_timer > 0) das_timer--;
        if (das_timer == 0) {
            move_dx = (das_dir == J_LEFT) ? -1 : 1;
            das_timer = 3;
        }
    } else {
        das_dir = 0;
    }

    if (move_dx != 0) {
        if (can_place((int8_t)(active_x + move_dx), active_y)) {
            active_x += move_dx;
            sfx_move();
        }
    }

    /* Rotation: A = clockwise, B = counter-clockwise */
    if (joy_pressed & J_A) {
        uint8_t t = active_blk[0];
        active_blk[0] = active_blk[2];
        active_blk[2] = active_blk[3];
        active_blk[3] = active_blk[1];
        active_blk[1] = t;
        sfx_rotate();
    } else if (joy_pressed & J_B) {
        uint8_t t = active_blk[0];
        active_blk[0] = active_blk[1];
        active_blk[1] = active_blk[3];
        active_blk[3] = active_blk[2];
        active_blk[2] = t;
        sfx_rotate();
    }

    /* Hard Drop (UP) */
    if (joy_pressed & J_UP) {
        uint8_t dist = 0;
        while (can_place(active_x, (int8_t)(active_y + 1))) {
            active_y++;
            dist++;
        }
        active_sub_y = 0;
        score += (uint32_t)dist * 2UL;
        if (score > hi_score) hi_score = score;
        if (dist >= 3) shake_timer = 2;
        hud_dirty = 1;
        lock_active_piece();
        return;
    }

    /* Gravity speed (scales gently with level; soft drop on DOWN) */
    uint16_t grav_inc;
    if (joy & J_DOWN) {
        grav_inc = 0x3800u; /* Snappy soft drop (~1.75 rows/10 frames) */
    } else {
        /* Level 1: ~0.9 rows/sec; speeds up smoothly through levels */
        uint8_t lv = (level > 12) ? 12 : level;
        grav_inc = (uint16_t)(0x0480u + (uint16_t)(lv - 1) * 0x0180u);
    }

    if (can_place(active_x, (int8_t)(active_y + 1))) {
        lock_timer = 0;
        uint16_t prev = fall_accum;
        fall_accum += grav_inc;
        if (fall_accum < prev) {
            active_y++;
            if (joy & J_DOWN) {
                score += 1;
                if (score > hi_score) hi_score = score;
                hud_dirty = 1;
            }
        }
        /* Smooth sub-tile pixel offset (0..7) */
        active_sub_y = (uint8_t)(fall_accum >> 13);
    } else {
        /* Resting on stack or floor -> brief forgiving lock delay */
        active_sub_y = 0;
        lock_timer++;
        uint8_t lock_limit = (joy & J_DOWN) ? 4 : 18;
        if (lock_timer >= lock_limit) {
            lock_active_piece();
        }
    }
}

static void update_paused(uint8_t joy_pressed) {
    uint8_t resume_state = (game_mode == MODE_CUBE_TETRIS) ? STATE_TETRIS  :
                           (game_mode == MODE_2048)        ? STATE_2048    :
                           (game_mode == MODE_COLUMNS)     ? STATE_COLUMNS :
                                                             STATE_PLAYING;
    if (joy_pressed & J_UP) {
        pause_cursor = (pause_cursor == 0) ? 2 : (uint8_t)(pause_cursor - 1);
        sfx_menu_move();
        hud_dirty = 1;
    } else if (joy_pressed & J_DOWN) {
        pause_cursor = (uint8_t)((pause_cursor + 1) % 3);
        sfx_menu_move();
        hud_dirty = 1;
    } else if (joy_pressed & (J_B | J_START)) {
        audio_set_paused(0);
        game_state = resume_state;
        call_render_init_screen(resume_state);
    } else if (joy_pressed & J_A) {
        sfx_menu_confirm();
        if (pause_cursor == 0) {
            audio_set_paused(0);
            game_state = resume_state;
            call_render_init_screen(resume_state);
        } else if (pause_cursor == 1) {
            if (game_mode == MODE_CUBE_TETRIS) call_tetris_start(cur_skin, time_attack_flag);
            else if (game_mode == MODE_2048)   call_g2048_start(cur_skin, time_attack_flag);
            else if (game_mode == MODE_COLUMNS) call_columns_start(cur_skin, time_attack_flag);
            else start_new_game(game_mode, cur_skin);
        } else {
            audio_set_paused(0);
            game_state = STATE_TITLE;
            bank0_load_skin(cur_skin);
            audio_play_song(cur_skin);
            call_render_init_screen(STATE_TITLE);
        }
    }
}

static void update_gameover(uint8_t joy_pressed) {
    if (joy_pressed & (J_A | J_START)) {
        sfx_menu_confirm();
        if (game_mode == MODE_CUBE_TETRIS) call_tetris_start(cur_skin, time_attack_flag);
        else if (game_mode == MODE_2048)   call_g2048_start(cur_skin, time_attack_flag);
        else if (game_mode == MODE_COLUMNS) call_columns_start(cur_skin, time_attack_flag);
        else start_new_game(game_mode, cur_skin);
    } else if (joy_pressed & J_B) {
        sfx_menu_move();
        game_state = STATE_TITLE;
        bank0_load_skin(cur_skin);
        audio_play_song(cur_skin);
        call_render_init_screen(STATE_TITLE);
    }
}

void game_update(uint8_t joy, uint8_t joy_pressed) {
    frame_counter++;
    bank0_update_skin_morph();
    bank0_apply_beat_palettes(audio_beat_pulse, skin_flash_tm);

    /* Tactile hardware micro screen-shake via SCX/SCY! */
    if (shake_timer > 0) {
        static const int8_t sx[4] = { 1, -1, 1, 0 };
        static const int8_t sy[4] = { 1, 0, -1, 1 };
        SCX_REG = (uint8_t)sx[shake_timer & 3];
        SCY_REG = (uint8_t)sy[(shake_timer >> 1) & 3];
    } else {
        SCX_REG = 0;
        SCY_REG = 0;
    }

    switch (game_state) {
        case STATE_TITLE:       update_title(joy_pressed); break;
        case STATE_SKIN_SELECT: update_skin_select(joy_pressed); break;
        case STATE_PLAYING:     update_playing(joy, joy_pressed); break;
        case STATE_TETRIS:      call_tetris_update(joy, joy_pressed); break;
        case STATE_2048:        call_g2048_update(joy_pressed); break;
        case STATE_COLUMNS:     call_columns_update(joy, joy_pressed); break;
        case STATE_PAUSED:      update_paused(joy_pressed); break;
        case STATE_INITIALS:    update_initials(joy_pressed); break;
        case STATE_HIGHSCORES:  update_highscores(joy_pressed); break;
        case STATE_GAMEOVER:    update_gameover(joy_pressed); break;
        case STATE_JUKEBOX:     update_jukebox(joy_pressed); break;
        default: break;
    }
}
