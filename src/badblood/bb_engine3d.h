#ifndef ENGINE3D_H
#define ENGINE3D_H

#include <stdint.h>
#include <gb/gb.h>
#include "bb_trail_data.h"

/* Fast Structure-of-Arrays (SoA) projected 3D state — ZERO struct multiply overhead! */
extern int16_t  proj_sx[TRAIL_Z_STEPS];
extern int16_t  proj_sy[TRAIL_Z_STEPS];
extern uint8_t  proj_clip[TRAIL_Z_STEPS];
extern uint8_t  proj_iz[TRAIL_Z_STEPS];
extern uint8_t  proj_hw[TRAIL_Z_STEPS];
extern uint16_t proj_seg[TRAIL_Z_STEPS];
extern uint8_t  proj_obs[TRAIL_Z_STEPS];
extern uint8_t  proj_sflags[TRAIL_Z_STEPS];

extern uint8_t current_horizon_y;

/* Parallax scroll accumulators (8.8 fixed point) */
extern uint16_t bg_sky_scroll;
extern uint16_t bg_mtn_scroll;
extern uint16_t bg_forest_scroll;

/* Smoothed camera slope (-48..+12) */
extern int16_t cam_slope_fp; /* 4.4 fixed point */

void engine3d_reset(void);

/* Project 3D Bad Blood trail & fill raster back buffers at locked 60 FPS */
void engine3d_render(
    uint16_t track_pos,   /* 9.7 fixed point segment position (0..511.99) */
    int16_t  player_x,    /* Lateral offset from trail center (-96..+96)  */
    int16_t  player_y,    /* Jump height above ground (0..64)             */
    int8_t   shake_x,     /* Crash/root impact horizontal shake           */
    int8_t   shake_y,     /* Crash/root impact vertical shake             */
    uint16_t speed_fp     /* Forward speed for horizon parallax panning   */
);

/* Helper: get half-width of trail in player_x units for a given width class */
uint8_t engine3d_half_width_class(uint8_t width_class) BANKED;

#endif /* ENGINE3D_H */
