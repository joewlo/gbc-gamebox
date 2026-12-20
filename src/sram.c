#include <gb/gb.h>
#include <string.h>
#include "sram.h"

SaveData save_data;

#define SRAM_ADDR ((volatile SaveData *)0xA000)

static uint16_t calc_checksum(const SaveData *d) {
    const uint8_t *p = (const uint8_t *)d;
    uint16_t sum = 0x5A3Cu;
    uint8_t len = (uint8_t)(sizeof(SaveData) - sizeof(uint16_t));
    for (uint8_t i = 0; i < len; i++) {
        sum = (uint16_t)((sum << 1) ^ p[i] ^ (sum >> 7));
    }
    return sum;
}

static void sram_defaults(void) {
    memset(&save_data, 0, sizeof(SaveData));
    save_data.magic = SRAM_MAGIC;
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
