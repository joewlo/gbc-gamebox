#ifndef GAME_H
#define GAME_H

#include <stdint.h>

#define GAME_BANK 7

/* Playfield dimensions (authentic Lumines 16x10!) */
#define BOARD_W 16
#define BOARD_H 10

/* Playfield screen tile origins */
#define WELL_TILE_X 3
#define WELL_TILE_Y 5
#define LANE_TILE_Y 3

/* Board cell bitflags */
#define CELL_COLOR_MASK 0x03
#define CELL_EMPTY      0x00
#define CELL_A          0x01
#define CELL_B          0x02
#define CELL_SPECIAL    0x04
#define CELL_MARKED     0x08
#define CELL_SWEPT      0x10

/* Game States */
#define STATE_TITLE       0
#define STATE_SKIN_SELECT 1
#define STATE_PLAYING     2
#define STATE_PAUSED      3
#define STATE_GAMEOVER    4
#define STATE_JUKEBOX     5
#define STATE_TETRIS      6
#define STATE_2048        7
#define STATE_INITIALS    8
#define STATE_HIGHSCORES  9
#define STATE_COLUMNS     10

/* Game Modes */
#define MODE_CHALLENGE    0
#define MODE_TIME60       1
#define MODE_SINGLE_SKIN  2
#define MODE_CUBE_TETRIS  3
#define MODE_2048         4
#define MODE_COLUMNS      5

/* Sparkle particles (with smooth 60fps outward velocity!) */
#define MAX_SPARKLES 8
typedef struct {
    uint8_t x;
    uint8_t y;
    int8_t  vx;
    int8_t  vy;
    uint8_t timer;
} Sparkle;

/* Shared Game State */
extern uint8_t  game_state;
extern uint8_t  game_mode;
extern uint8_t  time_attack_flag; /* 0 = Endless, 1 = 60-Second Sprint (for ALL 3 games!) */
extern uint8_t  time_up_flag;     /* 1 if run ended via 60s timer expiration */
extern uint8_t  cur_skin;
extern uint8_t  menu_cursor;
extern uint8_t  menu_submode[4];  /* 0=END, 1=60S for Lumino, Cube Tetris, 2048, Columns */
extern uint8_t  pause_cursor;
extern uint8_t  juke_ch_cursor;
extern uint8_t  hs_lb_cursor;     /* 0..7 selected leaderboard in High Scores screen */

/* Arcade Initials Entry state */
extern uint8_t  pending_lb;       /* 0..5 leaderboard index for current run */
extern uint8_t  pending_rank;     /* 0..2 if qualified for Top-3, else 0xFF */
extern char     entry_initials[4];
extern uint8_t  entry_slot;       /* 0..2 active character slot */

extern uint8_t  board[BOARD_H][BOARD_W];
extern uint8_t  board_dirty;
extern uint8_t  hud_dirty;
extern uint8_t  next_dirty;
extern uint8_t  screen_dirty;

/* Active 2x2 falling block */
extern uint8_t  active_blk[4];
extern int8_t   active_x;
extern int8_t   active_y;
extern uint8_t  active_sub_y;
extern uint8_t  next_queue[3][4];

/* Scoring & progression */
extern uint32_t score;
extern uint32_t hi_score;
extern uint8_t  new_best_flag;
extern uint8_t  level;
extern uint16_t total_cleared;
extern uint8_t  skin_cleared;
extern uint16_t morph_frames;
extern uint8_t  sweep_cells;
extern uint8_t  sweep_display;
extern uint8_t  sweep_badge_tm;
extern uint8_t  combo_streak;
extern uint16_t max_combo;
extern uint16_t time_frames;      /* 60s countdown (3600 frames) shared across all 3 games */

/* Effects & Banners */
extern uint8_t  skin_flash_tm;
extern uint8_t  shake_timer;
extern uint8_t  banner_timer;
extern uint8_t  banner_seq;
extern char     banner_text[21];
extern Sparkle  sparkles[MAX_SPARKLES];
extern uint16_t frame_counter;

void game_init(void);
void game_update(uint8_t joy, uint8_t joy_pressed);
void game_finish_run(uint8_t lb_id, uint8_t was_time_up);

#endif /* GAME_H */
