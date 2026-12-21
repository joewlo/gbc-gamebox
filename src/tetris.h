#ifndef TETRIS_H
#define TETRIS_H

#include <stdint.h>

#define TETRIS_BANK 4

#define TET_W 10
#define TET_H 16
#define TET_ORIGIN_X 5
#define TET_ORIGIN_Y 1

/* Cell types stored in tet_type[r][c] */
#define TET_EMPTY       0
#define TET_SHAPE_I     1
#define TET_SHAPE_O     2
#define TET_SHAPE_T     3
#define TET_SHAPE_S     4
#define TET_SHAPE_Z     5
#define TET_SHAPE_J     6
#define TET_SHAPE_L     7
#define TET_CELL_SILVER 8  /* Fused 4x4 Silver Multisquare */
#define TET_CELL_GOLD   9  /* Fused 4x4 Gold Monosquare */

extern uint8_t  tet_type[TET_H][TET_W];
extern uint8_t  tet_pid[TET_H][TET_W];

extern uint8_t  tet_cur_shape;  /* 0..6 */
extern uint8_t  tet_cur_rot;    /* 0..3 */
extern int8_t   tet_cur_x;      /* -2..9 */
extern int8_t   tet_cur_y;      /* -2..15 */
extern int8_t   tet_ghost_y;    /* landing Y for ghost piece */

extern uint8_t  tet_hold_shape; /* 0..6, or 0xFF if empty */
extern uint8_t  tet_hold_used;
extern uint8_t  tet_next[2];    /* 2 upcoming tetrominoes (0..6) */

extern uint16_t tet_lines;
extern uint16_t tet_gold_cubes;
extern uint16_t tet_silver_cubes;
extern uint8_t  tet_board_dirty;
extern uint8_t  tet_side_dirty;
extern uint8_t  tet_lock_tm;
extern uint8_t  tet_forge_r;
extern uint8_t  tet_forge_c;
extern uint8_t  tet_forge_tm;
extern uint8_t  tet_forge_gold;

/* Shape coordinate helper (returns 4 (dx,dy) pairs packed as (dy<<2)|dx in 4x4 local box) */
void tet_get_cells(uint8_t shape, uint8_t rot, int8_t out_x[4], int8_t out_y[4]);

void tetris_start(uint8_t start_skin, uint8_t is_60s);
void tetris_update(uint8_t joy, uint8_t joy_pressed);

#endif /* TETRIS_H */
