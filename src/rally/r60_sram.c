#pragma bank 8
#include <gb/gb.h>
#include <string.h>
#include "r60_sram.h"

RallySave rally_save;

/* Partitioned SRAM slot for Dirt Rally 60 (0xA400..0xA5FF) */
#define R60_SRAM_PTR ((volatile RallySave *)0xA400)

static uint16_t calc_cs(const RallySave *d) {
    const uint8_t *p = (const uint8_t *)d;
    uint16_t s = 0x7E21u;
    for (uint16_t i = 0; i < (uint16_t)(sizeof(RallySave) - 2u); i++) {
        s = (uint16_t)((s << 1) ^ p[i] ^ (s >> 7));
    }
    return s;
}

void r60_sram_init(void) {
    ENABLE_RAM;
    SWITCH_RAM(0);
    memcpy(&rally_save, (const void *)R60_SRAM_PTR, sizeof(RallySave));
    DISABLE_RAM;

    if (rally_save.magic != RALLY_SRAM_MAGIC || rally_save.checksum != calc_cs(&rally_save)) {
        memset(&rally_save, 0, sizeof(RallySave));
        rally_save.magic = RALLY_SRAM_MAGIC;
        r60_sram_save();
    }
}

void r60_sram_save(void) {
    rally_save.magic = RALLY_SRAM_MAGIC;
    rally_save.checksum = calc_cs(&rally_save);
    ENABLE_RAM;
    SWITCH_RAM(0);
    memcpy((void *)R60_SRAM_PTR, &rally_save, sizeof(RallySave));
    DISABLE_RAM;
}
