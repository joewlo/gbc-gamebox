#ifndef SRAM_H
#define SRAM_H

#include <stdint.h>

#define SRAM_MAGIC 0x4A474233UL /* "JGB3" (Joe's Gamebox 3-in-1) */

typedef struct {
    uint32_t magic;
    uint32_t hi_challenge;
    uint32_t hi_time60;
    uint32_t hi_tetris;
    uint32_t hi_2048;
    uint32_t skin_hi[6];
    uint16_t best_combo;
    uint16_t best_gold;
    uint16_t best_silver;
    uint16_t best_tile_2048;
    uint8_t  best_level;
    uint8_t  last_skin;
    uint16_t checksum;
} SaveData;

extern SaveData save_data;

void sram_init(void);
void sram_save(void);

#endif /* SRAM_H */
