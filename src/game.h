#ifndef GAME_H
#define GAME_H

#include <stdint.h>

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
#define CELL_SPECIAL    0x04  /* Chain/Special flood-fill block */
#define CELL_MARKED     0x08  /* Part of formed 2x2 square or chain */
#define CELL_SWEPT      0x10  /* Swept by timeline, awaiting cluster erase */

/* Game States */
#define STATE_TITLE       0
#define STATE_SKIN_SELECT 1
#define STATE_PLAYING     2
#define STATE_PAUSED      3
#define STATE_GAMEOVER    4
#define STATE_JUKEBOX     5
#define STATE_TETRIS      6
#define STATE_2048        7

/* Game Modes */
#define MODE_CHALLENGE    0
#define MODE_TIME60       1
#define MODE_SINGLE_SKIN  2
#define MODE_CUBE_TETRIS  3
#define MODE_2048         4

/* Sparkle particles */
#define MAX_SPARKLES 8
typedef struct {
    uint8_t x;
    uint8_t y;
    uint8_t timer;
} Sparkle;

/* Shared Game State */
extern uint8_t  game_state;
extern uint8_t  game_mode;
extern uint8_t  cur_skin;
extern uint8_t  menu_cursor;
extern uint8_t  pause_cursor;
extern uint8_t  juke_ch_cursor;

extern uint8_t  board[BOARD_H][BOARD_W];
extern uint8_t  board_dirty;
extern uint8_t  hud_dirty;
extern uint8_t  next_dirty;
extern uint8_t  screen_dirty;

/* Active 2x2 falling block: [0]=TL, [1]=TR, [2]=BL, [3]=BR */
extern uint8_t  active_blk[4];
extern int8_t   active_x;       /* 0..14 */
extern int8_t   active_y;       /* -2..8 (in well row coords; -2..-1 = drop lane) */
extern uint8_t  active_sub_y;   /* 0..7 smooth sub-tile Y offset in pixels */
extern uint8_t  next_queue[3][4];

/* Scoring & progression */
extern uint32_t score;
extern uint32_t hi_score;
extern uint8_t  new_best_flag;
extern uint8_t  level;
extern uint16_t total_cleared;
extern uint8_t  skin_cleared;   /* squares cleared in current skin (0..12) */
extern uint16_t morph_frames;   /* elapsed frames in current skin (auto-morphs at 2400!) */
extern uint8_t  sweep_cells;    /* marked cells currently swept in active cluster */
extern uint8_t  sweep_display;  /* last sweep square count for badge */
extern uint8_t  sweep_badge_tm; /* frames to show badge */
extern uint8_t  combo_streak;   /* consecutive sweeps with 4+ squares */
extern uint16_t max_combo;
extern uint16_t time_frames;    /* Time Attack 60s countdown (3600 frames) */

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

#endif /* GAME_H */
