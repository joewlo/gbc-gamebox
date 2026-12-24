#ifndef R60_BANK0_H
#define R60_BANK0_H

#include <stdint.h>
#include "r60_tracks.h"

void r60_stat_isr_asm(void);
void r60_build_road_asm(void);

extern uint8_t r60_br_horizon, r60_br_bands, r60_br_z_scroll, r60_br_shake_y;
extern uint8_t r60_br_curve_lo, r60_br_curve_hi;
extern uint8_t r60_br_cstep_lo, r60_br_cstep_hi;
extern uint8_t r60_br_cacc_lo,  r60_br_cacc_hi;

void r60_vbl_isr(void);
void r60_run_app(void);
void r60_bank0_init_system(void);
void r60_bank0_load_title_pals(uint8_t car_id);
void r60_bank0_load_stage_assets(uint8_t stage_id, uint8_t car_id);
void r60_bank0_load_stage_maps(uint8_t stage_id);
void r60_bank0_load_car_cockpit(uint8_t car_id);
void r60_bank0_copy_car_info(uint8_t car_id, char *name_out, char *spec_out,
                             uint16_t *max_spd, uint8_t *accel_add, uint8_t *drift_add);
void r60_bank0_copy_stage_info(uint8_t stage_id, char name_out[14], char sub_out[14], uint8_t *start_secs);
void r60_bank0_copy_stage_track(uint8_t stage_id, TrackSeg out[NUM_TRACK_SEGS]);
void r60_bank0_copy_pace_str(uint8_t pace_id, char out[11]);

void r60_raster_enable(void);
void r60_raster_disable(void);

/* Cross-Bank Trampolines */
void r60_call_render_init_screen(uint8_t state);
void r60_call_render_frame(void);

#endif /* R60_BANK0_H */
