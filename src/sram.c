#include <gb/gb.h>
#include <string.h>
#include "sram.h"

SaveData save_data;

#define SRAM_ADDR ((volatile SaveData *)0xA000)

static uint16_t calc_checksum(const SaveData *d) {
    const uint8_t *p = (const uint8_t *)d;
    uint16_t sum = 0x5A3Cu;
    uint16_t len = (uint16_t)(sizeof(SaveData) - sizeof(uint16_t));
    for (uint16_t i = 0; i < len; i++) {
        sum = (uint16_t)((sum << 1) ^ p[i] ^ (sum >> 7));
    }
    return sum;
}

static void sram_defaults(void) {
    memset(&save_data, 0, sizeof(SaveData));
    save_data.magic = SRAM_MAGIC;
    for (uint8_t b = 0; b < NUM_LBS; b++) {
        for (uint8_t r = 0; r < LB_TOP_N; r++) {
            save_data.lb[b][r].score = 0;
            save_data.lb[b][r].initials[0] = '-';
            save_data.lb[b][r].initials[1] = '-';
            save_data.lb[b][r].initials[2] = '-';
            save_data.lb[b][r].initials[3] = '\0';
        }
    }
    save_data.last_initials[0] = 'J';
    save_data.last_initials[1] = 'O';
    save_data.last_initials[2] = 'E';
    save_data.last_initials[3] = '\0';
    save_data.best_level = 1;
    save_data.last_skin = 0;
    save_data.checksum = calc_checksum(&save_data);
}

void sram_init(void) {
    ENABLE_RAM;
    SWITCH_RAM(0);
    memcpy(&save_data, (const void *)SRAM_ADDR, sizeof(SaveData));
    DISABLE_RAM;

    if (save_data.magic != SRAM_MAGIC || save_data.checksum != calc_checksum(&save_data)) {
        sram_defaults();
        sram_save();
    }
}

void sram_save(void) {
    save_data.magic = SRAM_MAGIC;
    save_data.checksum = calc_checksum(&save_data);
    ENABLE_RAM;
    SWITCH_RAM(0);
    memcpy((void *)SRAM_ADDR, &save_data, sizeof(SaveData));
    DISABLE_RAM;
}

/* Returns rank 0..2 if score qualifies for Top-3 on leaderboard lb_id, else 0xFF. */
uint8_t sram_check_rank(uint8_t lb_id, uint32_t sc) {
    if (lb_id >= NUM_LBS || sc == 0) return 0xFF;
    for (uint8_t r = 0; r < LB_TOP_N; r++) {
        if (sc > save_data.lb[lb_id][r].score) return r;
    }
    return 0xFF;
}

void sram_insert_score(uint8_t lb_id, uint32_t sc, const char initials[4]) {
    uint8_t rank = sram_check_rank(lb_id, sc);
    if (rank >= LB_TOP_N) return;

    /* Shift lower ranks down */
    for (int8_t r = LB_TOP_N - 1; r > (int8_t)rank; r--) {
        save_data.lb[lb_id][r] = save_data.lb[lb_id][r - 1];
    }

    save_data.lb[lb_id][rank].score = sc;
    save_data.lb[lb_id][rank].initials[0] = initials[0];
    save_data.lb[lb_id][rank].initials[1] = initials[1];
    save_data.lb[lb_id][rank].initials[2] = initials[2];
    save_data.lb[lb_id][rank].initials[3] = '\0';

    save_data.last_initials[0] = initials[0];
    save_data.last_initials[1] = initials[1];
    save_data.last_initials[2] = initials[2];
    save_data.last_initials[3] = '\0';

    sram_save();
}

uint32_t sram_get_top_score(uint8_t lb_id) {
    if (lb_id >= NUM_LBS) return 0;
    return save_data.lb[lb_id][0].score;
}
