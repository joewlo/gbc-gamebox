#ifndef SRAM_H
#define SRAM_H

#include <stdint.h>
#include <gb/gb.h>

typedef struct {
    uint8_t  magic[4];         /* "BBLD" */
    uint16_t best_frames_ta;   /* Best Time Attack run (60Hz frames; 0xFFFF = none) */
    uint16_t best_frames_riv;  /* Best Rival Race run  (60Hz frames; 0xFFFF = none) */
    uint8_t  best_top_speed;   /* Peak km/h ever recorded */
    uint8_t  runs_completed;
    uint8_t  checksum;
} BBSaveData;

extern BBSaveData bb_save;

void bb_sram_load(void) BANKED;
void bb_sram_save(void) BANKED;

/* Record a completed run; returns 1 if a new best time record was set! */
uint8_t bb_sram_record_run(uint8_t mode, uint16_t frames, uint8_t top_kmh) BANKED;

#endif /* SRAM_H */
