#ifndef COLUMNS_H
#define COLUMNS_H

#include <stdint.h>

#define COLUMNS_BANK 6

#define COL_W  6
#define COL_H  14
#define COL_OX 7
#define COL_OY 2

#define COL_EMPTY      0
#define COL_GEM_MASK   0x0F
#define COL_GEM_MAGIC  7
#define COL_MATCH_BIT  0x80

#define COL_PHASE_FALL  0
#define COL_PHASE_FLASH 1
#define COL_PHASE_GRAV  2

extern uint8_t  col_board[COL_H][COL_W];
extern uint8_t  col_cur[3];
extern uint8_t  col_next[3];
extern int8_t   col_cur_x;
extern int8_t   col_cur_y;
extern uint8_t  col_cur_sub_y;
extern uint8_t  col_phase;
extern uint8_t  col_flash_tm;
extern uint8_t  col_chain;
extern uint8_t  col_max_chain;
extern uint16_t col_gems_cleared;
extern uint8_t  col_board_dirty;
extern uint8_t  col_side_dirty;

void columns_start(uint8_t start_skin, uint8_t is_60s);
void columns_update(uint8_t joy, uint8_t joy_pressed);

#endif /* COLUMNS_H */
