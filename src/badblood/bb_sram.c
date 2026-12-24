#pragma bank 18
#include <gb/gb.h>
#include <string.h>
#include "bb_sram.h"
#include "bb_player.h"

BBSaveData bb_save;

static volatile uint8_t *const SRAM_PTR = (volatile uint8_t *)0xA600U;

static uint8_t calc_checksum(const BBSaveData *d) {
    const uint8_t *p = (const uint8_t *)d;
    uint8_t sum = 0x5AU;
    for (uint8_t i = 0; i < (uint8_t)(sizeof(BBSaveData) - 1U); i++) {
        sum = (uint8_t)(sum + p[i]);
    }
    return sum;
}

static void init_defaults(void) {
    bb_save.magic[0]        = 'B';
    bb_save.magic[1]        = 'B';
    bb_save.magic[2]        = 'L';
    bb_save.magic[3]        = 'D';
    bb_save.best_frames_ta  = 0xFFFFU;
    bb_save.best_frames_riv = 0xFFFFU;
    bb_save.best_top_speed  = 0;
    bb_save.runs_completed  = 0;
    bb_save.checksum        = calc_checksum(&bb_save);
}

void bb_sram_load(void) BANKED {
    BBSaveData tmp;
    uint8_t *dst = (uint8_t *)&tmp;

    ENABLE_RAM;
    SWITCH_RAM(0);
    for (uint8_t i = 0; i < (uint8_t)sizeof(BBSaveData); i++) {
        dst[i] = SRAM_PTR[i];
    }
    DISABLE_RAM;

    if (tmp.magic[0] == 'B' && tmp.magic[1] == 'B' &&
        tmp.magic[2] == 'L' && tmp.magic[3] == 'D' &&
        tmp.checksum == calc_checksum(&tmp)) {
        memcpy(&bb_save, &tmp, sizeof(BBSaveData));
    } else {
        init_defaults();
        bb_sram_save();
    }
}

void bb_sram_save(void) BANKED {
    bb_save.checksum = calc_checksum(&bb_save);
    const uint8_t *src = (const uint8_t *)&bb_save;

    ENABLE_RAM;
    SWITCH_RAM(0);
    for (uint8_t i = 0; i < (uint8_t)sizeof(BBSaveData); i++) {
        SRAM_PTR[i] = src[i];
    }
    DISABLE_RAM;
}

uint8_t bb_sram_record_run(uint8_t mode, uint16_t frames, uint8_t top_kmh) BANKED {
    uint8_t is_record = 0;
    if (bb_save.runs_completed < 255) bb_save.runs_completed++;
    if (top_kmh > bb_save.best_top_speed) bb_save.best_top_speed = top_kmh;

    if (mode == MODE_RIVAL) {
        if (frames < bb_save.best_frames_riv) {
            bb_save.best_frames_riv = frames;
            is_record = 1;
        }
    } else {
        if (frames < bb_save.best_frames_ta) {
            bb_save.best_frames_ta = frames;
            is_record = 1;
        }
    }
    bb_sram_save();
    return is_record;
}
