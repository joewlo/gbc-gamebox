#ifndef R60_SRAM_H
#define R60_SRAM_H

#include <stdint.h>

#define RALLY_SRAM_MAGIC 0x52414C31UL /* "RAL1" */

typedef struct {
    uint32_t magic;
    uint16_t best_time_tenths[3];
    uint16_t best_drift_pts[3];
    uint16_t checksum;
} RallySave;

extern RallySave rally_save;

void r60_sram_init(void);
void r60_sram_save(void);

#endif /* R60_SRAM_H */
