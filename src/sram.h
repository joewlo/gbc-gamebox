#ifndef SRAM_H
#define SRAM_H

#include <stdint.h>

#define SRAM_MAGIC 0x4A474235UL /* "JGB5" (Joe's Gamebox v5: 8x Top-3 + Initials + Columns) */

/* 8 Leaderboard slots (4 games x Endless/60s) */
#define LB_LUMINO_END  0
#define LB_LUMINO_60S  1
#define LB_TETRIS_END  2
#define LB_TETRIS_60S  3
#define LB_2048_END    4
#define LB_2048_60S    5
#define LB_COLUMNS_END 6
#define LB_COLUMNS_60S 7
#define NUM_LBS        8
#define LB_TOP_N       3

typedef struct {
    uint32_t score;
    char     initials[4]; /* 3 uppercase chars + '\0' */
} ScoreEntry;

typedef struct {
    uint32_t   magic;
    ScoreEntry lb[NUM_LBS][LB_TOP_N];
    uint32_t   skin_hi[6];
    char       last_initials[4];
    uint16_t   best_combo;
    uint16_t   best_gold;
    uint16_t   best_silver;
    uint16_t   best_tile_2048;
    uint8_t    best_chain_col;
    uint8_t    best_level;
    uint8_t    last_skin;
    uint16_t   checksum;
} SaveData;

extern SaveData save_data;

void     sram_init(void);
void     sram_save(void);
uint8_t  sram_check_rank(uint8_t lb_id, uint32_t sc);
void     sram_insert_score(uint8_t lb_id, uint32_t sc, const char initials[4]);
uint32_t sram_get_top_score(uint8_t lb_id);

#endif /* SRAM_H */
