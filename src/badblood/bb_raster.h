#ifndef BB_RASTER_H
#define BB_RASTER_H

#include <stdint.h>

#define RASTER_LCDC_HUD  0x8D
#define RASTER_LCDC_SKY  0x8F
#define RASTER_LCDC_ROAD 0x87

extern void bb_raster_stat_isr(void);
extern volatile uint8_t raster_active_hi;
extern volatile uint8_t raster_active_horizon;
extern volatile uint8_t raster_lcdc_sky;
extern volatile uint8_t raster_lcdc_road;
extern volatile uint8_t raster_enabled;

extern volatile uint8_t vbl_tick;
extern volatile uint8_t bb_frame_counter;

void bb_vbl_isr(void);
uint8_t bb_input_consume_pressed(void);
void bb_input_reset_latch(void);

void bb_raster_init(void);
void bb_raster_enable(uint8_t on);

uint8_t *bb_raster_back_scx(void);
uint8_t *bb_raster_back_scy(void);
void bb_raster_commit(uint8_t horizon_y);
void bb_raster_set_band_lines(uint8_t l1, uint8_t l2, uint8_t l3);
void bb_wait_vbl(void);
void bb_vram_copy(uint8_t bank, uint16_t dst_addr, const uint8_t *src, uint16_t len);

#endif /* BB_RASTER_H */
