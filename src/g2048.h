#ifndef G2048_H
#define G2048_H

#include <stdint.h>

#define G2048_BANK 5

/* 4x4 grid storing power-of-2 exponent: 0=empty, 1=2, 2=4, ..., 11=2048, 12=4096, 13=8192 */
extern uint8_t  g2048_grid[4][4];
extern uint8_t  g2048_pop[4][4];      /* Merge flash/pop animation countdown (10..0) */
extern uint8_t  g2048_spawn_r;        /* Newly spawned tile row (0..3) */
extern uint8_t  g2048_spawn_c;        /* Newly spawned tile col (0..3) */
extern uint8_t  g2048_spawn_tm;       /* Spawn materialize countdown (8..0) */
extern uint8_t  g2048_anim_active;    /* 1 while step-slide animation is running */
extern uint16_t g2048_max_tile;
extern uint8_t  g2048_moves;
extern uint8_t  g2048_can_undo;
extern uint8_t  g2048_won_flag;
extern uint8_t  g2048_dirty;

void g2048_start(uint8_t start_skin, uint8_t is_60s);
void g2048_update(uint8_t joy_pressed);

#endif /* G2048_H */
